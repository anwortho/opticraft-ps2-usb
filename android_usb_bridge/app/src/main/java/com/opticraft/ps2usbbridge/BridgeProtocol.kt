package com.opticraft.ps2usbbridge

import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * Exact Kotlin mirror of src/ps2/network/Ps2UsbAoaProtocol.h.
 * Header layout (8 bytes, little-endian):
 *   [0..1] magic    = 0x4F43 ("OC")
 *   [2]    cmd
 *   [3]    socketId (0..7)
 *   [4..5] length   (0..1400)
 *   [6..7] flags    (reserved = 0)
 */
object BridgeProtocol {
    const val MAGIC: Int = 0x4F43
    const val HEADER_SIZE: Int = 8
    const val MAX_PAYLOAD_SIZE: Int = 1400
    const val MAX_SOCKETS: Int = 8

    const val CMD_CONNECT_TCP: Byte = 0x01
    const val CMD_CONNECT_UDP: Byte = 0x02
    const val CMD_DATA: Byte = 0x03
    const val CMD_CLOSE: Byte = 0x04
    const val CMD_PING: Byte = 0x05

    const val CMD_CONNECT_OK: Byte = 0x81.toByte()
    const val CMD_CONNECT_ERR: Byte = 0x82.toByte()
    const val CMD_PONG: Byte = 0x83.toByte()

    data class Frame(
        val cmd: Byte,
        val socketId: Int,
        val payload: ByteArray,
        val flags: Int = 0
    )

    data class ConnectRequest(
        val host: String,
        val port: Int
    )

    fun encodeFrame(
        cmd: Byte,
        socketId: Int,
        payload: ByteArray = ByteArray(0),
        flags: Int = 0
    ): ByteArray {
        require(payload.size <= MAX_PAYLOAD_SIZE) { "Payload too large: ${payload.size}" }
        val buf = ByteBuffer.allocate(HEADER_SIZE + payload.size).order(ByteOrder.LITTLE_ENDIAN)
        buf.putShort(MAGIC.toShort())
        buf.put(cmd)
        buf.put(socketId.toByte())
        buf.putShort(payload.size.toShort())
        buf.putShort(flags.toShort())
        if (payload.isNotEmpty()) {
            buf.put(payload)
        }
        return buf.array()
    }

    fun decodeHeader(bytes: ByteArray, offset: Int = 0): Frame? {
        if (bytes.size - offset < HEADER_SIZE) return null
        val buf = ByteBuffer.wrap(bytes, offset, HEADER_SIZE).order(ByteOrder.LITTLE_ENDIAN)
        val magic = buf.short.toInt() and 0xFFFF
        if (magic != MAGIC) return null
        val cmd = buf.get()
        val socketId = buf.get().toInt() and 0xFF
        val length = buf.short.toInt() and 0xFFFF
        val flags = buf.short.toInt() and 0xFFFF
        if (length > MAX_PAYLOAD_SIZE) return null
        return Frame(cmd = cmd, socketId = socketId, payload = ByteArray(length), flags = flags)
    }

    fun decodeConnectPayload(payload: ByteArray): ConnectRequest? {
        if (payload.size < 4) return null
        val port = (payload[0].toInt() and 0xFF) or ((payload[1].toInt() and 0xFF) shl 8)
        val hostLen = payload[2].toInt() and 0xFF
        if (hostLen == 0 || payload.size != 3 + hostLen) return null
        val host = String(payload, 3, hostLen, Charsets.US_ASCII)
        return ConnectRequest(host = host, port = port)
    }
}
