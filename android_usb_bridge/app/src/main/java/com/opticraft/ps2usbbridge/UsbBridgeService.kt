package com.opticraft.ps2usbbridge

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.Service
import android.content.Intent
import android.hardware.usb.UsbAccessory
import android.hardware.usb.UsbManager
import android.os.Build
import android.os.IBinder
import android.os.ParcelFileDescriptor
import androidx.core.app.NotificationCompat
import java.io.FileInputStream
import java.io.FileOutputStream
import java.io.IOException
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.Socket
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicLong

class UsbBridgeService : Service() {

    companion object {
        const val ACTION_START = "com.opticraft.ps2usbbridge.START"
        const val ACTION_STOP = "com.opticraft.ps2usbbridge.STOP"
        const val EXTRA_ACCESSORY = "accessory"
        private const val CHANNEL_ID = "opticraft_usb_bridge"
        private const val NOTIF_ID = 1001

        val isConnected = AtomicBoolean(false)
        val statusText = java.util.concurrent.atomic.AtomicReference("غير متصل")
        val rxBytes = AtomicLong(0)
        val txBytes = AtomicLong(0)
        val activeSockets = java.util.concurrent.atomic.AtomicInteger(0)
    }

    private var pfd: ParcelFileDescriptor? = null
    private var usbIn: FileInputStream? = null
    private var usbOut: FileOutputStream? = null
    private val usbWriteLock = Any()
    private val running = AtomicBoolean(false)
    private val pool = Executors.newCachedThreadPool()

    private data class TcpTarget(val host: String, val port: Int, var firstByteChecked: Boolean = false)
    private val tcpSockets = ConcurrentHashMap<Int, Socket>()
    private val tcpTargets = ConcurrentHashMap<Int, TcpTarget>()
    private val udpSockets = ConcurrentHashMap<Int, DatagramSocket>()
    private val nettyBridges = ConcurrentHashMap<Int, Netty189PlayBridge>()

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        createNotificationChannel()
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            ACTION_STOP -> {
                stopBridge()
                stopSelf()
                return START_NOT_STICKY
            }
            ACTION_START, null -> {
                startForeground(NOTIF_ID, buildNotification("في انتظار اتصال PlayStation 2..."))
                val accessory: UsbAccessory? = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                    intent?.getParcelableExtra(EXTRA_ACCESSORY, UsbAccessory::class.java)
                } else {
                    @Suppress("DEPRECATION")
                    intent?.getParcelableExtra(EXTRA_ACCESSORY)
                }
                if (accessory != null) {
                    startBridge(accessory)
                }
            }
        }
        return START_STICKY
    }

    private fun startBridge(accessory: UsbAccessory) {
        if (running.get()) return
        val usbManager = getSystemService(USB_SERVICE) as UsbManager
        val descriptor = usbManager.openAccessory(accessory)
        if (descriptor == null) {
            statusText.set("فشل فتح منفذ USB Accessory")
            updateNotification("فشل فتح منفذ USB Accessory")
            return
        }

        pfd = descriptor
        usbIn = FileInputStream(descriptor.fileDescriptor)
        usbOut = FileOutputStream(descriptor.fileDescriptor)
        running.set(true)
        isConnected.set(true)
        statusText.set("متصل بـ PS2 Slim عبر كابل USB")
        updateNotification("متصل — جاري تمرير الإنترنت للعبة OptiCraft")

        pool.execute { readUsbLoop() }
    }

    private fun readUsbLoop() {
        val buf = ByteArray(2048)
        val accum = java.io.ByteArrayOutputStream()
        try {
            while (running.get()) {
                val input = usbIn ?: break
                val n = input.read(buf)
                if (n < 0) break
                if (n == 0) continue
                txBytes.addAndGet(n.toLong())

                accum.write(buf, 0, n)
                val data = accum.toByteArray()
                var offset = 0
                while (offset + BridgeProtocol.HEADER_SIZE <= data.size) {
                    if (data[offset] != 0x43.toByte() || data[offset + 1] != 0x4F.toByte()) {
                        offset++
                        continue
                    }
                    val frame = BridgeProtocol.decodeHeader(data, offset)
                    if (frame == null) {
                        offset++
                        continue
                    }
                    val total = BridgeProtocol.HEADER_SIZE + frame.payload.size
                    if (offset + total > data.size) break
                    System.arraycopy(data, offset + BridgeProtocol.HEADER_SIZE, frame.payload, 0, frame.payload.size)
                    handlePs2Frame(frame)
                    offset += total
                }
                accum.reset()
                if (offset < data.size) {
                    accum.write(data, offset, data.size - offset)
                }
            }
        } catch (_: IOException) {
            // USB cable unplugged or accessory closed
        } finally {
            stopBridge()
            stopSelf()
        }
    }

    private fun handlePs2Frame(frame: BridgeProtocol.Frame) {
        when (frame.cmd) {
            BridgeProtocol.CMD_CONNECT_TCP -> {
                val req = BridgeProtocol.decodeConnectPayload(frame.payload)
                if (req == null) {
                    sendFrame(BridgeProtocol.CMD_CONNECT_ERR, frame.socketId, byteArrayOf(1))
                    return
                }
                pool.execute { openTcp(frame.socketId, req.host, req.port) }
            }
            BridgeProtocol.CMD_CONNECT_UDP -> {
                val req = BridgeProtocol.decodeConnectPayload(frame.payload)
                if (req == null) {
                    sendFrame(BridgeProtocol.CMD_CONNECT_ERR, frame.socketId, byteArrayOf(1))
                    return
                }
                pool.execute { openUdp(frame.socketId, req.host, req.port) }
            }
            BridgeProtocol.CMD_DATA -> {
                nettyBridges[frame.socketId]?.let { nb ->
                    nb.feedFromPs2(frame.payload)
                    return
                }
                val target = tcpTargets[frame.socketId]
                val sock = tcpSockets[frame.socketId]
                if (sock != null && target != null && !target.firstByteChecked && frame.payload.isNotEmpty()) {
                    target.firstByteChecked = true
                    if (frame.payload[0] == 0x02.toByte()) {
                        val copy = frame.payload.copyOf()
                        pool.execute {
                            if (Netty189Ping.tryPingAs125Reply(target.host, target.port, 3000) != null) {
                                try { sock.close() } catch (_: IOException) {}
                                tcpSockets.remove(frame.socketId)
                                val b = Netty189PlayBridge(
                                    frame.socketId, target.host, target.port,
                                    sendToPs2 = { data ->
                                        var off = 0
                                        while (off < data.size) {
                                            val end = minOf(off + 512, data.size)
                                            sendFrame(BridgeProtocol.CMD_DATA, frame.socketId, data.copyOfRange(off, end))
                                            off = end
                                        }
                                    },
                                    onClosed = {
                                        nettyBridges.remove(frame.socketId)
                                        tcpTargets.remove(frame.socketId)
                                        updateSocketCount()
                                        sendFrame(BridgeProtocol.CMD_CLOSE, frame.socketId)
                                    }
                                )
                                nettyBridges[frame.socketId] = b
                                updateSocketCount()
                                b.start(copy)
                            } else {
                                try { sock.getOutputStream().write(copy); sock.getOutputStream().flush() }
                                catch (_: IOException) { closeSocket(frame.socketId); sendFrame(BridgeProtocol.CMD_CLOSE, frame.socketId) }
                            }
                        }
                        return
                    }
                    if (frame.payload[0] == 0xFE.toByte()) {
                        val payloadCopy = frame.payload.copyOf()
                        pool.execute {
                            val nettyReply = Netty189Ping.tryPingAs125Reply(target.host, target.port)
                            if (nettyReply != null) {
                                sendFrame(BridgeProtocol.CMD_DATA, frame.socketId, nettyReply)
                                closeSocket(frame.socketId)
                                sendFrame(BridgeProtocol.CMD_CLOSE, frame.socketId)
                            } else {
                                try {
                                    sock.getOutputStream().write(payloadCopy)
                                    sock.getOutputStream().flush()
                                } catch (_: IOException) {
                                    closeSocket(frame.socketId)
                                    sendFrame(BridgeProtocol.CMD_CLOSE, frame.socketId)
                                }
                            }
                        }
                        return
                    }
                }
                sock?.let { sOut ->
                    try {
                        sOut.getOutputStream().write(frame.payload)
                        sOut.getOutputStream().flush()
                    } catch (_: IOException) {
                        closeSocket(frame.socketId)
                        sendFrame(BridgeProtocol.CMD_CLOSE, frame.socketId)
                    }
                }
                udpSockets[frame.socketId]?.let { ds ->
                    try {
                        val pkt = DatagramPacket(frame.payload, frame.payload.size)
                        ds.send(pkt)
                    } catch (_: IOException) {
                        closeSocket(frame.socketId)
                        sendFrame(BridgeProtocol.CMD_CLOSE, frame.socketId)
                    }
                }
            }
            BridgeProtocol.CMD_CLOSE -> closeSocket(frame.socketId)
            BridgeProtocol.CMD_PING -> sendFrame(BridgeProtocol.CMD_PONG, frame.socketId)
        }
    }

    private fun openTcp(socketId: Int, host: String, port: Int) {
        closeSocket(socketId)
        try {
            val socket = Socket()
            socket.tcpNoDelay = true
            socket.connect(InetSocketAddress(host, port), 12000)
            tcpSockets[socketId] = socket
            tcpTargets[socketId] = TcpTarget(host, port)
            updateSocketCount()
            sendFrame(BridgeProtocol.CMD_CONNECT_OK, socketId)

            val rx = ByteArray(512)
            val stream = socket.getInputStream()
            while (running.get() && !socket.isClosed) {
                val n = stream.read(rx)
                if (n <= 0) break
                sendFrame(BridgeProtocol.CMD_DATA, socketId, rx.copyOf(n))
            }
        } catch (_: Exception) {
            sendFrame(BridgeProtocol.CMD_CONNECT_ERR, socketId, byteArrayOf(2))
        } finally {
            closeSocket(socketId)
            sendFrame(BridgeProtocol.CMD_CLOSE, socketId)
        }
    }

    private fun openUdp(socketId: Int, host: String, port: Int) {
        closeSocket(socketId)
        try {
            val ds = DatagramSocket()
            ds.connect(InetAddress.getByName(host), port)
            udpSockets[socketId] = ds
            updateSocketCount()
            sendFrame(BridgeProtocol.CMD_CONNECT_OK, socketId)

            val rx = ByteArray(512)
            val pkt = DatagramPacket(rx, rx.size)
            while (running.get() && !ds.isClosed) {
                ds.receive(pkt)
                if (pkt.length > 0) {
                    sendFrame(BridgeProtocol.CMD_DATA, socketId, pkt.data.copyOfRange(0, pkt.length))
                }
            }
        } catch (_: Exception) {
            sendFrame(BridgeProtocol.CMD_CONNECT_ERR, socketId, byteArrayOf(3))
        } finally {
            closeSocket(socketId)
            sendFrame(BridgeProtocol.CMD_CLOSE, socketId)
        }
    }

    private fun sendFrame(cmd: Byte, socketId: Int, payload: ByteArray = ByteArray(0)) {
        val raw = BridgeProtocol.encodeFrame(cmd, socketId, payload)
        synchronized(usbWriteLock) {
            try {
                val out = usbOut ?: return
                out.write(raw)
                out.flush()
                rxBytes.addAndGet(raw.size.toLong())
            } catch (_: IOException) {
                // Handled by read loop cleanup
            }
        }
    }

    private fun closeSocket(socketId: Int) {
        nettyBridges.remove(socketId)?.close()
        tcpTargets.remove(socketId)
        tcpSockets.remove(socketId)?.let { try { it.close() } catch (_: IOException) {} }
        udpSockets.remove(socketId)?.let { it.close() }
        updateSocketCount()
    }

    private fun updateSocketCount() {
        activeSockets.set(tcpSockets.size + udpSockets.size + nettyBridges.size)
    }

    private fun stopBridge() {
        if (!running.getAndSet(false)) return
        isConnected.set(false)
        statusText.set("تم قطع الاتصال")

        tcpSockets.keys.toList().forEach { closeSocket(it) }
        udpSockets.keys.toList().forEach { closeSocket(it) }

        try { usbIn?.close() } catch (_: IOException) {}
        try { usbOut?.close() } catch (_: IOException) {}
        try { pfd?.close() } catch (_: IOException) {}
        usbIn = null
        usbOut = null
        pfd = null
    }

    override fun onDestroy() {
        stopBridge()
        pool.shutdownNow()
        super.onDestroy()
    }

    private fun createNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            val ch = NotificationChannel(
                CHANNEL_ID,
                "جسر USB لـ OptiCraft PS2",
                NotificationManager.IMPORTANCE_LOW
            )
            getSystemService(NotificationManager::class.java).createNotificationChannel(ch)
        }
    }

    private fun buildNotification(text: String): Notification {
        return NotificationCompat.Builder(this, CHANNEL_ID)
            .setContentTitle("OptiCraft PS2 USB Bridge")
            .setContentText(text)
            .setSmallIcon(android.R.drawable.stat_sys_data_bluetooth)
            .setOngoing(true)
            .build()
    }

    private fun updateNotification(text: String) {
        getSystemService(NotificationManager::class.java).notify(NOTIF_ID, buildNotification(text))
    }
}
