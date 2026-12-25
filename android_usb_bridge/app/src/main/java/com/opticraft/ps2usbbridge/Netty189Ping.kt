package com.opticraft.ps2usbbridge

import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.io.DataInputStream
import java.io.DataOutputStream
import java.net.InetSocketAddress
import java.net.Socket
import java.nio.charset.StandardCharsets

/**
 * Lightweight 1.8.9 (Netty, protocol 47) server-list ping -> 1.2.5 (0xFF) reply.
 * Uses only Android built-in stdlib + org.json for minimal RAM on 1GB devices.
 */
object Netty189Ping {

    fun tryPingAs125Reply(host: String, port: Int, timeoutMs: Int = 6000): ByteArray? {
        var sock: Socket? = null
        return try {
            sock = Socket()
            sock.tcpNoDelay = true
            sock.soTimeout = timeoutMs
            sock.connect(InetSocketAddress(host, port), timeoutMs)
            val out = DataOutputStream(sock.getOutputStream())
            val input = DataInputStream(sock.getInputStream())

            // Handshake (id=0x00, proto=47, host, port, nextState=1)
            val hs = ByteArrayOutputStream()
            writeVarInt(hs, 0x00)
            writeVarInt(hs, 47)
            writeString(hs, host)
            hs.write((port ushr 8) and 0xFF)
            hs.write(port and 0xFF)
            writeVarInt(hs, 1)
            sendPacket(out, hs.toByteArray())

            // Status Request (id=0x00)
            sendPacket(out, byteArrayOf(0x00))

            // Read Status Response
            val pktLen = readVarInt(input)
            if (pktLen <= 0 || pktLen > 65536) return null
            val pktId = readVarInt(input)
            if (pktId != 0x00) return null
            val jsonLen = readVarInt(input)
            if (jsonLen <= 0 || jsonLen > 65536) return null
            val jsonBytes = ByteArray(jsonLen)
            input.readFully(jsonBytes)

            val root = JSONObject(String(jsonBytes, StandardCharsets.UTF_8))
            val online = root.optJSONObject("players")?.optInt("online", 0) ?: 0
            val max = root.optJSONObject("players")?.optInt("max", 20) ?: 20
            val desc = extractText(root.opt("description")).replace('\u00A7', ' ').replace('\n', ' ').trim()
            val motd = if (desc.isEmpty()) "Netty 1.8.9 Server" else desc.take(50)

            encode125Kick("$motd\u00A7$online\u00A7$max")
        } catch (_: Exception) {
            null
        } finally {
            try { sock?.close() } catch (_: Exception) {}
        }
    }

    private fun extractText(node: Any?): String {
        return when (node) {
            is String -> node
            is JSONObject -> {
                val sb = StringBuilder()
                sb.append(node.optString("text", ""))
                val extra = node.optJSONArray("extra")
                if (extra != null) {
                    for (i in 0 until extra.length()) {
                        sb.append(extractText(extra.opt(i)))
                    }
                }
                sb.toString()
            }
            else -> ""
        }
    }

    private fun encode125Kick(reason: String): ByteArray {
        val utf16 = reason.toByteArray(StandardCharsets.UTF_16BE)
        val out = ByteArrayOutputStream(3 + utf16.size)
        out.write(0xFF)
        out.write((reason.length ushr 8) and 0xFF)
        out.write(reason.length and 0xFF)
        out.write(utf16)
        return out.toByteArray()
    }

    private fun sendPacket(out: DataOutputStream, payload: ByteArray) {
        val lenBuf = ByteArrayOutputStream(5)
        writeVarInt(lenBuf, payload.size)
        out.write(lenBuf.toByteArray())
        out.write(payload)
        out.flush()
    }

    private fun writeString(out: ByteArrayOutputStream, value: String) {
        val b = value.toByteArray(StandardCharsets.UTF_8)
        writeVarInt(out, b.size)
        out.write(b)
    }

    private fun writeVarInt(out: ByteArrayOutputStream, value: Int) {
        var v = value
        while (true) {
            if ((v and 0x7F.inv()) == 0) {
                out.write(v)
                return
            }
            out.write((v and 0x7F) or 0x80)
            v = v ushr 7
        }
    }

    private fun readVarInt(input: DataInputStream): Int {
        var numRead = 0
        var result = 0
        while (true) {
            val read = input.read()
            if (read < 0) throw java.io.EOFException()
            val value = read and 0x7F
            result = result or (value shl (7 * numRead))
            numRead++
            if (numRead > 5) throw IllegalStateException("VarInt too big")
            if ((read and 0x80) == 0) break
        }
        return result
    }
}
