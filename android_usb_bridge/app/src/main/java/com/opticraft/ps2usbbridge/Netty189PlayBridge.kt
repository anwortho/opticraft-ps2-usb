package com.opticraft.ps2usbbridge

import org.json.JSONObject
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.DataInputStream
import java.io.DataOutputStream
import java.io.EOFException
import java.io.IOException
import java.net.InetSocketAddress
import java.net.Socket
import java.nio.charset.StandardCharsets
import java.util.concurrent.atomic.AtomicBoolean
import java.util.zip.Deflater
import java.util.zip.Inflater

/**
 * Lightweight 1.2.5 (protocol 29, pre-Netty) <-> 1.8.9 (protocol 47, Netty) bridge.
 * Built with Android stdlib only (no extra dependencies) to run smoothly on 1 GB RAM devices
 * such as Orange Neva Sparkle and Redmi 13C.
 *
 * MVP scope: offline-mode login, SetCompression, KeepAlive, Chat, Position/Look,
 * Spawn, Health, Respawn, Chunks (+Add nibbles), Block Change, Multi Block Change,
 * Digging, Block Placement, Held Slot, Animation, Entity Action, Use Entity, Tab List.
 */
class Netty189PlayBridge(
    private val socketId: Int,
    private val host: String,
    private val port: Int,
    private val sendToPs2: (ByteArray) -> Unit,
    private val onClosed: () -> Unit
) {
    private val running = AtomicBoolean(false)
    private var serverSock: Socket? = null
    private var serverIn: DataInputStream? = null
    private var serverOut: DataOutputStream? = null
    private val serverWriteLock = Any()

    private val c2sBuf = ByteArrayOutputStream(2048)
    private val c2sLock = Any()

    @Volatile private var compressionThreshold = -1
    @Volatile private var state = 0 // 0=expect 0x02 hs, 1=expect 0x01 login, 2=play
    @Volatile private var username = "Player"
    @Volatile private var eid = 1
    @Volatile private var dimension = 0
    @Volatile private var px = 0.0
    @Volatile private var py = 0.0
    @Volatile private var pz = 0.0
    @Volatile private var pyaw = 0f
    @Volatile private var ppitch = 0f

    fun start(initialBytes: ByteArray): Boolean {
        if (running.getAndSet(true)) return true
        return try {
            val s = Socket()
            s.tcpNoDelay = true
            s.connect(InetSocketAddress(host, port), 12000)
            serverSock = s
            serverIn = DataInputStream(s.getInputStream())
            serverOut = DataOutputStream(s.getOutputStream())
            feedFromPs2(initialBytes)
            true
        } catch (e: Exception) {
            sendKick("Bridge error: ${e.message ?: "connect failed"}")
            close()
            false
        }
    }

    fun feedFromPs2(bytes: ByteArray) {
        if (!running.get() || bytes.isEmpty()) return
        synchronized(c2sLock) {
            c2sBuf.write(bytes)
            parseClientBuffer()
        }
    }

    private fun parseClientBuffer() {
        while (running.get()) {
            val raw = c2sBuf.toByteArray()
            if (raw.isEmpty()) return
            val inp = DataInputStream(ByteArrayInputStream(raw))
            try {
                val pid = inp.readUnsignedByte()
                when (state) {
                    0 -> {
                        if (pid != 0x02) {
                            sendKick("Expected 1.2.5 handshake (0x02)")
                            close()
                            return
                        }
                        val hsData = readStr125(inp)
                        val name = hsData.substringBefore(';').trim()
                        username = if (name.isNotEmpty()) name else "Player"
                        state = 1
                        // Reply 1.2.5 Handshake response with "-" (offline mode)
                        sendToPs2(encode125StringPacket(0x02, "-"))
                    }
                    1 -> {
                        if (pid != 0x01) {
                            sendKick("Expected 1.2.5 login (0x01)")
                            close()
                            return
                        }
                        val proto = inp.readInt()
                        val user = readStr125(inp)
                        readStr125(inp) // map seed/level
                        inp.readInt()
                        inp.readInt()
                        inp.readByte()
                        inp.readByte()
                        inp.readByte()
                        if (proto != 29) {
                            sendKick("Client protocol $proto is not 1.2.5")
                            close()
                            return
                        }
                        if (user.isNotEmpty()) username = user
                        if (!doServerLogin189()) return
                        state = 2
                        Thread({ readServerLoop() }, "netty189-s2c-$socketId").apply {
                            isDaemon = true
                            start()
                        }
                    }
                    2 -> handleClientPlayPacket(pid, inp)
                }
                val consumed = raw.size - inp.available()
                c2sBuf.reset()
                if (consumed < raw.size) {
                    c2sBuf.write(raw, consumed, raw.size - consumed)
                }
            } catch (_: EOFException) {
                // Wait for more bytes in next USB frame
                return
            } catch (e: Exception) {
                sendKick("Client parse error: ${e.message ?: "invalid"}")
                close()
                return
            }
        }
    }

    private fun doServerLogin189(): Boolean {
        return try {
            val out = serverOut ?: return false
            val inp = serverIn ?: return false

            // 1.8.9 Handshake (nextState = 2 -> login)
            val hs = ByteArrayOutputStream()
            writeVarInt(hs, 0x00)
            writeVarInt(hs, 47)
            writeStr189(hs, host)
            hs.write((port ushr 8) and 0xFF)
            hs.write(port and 0xFF)
            writeVarInt(hs, 2)
            sendServerPacket(out, hs.toByteArray())

            // Login Start (id=0x00, username)
            val ls = ByteArrayOutputStream()
            writeVarInt(ls, 0x00)
            writeStr189(ls, username)
            sendServerPacket(out, ls.toByteArray())

            // Wait for Login Success (0x02), SetCompression (0x03), Encryption (0x01), or Disconnect (0x00)
            while (running.get()) {
                val pkt = readServerPacket(inp)
                val pr = DataInputStream(ByteArrayInputStream(pkt))
                when (val id = readVarInt(pr)) {
                    0x00 -> {
                        sendKick(chatToText(readStr189(pr)))
                        close()
                        return false
                    }
                    0x01 -> {
                        sendKick("Online-mode server not supported; enable Cracked")
                        close()
                        return false
                    }
                    0x03 -> {
                        compressionThreshold = readVarInt(pr)
                    }
                    0x02 -> {
                        readStr189(pr) // uuid string
                        val name = readStr189(pr)
                        if (name.isNotEmpty()) username = name
                        return true
                    }
                    else -> {
                        sendKick("Unexpected login packet 0x${id.toString(16)}")
                        close()
                        return false
                    }
                }
            }
            false
        } catch (e: Exception) {
            sendKick("Login error: ${e.message ?: "failed"}")
            close()
            false
        }
    }

    private fun handleClientPlayPacket(pid: Int, inp: DataInputStream) {
        when (pid) {
            0x00 -> { // KeepAlive
                val id = inp.readInt()
                send189(0x00) { writeVarInt(it, id) }
            }
            0x03 -> { // Chat
                val msg = readStr125(inp)
                send189(0x01) { writeStr189(it, msg) }
            }
            0x07 -> { // Use Entity
                inp.readInt() // user eid
                val target = inp.readInt()
                val left = inp.readBoolean()
                send189(0x02) {
                    writeVarInt(it, target)
                    writeVarInt(it, if (left) 1 else 0)
                }
            }
            0x0A -> { // Flying
                val g = inp.readBoolean()
                send189(0x03) { it.write(if (g) 1 else 0) }
            }
            0x0B -> { // Position
                val x = inp.readDouble(); val y = inp.readDouble()
                inp.readDouble() // stance
                val z = inp.readDouble(); val g = inp.readBoolean()
                px = x; py = y; pz = z
                send189(0x04) {
                    writeDouble(it, x); writeDouble(it, y); writeDouble(it, z)
                    it.write(if (g) 1 else 0)
                }
            }
            0x0C -> { // Look
                val yaw = inp.readFloat(); val pitch = inp.readFloat()
                val g = inp.readBoolean()
                pyaw = yaw; ppitch = pitch
                send189(0x05) {
                    writeFloat(it, yaw); writeFloat(it, pitch)
                    it.write(if (g) 1 else 0)
                }
            }
            0x0D -> { // Position + Look
                val x = inp.readDouble(); val y = inp.readDouble()
                inp.readDouble() // stance
                val z = inp.readDouble()
                val yaw = inp.readFloat(); val pitch = inp.readFloat()
                val g = inp.readBoolean()
                px = x; py = y; pz = z; pyaw = yaw; ppitch = pitch
                send189(0x06) {
                    writeDouble(it, x); writeDouble(it, y); writeDouble(it, z)
                    writeFloat(it, yaw); writeFloat(it, pitch)
                    it.write(if (g) 1 else 0)
                }
            }
            0x0E -> { // Digging
                val st = inp.readUnsignedByte()
                val x = inp.readInt(); val y = inp.readUnsignedByte(); val z = inp.readInt()
                val face = inp.readByte().toInt()
                send189(0x07) {
                    writeVarInt(it, st)
                    writeLong(it, encodePos189(x, y, z))
                    it.write(face and 0xFF)
                }
            }
            0x0F -> { // Block Placement
                val x = inp.readInt(); val y = inp.readUnsignedByte(); val z = inp.readInt()
                val dir = inp.readByte().toInt()
                val itemId = inp.readShort().toInt()
                var count = 0
                var damage = 0
                var nbtLen = -1
                if (itemId >= 0) {
                    count = inp.readByte().toInt()
                    damage = inp.readShort().toInt()
                    nbtLen = inp.readShort().toInt()
                    if (nbtLen > 0) inp.skipBytes(nbtLen)
                }
                send189(0x08) {
                    writeLong(it, encodePos189(x, y, z))
                    it.write(dir and 0xFF)
                    if (itemId < 0) {
                        writeShort(it, -1)
                    } else {
                        writeShort(it, itemId)
                        it.write(count and 0xFF)
                        writeShort(it, damage)
                        it.write(0) // empty NBT tag_end for MVP
                    }
                    it.write(8); it.write(8); it.write(8)
                }
            }
            0x10 -> { // Held Slot
                val slot = inp.readShort().toInt()
                send189(0x09) { writeShort(it, slot) }
            }
            0x12 -> { // Animation
                inp.readInt(); inp.readByte()
                send189(0x0A) { }
            }
            0x13 -> { // Entity Action
                inp.readInt()
                val act = inp.readUnsignedByte()
                val mapped = when (act) {
                    1 -> 0; 2 -> 1; 3 -> 2; 4 -> 3; 5 -> 4
                    else -> -1
                }
                if (mapped >= 0) {
                    send189(0x0B) {
                        writeVarInt(it, eid)
                        writeVarInt(it, mapped)
                        writeVarInt(it, 0)
                    }
                }
            }
            0xCD -> { // Respawn Request
                inp.readByte()
                send189(0x16) { writeVarInt(it, 0) }
            }
            0xFF -> { // Quit
                close()
            }
            else -> {
                // Unknown pre-Netty C2S packet cannot be skipped cleanly
                throw IOException("Unsupported 1.2.5 packet 0x${pid.toString(16)}")
            }
        }
    }

    private fun readServerLoop() {
        val inp = serverIn ?: return
        try {
            while (running.get()) {
                val pkt = readServerPacket(inp)
                val pr = DataInputStream(ByteArrayInputStream(pkt))
                val pid = readVarInt(pr)
                handleServerPlayPacket(pid, pr)
            }
        } catch (e: Exception) {
            if (running.get()) sendKick("Disconnected: ${e.message ?: "closed"}")
        } finally {
            close()
        }
    }

    private fun handleServerPlayPacket(pid: Int, r: DataInputStream) {
        when (pid) {
            0x00 -> { // KeepAlive
                val id = readVarInt(r)
                val out = ByteArrayOutputStream(5)
                val d = DataOutputStream(out)
                d.writeByte(0x00); d.writeInt(id)
                sendToPs2(out.toByteArray())
            }
            0x01 -> { // Join Game -> 1.2.5 Login
                eid = r.readInt()
                val gamemode = r.readUnsignedByte() and 0x07
                dimension = r.readByte().toInt()
                val difficulty = r.readUnsignedByte()
                val maxPlayers = r.readUnsignedByte()
                val level = readStr189(r).ifEmpty { "default" }

                val out = ByteArrayOutputStream()
                val d = DataOutputStream(out)
                d.writeByte(0x01)
                d.writeInt(eid)
                writeStr125(d, "")
                writeStr125(d, level)
                d.writeInt(gamemode)
                d.writeInt(dimension)
                d.writeByte(difficulty)
                d.writeByte(0)
                d.writeByte(maxPlayers)
                sendToPs2(out.toByteArray())
            }
            0x02 -> { // Chat
                val text = chatToText(readStr189(r)).take(119)
                sendToPs2(encode125StringPacket(0x03, text))
            }
            0x03 -> { // Time
                r.readLong() // world age
                val time = r.readLong()
                val out = ByteArrayOutputStream(9)
                val d = DataOutputStream(out)
                d.writeByte(0x04); d.writeLong(time)
                sendToPs2(out.toByteArray())
            }
            0x05 -> { // Spawn Position
                val pos = decodePos189(r.readLong())
                val out = ByteArrayOutputStream(13)
                val d = DataOutputStream(out)
                d.writeByte(0x06); d.writeInt(pos[0]); d.writeInt(pos[1]); d.writeInt(pos[2])
                sendToPs2(out.toByteArray())
            }
            0x06 -> { // Update Health
                val hp = r.readFloat().toInt().coerceIn(0, 20)
                val food = readVarInt(r).coerceIn(0, 20)
                val sat = r.readFloat()
                val out = ByteArrayOutputStream(9)
                val d = DataOutputStream(out)
                d.writeByte(0x08); d.writeShort(hp); d.writeShort(food); d.writeFloat(sat)
                sendToPs2(out.toByteArray())
            }
            0x07 -> { // Respawn
                dimension = r.readInt()
                val difficulty = r.readUnsignedByte()
                val mode = r.readUnsignedByte() and 0x07
                val level = readStr189(r).ifEmpty { "default" }
                val out = ByteArrayOutputStream()
                val d = DataOutputStream(out)
                d.writeByte(0x09)
                d.writeByte(dimension and 0xFF)
                d.writeByte(difficulty)
                d.writeByte(mode)
                d.writeShort(256)
                writeStr125(d, level)
                sendToPs2(out.toByteArray())
            }
            0x08 -> { // Player Position + Look
                var x = r.readDouble(); var y = r.readDouble(); var z = r.readDouble()
                var yaw = r.readFloat(); var pitch = r.readFloat()
                val flags = r.readUnsignedByte()
                if ((flags and 0x01) != 0) x += px
                if ((flags and 0x02) != 0) y += py
                if ((flags and 0x04) != 0) z += pz
                if ((flags and 0x08) != 0) yaw += pyaw
                if ((flags and 0x10) != 0) pitch += ppitch
                px = x; py = y; pz = z; pyaw = yaw; ppitch = pitch
                val out = ByteArrayOutputStream(42)
                val d = DataOutputStream(out)
                d.writeByte(0x0D)
                d.writeDouble(x); d.writeDouble(y + 1.62); d.writeDouble(y); d.writeDouble(z)
                d.writeFloat(yaw); d.writeFloat(pitch); d.writeBoolean(false)
                sendToPs2(out.toByteArray())
            }
            0x0B -> { // Animation
                val animEid = readVarInt(r)
                val anim = r.readUnsignedByte()
                val out = ByteArrayOutputStream(6)
                val d = DataOutputStream(out)
                d.writeByte(0x12); d.writeInt(animEid); d.writeByte(anim)
                sendToPs2(out.toByteArray())
            }
            0x21 -> handleChunk189(r)
            0x22 -> { // Multi Block Change
                val cx = r.readInt(); val cz = r.readInt()
                val count = readVarInt(r)
                val records = ByteArrayOutputStream(count * 4)
                for (i in 0 until count) {
                    val hpos = r.readUnsignedShort()
                    val stateId = readVarInt(r)
                    val lx = (hpos ushr 12) and 0xF
                    val lz = (hpos ushr 8) and 0xF
                    val ly = hpos and 0xFF
                    val bid = (stateId ushr 4) and 0xFF
                    val meta = stateId and 0xF
                    val packed = (lx shl 28) or (lz shl 24) or (ly shl 16) or (bid shl 4) or meta
                    records.write((packed ushr 24) and 0xFF)
                    records.write((packed ushr 16) and 0xFF)
                    records.write((packed ushr 8) and 0xFF)
                    records.write(packed and 0xFF)
                }
                val recBytes = records.toByteArray()
                val out = ByteArrayOutputStream(15 + recBytes.size)
                val d = DataOutputStream(out)
                d.writeByte(0x34); d.writeInt(cx); d.writeInt(cz)
                d.writeShort(count); d.writeInt(recBytes.size); d.write(recBytes)
                sendToPs2(out.toByteArray())
            }
            0x23 -> { // Single Block Change
                val pos = decodePos189(r.readLong())
                val stateId = readVarInt(r)
                val bid = (stateId ushr 4) and 0xFF
                val meta = stateId and 0xF
                val out = ByteArrayOutputStream(12)
                val d = DataOutputStream(out)
                d.writeByte(0x35)
                d.writeInt(pos[0]); d.writeByte(pos[1] and 0xFF); d.writeInt(pos[2])
                d.writeByte(bid); d.writeByte(meta)
                sendToPs2(out.toByteArray())
            }
            0x38 -> handlePlayerList189(r)
            0x40 -> { // Disconnect
                sendKick(chatToText(readStr189(r)))
                close()
            }
            else -> { /* Unmapped packets (Phase 2: entities/inventories/effects) safely skipped */ }
        }
    }

    private fun handleChunk189(r: DataInputStream) {
        val cx = r.readInt(); val cz = r.readInt()
        val groundUp = r.readBoolean()
        val bitmask = r.readUnsignedShort()
        val size = readVarInt(r)
        val data = ByteArray(size)
        r.readFully(data)

        if (bitmask == 0) {
            val out = ByteArrayOutputStream(10)
            val d = DataOutputStream(out)
            d.writeByte(0x32); d.writeInt(cx); d.writeInt(cz); d.writeBoolean(false)
            sendToPs2(out.toByteArray())
            return
        }

        val skylight = (dimension == 0)
        val sectionDataLen = if (groundUp && size >= 256) size - 256 else size
        val biomeOff = sectionDataLen

        var off = 0
        val rawOut = ByteArrayOutputStream(sectionDataLen + 256)
        val addArrays = ArrayList<ByteArray>()
        var addMask = 0

        val idBuf = IntArray(4096)
        val metaBuf = ByteArray(2048)
        val lightBuf = ByteArray(2048)
        val skyBuf = ByteArray(2048)

        for (sec in 0 until 16) {
            if (((bitmask ushr sec) and 1) == 0) continue
            if (off + 8192 + 2048 > sectionDataLen) break
            var hasHigh = false
            for (i in 0 until 4096) {
                val lo = data[off + 1].toInt() and 0xFF
                val hi = data[off].toInt() and 0xFF
                val v = (hi shl 8) or lo
                off += 2
                val id = v ushr 4
                val meta = v and 0xF
                idBuf[i] = id
                if (id > 255) hasHigh = true
                if ((i and 1) == 0) {
                    metaBuf[i ushr 1] = meta.toByte()
                } else {
                    metaBuf[i ushr 1] = (metaBuf[i ushr 1].toInt() or (meta shl 4)).toByte()
                }
                rawOut.write(id and 0xFF)
            }
            rawOut.write(metaBuf)
            System.arraycopy(data, off, lightBuf, 0, 2048); off += 2048
            rawOut.write(lightBuf)
            if (skylight && off + 2048 <= sectionDataLen) {
                System.arraycopy(data, off, skyBuf, 0, 2048); off += 2048
            } else {
                skyBuf.fill(0xFF.toByte())
            }
            rawOut.write(skyBuf)
            if (hasHigh) {
                addMask = addMask or (1 shl sec)
                val add = ByteArray(2048)
                for (i in 0 until 4096) {
                    val nib = (idBuf[i] ushr 8) and 0xF
                    if ((i and 1) == 0) add[i ushr 1] = nib.toByte()
                    else add[i ushr 1] = (add[i ushr 1].toInt() or (nib shl 4)).toByte()
                }
                addArrays.add(add)
            }
        }
        for (a in addArrays) rawOut.write(a)
        if (groundUp && size >= 256) rawOut.write(data, biomeOff, 256)

        val compressed = zlibCompress(rawOut.toByteArray())

        // 0x32 Pre-chunk load
        val pre = ByteArrayOutputStream(10)
        val pd = DataOutputStream(pre)
        pd.writeByte(0x32); pd.writeInt(cx); pd.writeInt(cz); pd.writeBoolean(true)
        sendToPs2(pre.toByteArray())

        // 0x33 Map chunk
        val mc = ByteArrayOutputStream(22 + compressed.size)
        val md = DataOutputStream(mc)
        md.writeByte(0x33)
        md.writeInt(cx); md.writeInt(cz)
        md.writeBoolean(groundUp)
        md.writeShort(bitmask)
        md.writeShort(addMask)
        md.writeInt(compressed.size)
        md.writeInt(0)
        md.write(compressed)
        sendToPs2(mc.toByteArray())
    }

    private fun handlePlayerList189(r: DataInputStream) {
        val action = readVarInt(r)
        val count = readVarInt(r)
        for (i in 0 until count) {
            r.skipBytes(16) // uuid
            when (action) {
                0 -> {
                    val name = readStr189(r)
                    val nProps = readVarInt(r)
                    for (p in 0 until nProps) {
                        readStr189(r); readStr189(r)
                        if (r.readBoolean()) readStr189(r)
                    }
                    readVarInt(r); readVarInt(r)
                    if (r.readBoolean()) readStr189(r)
                    val out = ByteArrayOutputStream()
                    val d = DataOutputStream(out)
                    d.writeByte(0xC9); writeStr125(d, name.take(16)); d.writeBoolean(true); d.writeShort(0)
                    sendToPs2(out.toByteArray())
                }
                1, 2 -> readVarInt(r)
                3 -> if (r.readBoolean()) readStr189(r)
                4 -> {
                    val out = ByteArrayOutputStream()
                    val d = DataOutputStream(out)
                    d.writeByte(0xC9); writeStr125(d, "?"); d.writeBoolean(false); d.writeShort(0)
                    sendToPs2(out.toByteArray())
                }
            }
        }
    }

    private fun sendKick(reason: String) {
        sendToPs2(encode125StringPacket(0xFF, reason.take(100)))
    }

    private fun send189(id: Int, body: (ByteArrayOutputStream) -> Unit) {
        val out = serverOut ?: return
        val buf = ByteArrayOutputStream()
        writeVarInt(buf, id)
        body(buf)
        synchronized(serverWriteLock) {
            try { sendServerPacket(out, buf.toByteArray()) } catch (_: IOException) { close() }
        }
    }

    private fun sendServerPacket(out: DataOutputStream, payload: ByteArray) {
        val thresh = compressionThreshold
        if (thresh < 0) {
            val lenBuf = ByteArrayOutputStream(5)
            writeVarInt(lenBuf, payload.size)
            out.write(lenBuf.toByteArray())
            out.write(payload)
        } else if (payload.size < thresh) {
            val body = ByteArrayOutputStream(payload.size + 1)
            writeVarInt(body, 0)
            body.write(payload)
            val b = body.toByteArray()
            val lenBuf = ByteArrayOutputStream(5)
            writeVarInt(lenBuf, b.size)
            out.write(lenBuf.toByteArray())
            out.write(b)
        } else {
            val comp = zlibCompress(payload)
            val body = ByteArrayOutputStream(comp.size + 5)
            writeVarInt(body, payload.size)
            body.write(comp)
            val b = body.toByteArray()
            val lenBuf = ByteArrayOutputStream(5)
            writeVarInt(lenBuf, b.size)
            out.write(lenBuf.toByteArray())
            out.write(b)
        }
        out.flush()
    }

    private fun readServerPacket(inp: DataInputStream): ByteArray {
        val pktLen = readVarInt(inp)
        if (pktLen < 0 || pktLen > 2 * 1024 * 1024) throw IOException("Bad 1.8.9 packet length $pktLen")
        val raw = ByteArray(pktLen)
        inp.readFully(raw)
        if (compressionThreshold < 0) return raw
        val pr = DataInputStream(ByteArrayInputStream(raw))
        val uncompLen = readVarInt(pr)
        val rest = ByteArray(pr.available())
        pr.readFully(rest)
        if (uncompLen == 0) return rest
        return zlibDecompress(rest, uncompLen)
    }

    fun close() {
        if (!running.getAndSet(false)) return
        try { serverSock?.close() } catch (_: IOException) {}
        serverSock = null
        serverIn = null
        serverOut = null
        onClosed()
    }

    private fun zlibCompress(input: ByteArray): ByteArray {
        val deflater = Deflater(Deflater.DEFAULT_COMPRESSION)
        deflater.setInput(input)
        deflater.finish()
        val out = ByteArrayOutputStream(input.size)
        val buf = ByteArray(2048)
        while (!deflater.finished()) {
            val n = deflater.deflate(buf)
            if (n > 0) out.write(buf, 0, n)
        }
        deflater.end()
        return out.toByteArray()
    }

    private fun zlibDecompress(input: ByteArray, expectedLen: Int): ByteArray {
        val inflater = Inflater()
        inflater.setInput(input)
        val out = ByteArray(expectedLen)
        var off = 0
        while (!inflater.finished() && off < expectedLen) {
            val n = inflater.inflate(out, off, expectedLen - off)
            if (n == 0) break
            off += n
        }
        inflater.end()
        return out
    }

    private fun encodePos189(x: Int, y: Int, z: Int): Long =
        ((x.toLong() and 0x3FFFFFFL) shl 38) or
            ((y.toLong() and 0xFFFL) shl 26) or
            (z.toLong() and 0x3FFFFFFL)

    private fun decodePos189(v: Long): IntArray {
        var x = ((v ushr 38) and 0x3FFFFFFL).toInt()
        var y = ((v ushr 26) and 0xFFFL).toInt()
        var z = (v and 0x3FFFFFFL).toInt()
        if (x >= (1 shl 25)) x -= (1 shl 26)
        if (y >= (1 shl 11)) y -= (1 shl 12)
        if (z >= (1 shl 25)) z -= (1 shl 26)
        return intArrayOf(x, y, z)
    }

    private fun encode125StringPacket(pid: Int, s: String): ByteArray {
        val u = s.toByteArray(StandardCharsets.UTF_16BE)
        val out = ByteArrayOutputStream(3 + u.size)
        out.write(pid)
        out.write((s.length ushr 8) and 0xFF)
        out.write(s.length and 0xFF)
        out.write(u)
        return out.toByteArray()
    }

    private fun writeStr125(d: DataOutputStream, s: String) {
        d.writeShort(s.length)
        d.write(s.toByteArray(StandardCharsets.UTF_16BE))
    }

    private fun readStr125(inp: DataInputStream): String {
        val n = inp.readShort().toInt()
        if (n < 0 || n > 1024) throw IOException("Bad 1.2.5 string len $n")
        val b = ByteArray(n * 2)
        inp.readFully(b)
        return String(b, StandardCharsets.UTF_16BE)
    }

    private fun writeStr189(out: ByteArrayOutputStream, s: String) {
        val b = s.toByteArray(StandardCharsets.UTF_8)
        writeVarInt(out, b.size)
        out.write(b)
    }

    private fun readStr189(inp: DataInputStream): String {
        val n = readVarInt(inp)
        if (n < 0 || n > 32767) throw IOException("Bad 1.8.9 string len $n")
        val b = ByteArray(n)
        inp.readFully(b)
        return String(b, StandardCharsets.UTF_8)
    }

    private fun writeVarInt(out: ByteArrayOutputStream, value: Int) {
        var v = value
        while (true) {
            if ((v and 0x7F.inv()) == 0) { out.write(v); return }
            out.write((v and 0x7F) or 0x80)
            v = v ushr 7
        }
    }

    private fun readVarInt(inp: DataInputStream): Int {
        var numRead = 0
        var result = 0
        while (true) {
            val read = inp.read()
            if (read < 0) throw EOFException()
            result = result or ((read and 0x7F) shl (7 * numRead))
            numRead++
            if (numRead > 5) throw IOException("VarInt too big")
            if ((read and 0x80) == 0) break
        }
        return result
    }

    private fun writeShort(out: ByteArrayOutputStream, v: Int) {
        out.write((v ushr 8) and 0xFF); out.write(v and 0xFF)
    }

    private fun writeFloat(out: ByteArrayOutputStream, v: Float) {
        val bits = java.lang.Float.floatToIntBits(v)
        out.write((bits ushr 24) and 0xFF); out.write((bits ushr 16) and 0xFF)
        out.write((bits ushr 8) and 0xFF); out.write(bits and 0xFF)
    }

    private fun writeDouble(out: ByteArrayOutputStream, v: Double) {
        writeLong(out, java.lang.Double.doubleToLongBits(v))
    }

    private fun writeLong(out: ByteArrayOutputStream, v: Long) {
        for (s in 56 downTo 0 step 8) out.write(((v ushr s) and 0xFFL).toInt())
    }

    private fun chatToText(jsonStr: String): String {
        return try {
            extractChat(JSONObject(jsonStr))
        } catch (_: Exception) {
            jsonStr
        }
    }

    private fun extractChat(node: Any?): String = when (node) {
        is String -> node
        is JSONObject -> {
            val sb = StringBuilder(node.optString("text", ""))
            val extra = node.optJSONArray("extra")
            if (extra != null) {
                for (i in 0 until extra.length()) sb.append(extractChat(extra.opt(i)))
            }
            sb.toString()
        }
        else -> ""
    }
}
