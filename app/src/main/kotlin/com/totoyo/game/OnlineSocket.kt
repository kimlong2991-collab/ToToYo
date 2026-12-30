package com.totoyo.game

import java.io.BufferedInputStream
import java.io.DataInputStream
import java.io.EOFException
import java.io.IOException
import java.net.InetSocketAddress
import java.net.Socket
import java.security.MessageDigest
import java.security.SecureRandom
import java.util.Base64
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import javax.net.ssl.SSLSocket
import javax.net.ssl.SSLSocketFactory

/**
 * Keeps one WebSocket to the game server open while the app is on the screen, and measures the ping.
 *
 * It needs no library. The connection is always encrypted, and the certificate must belong to the name of the
 * server. [plainPort] is only for tests on a computer.
 *
 * [onMessage] and [onState] are called from other threads.
 */
class OnlineSocket(
    private val onMessage: (ByteArray) -> Unit,
    private val onState: (state: Int, ping: Int) -> Unit,
    private val plainPort: Int = 0,
) {
    @Volatile private var host: String? = null
    private var hosts: List<String> = emptyList()
    @Volatile private var wanted = false
    @Volatile private var current: Line? = null
    private var keeper: Thread? = null
    private val lock = Object()

    /** All names lead to the same server. The first one that answers is used. */
    fun setHosts(names: List<String>) = synchronized(lock) {
        hosts = names
        setHost(names.firstOrNull())
    }

    /** null: there is no server, the game is offline. */
    fun setHost(name: String?) = synchronized(lock) {
        if (name == host) return
        host = name
        current?.close()
        lock.notifyAll()
        if (name == null) onState(NONE, 0)
    }

    fun start() = synchronized(lock) {
        wanted = true
        if (keeper == null) keeper = Thread(::keep, "Online").also { it.start() }
        lock.notifyAll()
    }

    fun stop() = synchronized(lock) {
        wanted = false
        current?.close()
        lock.notifyAll()
    }

    /** False if there is no connection. */
    fun send(message: ByteArray): Boolean = current?.send(message) ?: false

    private fun keep() {
        var failed = 0
        while (true) {
            val name = synchronized(lock) {
                if (!wanted) {
                    keeper = null // a start at this very moment begins a new one
                    return
                }
                host ?: run { lock.wait(); null }
            } ?: continue
            onState(CONNECTING, 0)
            val before = System.nanoTime()
            var answered = false
            try {
                Line(name).use { answered = true; it.run() }
            } catch (_: IOException) {
                // No signal, a sleeping server, a wrong certificate: all are tried again.
            }
            current = null
            onState(if (host == null) NONE else CONNECTING, 0)
            // A connection that worked for a while may come back at once. Others wait longer each time.
            failed = if (System.nanoTime() - before > 30_000_000_000L) 0 else failed + 1
            val pause = minOf(15_000L, 700L shl minOf(failed, 5)) + RANDOM.nextInt(600)
            synchronized(lock) {
                if (wanted && host == name) lock.wait(pause)
                if (!answered && host == name && name in hosts) host = hosts[(hosts.indexOf(name) + 1) % hosts.size]
            }
        }
    }

    private inner class Line(private val name: String) : AutoCloseable {
        private val socket: Socket
        private val input: DataInputStream
        private val queue = LinkedBlockingQueue<ByteArray>(200)
        @Volatile private var closed = false
        @Volatile private var ping = 0
        @Volatile private var pingAt = 0L

        init {
            val plain = Socket()
            try {
                plain.tcpNoDelay = true // small messages go out at once
                plain.connect(InetSocketAddress(name, if (plainPort > 0) plainPort else 443), 8_000)
                plain.soTimeout = 20_000 // the server answers every ping, so silence is a dead line
                socket = if (plainPort > 0) plain else secure(plain)
                input = DataInputStream(BufferedInputStream(socket.getInputStream(), 8192))
                greet()
            } catch (e: IOException) {
                plain.close()
                throw e
            }
        }

        private fun secure(plain: Socket): Socket {
            val socket = (SSLSocketFactory.getDefault() as SSLSocketFactory).createSocket(plain, name, 443, true) as SSLSocket
            // Without this line Java would take the certificate of any other website.
            socket.sslParameters = socket.sslParameters.apply { endpointIdentificationAlgorithm = "HTTPS" }
            socket.startHandshake()
            return socket
        }

        private fun greet() {
            val key = Base64.getEncoder().encodeToString(ByteArray(16).also(RANDOM::nextBytes))
            val text = "GET /ws HTTP/1.1\r\nHost: $name\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n" +
                "Sec-WebSocket-Key: $key\r\nSec-WebSocket-Version: 13\r\n\r\n"
            socket.getOutputStream().apply { write(text.toByteArray()) }.flush()
            val head = StringBuilder()
            while (!head.endsWith("\r\n\r\n")) {
                val c = input.read()
                if (c < 0 || head.length > 8192) throw IOException("no answer")
                head.append(c.toChar())
            }
            val sum = MessageDigest.getInstance("SHA-1").digest((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").toByteArray())
            val lines = head.split("\r\n")
            val accepted = lines.any { it.startsWith("Sec-WebSocket-Accept:", ignoreCase = true) && it.substringAfter(':').trim() == Base64.getEncoder().encodeToString(sum) }
            if (!lines[0].startsWith("HTTP/1.1 101") || !accepted) throw IOException("this is no game server")
        }

        fun send(message: ByteArray): Boolean = !closed && queue.offer(message)

        override fun close() {
            closed = true
            // Closing can block for a moment, so it is not done on the caller.
            Thread { runCatching { socket.close() } }.start()
        }

        fun run() {
            synchronized(lock) {
                if (!wanted || host != name) return
                current = this
            }
            onState(OPEN, 0)
            val writer = Thread(::write, "Online send").also { it.start() }
            try {
                while (!closed) read()
            } finally {
                closed = true
                writer.interrupt()
            }
        }

        private fun write() {
            try {
                val output = socket.getOutputStream()
                var next = System.nanoTime()
                while (!closed) {
                    val wait = next - System.nanoTime()
                    val message = if (wait > 0) queue.poll(wait, TimeUnit.NANOSECONDS) else null
                    if (message != null) {
                        output.write(frame(kindOf(message), message))
                    } else if (System.nanoTime() >= next) {
                        next = System.nanoTime() + PING_NANOS
                        pingAt = System.nanoTime()
                        output.write(frame(TEXT, "{\"t\":\"ping\",\"n\":0,\"ms\":$ping}".toByteArray()))
                    }
                    output.flush()
                }
            } catch (_: IOException) {
                close()
            } catch (_: InterruptedException) {
                // The line is over.
            }
        }

        private fun read() {
            val first = input.readUnsignedByte()
            var length = (input.readUnsignedByte() and 0x7f).toLong()
            if (length == 126L) length = input.readUnsignedShort().toLong()
            if (length == 127L) length = input.readLong()
            if (length < 0 || length > LONGEST) throw IOException("too long")
            val data = ByteArray(length.toInt()).also { input.readFully(it) }
            when (first and 0x0f) {
                TEXT -> if (data.size < 40 && String(data, Charsets.UTF_8).startsWith("{\"t\":\"pong\"")) {
                    val now = ((System.nanoTime() - pingAt) / 1_000_000L).toInt().coerceIn(1, 9_999)
                    // Softer, so that the number does not jump.
                    ping = if (ping == 0) now else (ping * 2 + now) / 3
                    onState(OPEN, ping)
                } else {
                    onMessage(data)
                }
                BINARY -> onMessage(data)
                CLOSE -> throw EOFException()
                PING, PONG -> Unit
                else -> throw IOException("strange message")
            }
        }
    }

    companion object {
        // Same numbers as NetStatus::State in host.h.
        const val NONE = 0
        const val CONNECTING = 1
        const val OPEN = 2

        private const val TEXT = 1
        private const val BINARY = 2
        private const val CLOSE = 8
        private const val PING = 9
        private const val PONG = 10
        private const val LONGEST = 1L shl 20
        private const val PING_NANOS = 3_000_000_000L
        private val RANDOM = SecureRandom()

        /** Everything that happens in a match is short binary messages. They start with a number below 32, text starts with "{". */
        fun kindOf(message: ByteArray): Int = if (message.isNotEmpty() && message[0] in 0..31) BINARY else TEXT

        /** Messages of a phone must be masked, says the standard. */
        fun frame(code: Int, data: ByteArray): ByteArray {
            val head = if (data.size < 126) byteArrayOf((0x80 or code).toByte(), (0x80 or data.size).toByte())
            else byteArrayOf((0x80 or code).toByte(), (0x80 or 126).toByte(), (data.size shr 8).toByte(), data.size.toByte())
            require(data.size < 65_536)
            val mask = ByteArray(4).also(RANDOM::nextBytes)
            val body = ByteArray(data.size) { (data[it].toInt() xor mask[it and 3].toInt()).toByte() }
            return head + mask + body
        }
    }
}
