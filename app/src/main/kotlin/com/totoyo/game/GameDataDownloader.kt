package com.totoyo.game

import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest

/**
 * Downloads the game data pack. It can pause, continues where it stopped even after the app was
 * closed, and only installs a file whose SHA-256 is the expected one.
 *
 * [onStatus] gets one of the state numbers below, the bytes done and the bytes in total. It is
 * called from several threads.
 */
class GameDataDownloader(
    private val folder: File,
    private val url: String,
    private val size: Long,
    private val sha256: String,
    private val onStatus: (state: Int, done: Long, total: Long) -> Unit,
) {
    private val finished = File(folder, "totoyo-data.pak")
    private val marker = File(folder, "totoyo-data.sha256")

    // The checksum in the name keeps parts of different versions apart.
    private val part = File(folder, "${sha256.take(16)}.part")

    @Volatile
    private var worker: Worker? = null

    /** Looks at what is already on the phone. Call it once at the start. */
    fun refresh() {
        if (finished.length() == size && marker.isFile && marker.readText() == sha256) {
            onStatus(READY, size, size)
            return
        }
        // Clean up after an older version of the game data.
        folder.listFiles()?.filter { it != part }?.forEach { it.delete() }
        onStatus(if (part.length() > 0) PAUSED else IDLE, part.length(), size)
    }

    @Synchronized
    fun start() {
        val last = worker
        if (last != null && last.isAlive && !last.cancelled) return
        worker = Worker(last).also { it.start() }
    }

    @Synchronized
    fun pause() {
        worker?.cancel()
    }

    /** [before] is the last worker. It must end first, because both write to the same file. */
    private inner class Worker(private val before: Worker?) : Thread("GameData") {
        @Volatile
        var cancelled = false
            private set

        @Volatile
        private var connection: HttpURLConnection? = null

        fun cancel() {
            cancelled = true
            // Closing the connection can block for a moment, so it is not done on the caller.
            Thread { connection?.disconnect() }.start()
        }

        override fun run() {
            before?.join()
            val state = try {
                if (cancelled) PAUSED else download()
            } catch (_: IOException) {
                FAILED
            }
            if (state == READY) {
                onStatus(READY, size, size)
            } else {
                onStatus(if (cancelled) PAUSED else state, part.length(), size)
            }
        }

        private fun download(): Int {
            folder.mkdirs()
            onStatus(RUNNING, part.length(), size)
            var triesLeft = 4
            while (part.length() < size) {
                val before = part.length()
                if (folder.usableSpace < size - before + SPARE_BYTES) return FAILED
                try {
                    fetch()
                } catch (_: IOException) {
                    // A weak signal is normal on phones: try again as long as it moves on.
                }
                if (cancelled) return PAUSED
                if (part.length() >= size) break
                triesLeft = if (part.length() > before) 4 else triesLeft - 1
                if (triesLeft == 0) return FAILED
                sleep(RETRY_MILLIS)
            }
            onStatus(CHECKING, size, size)
            if (part.length() != size || checksum(part) != sha256) {
                part.delete()
                return FAILED
            }
            finished.delete()
            if (!part.renameTo(finished)) return FAILED
            marker.writeText(sha256)
            return READY
        }

        private fun fetch() {
            val have = part.length()
            val request = URL(url).openConnection() as HttpURLConnection
            connection = request
            try {
                request.connectTimeout = TIMEOUT_MILLIS
                request.readTimeout = TIMEOUT_MILLIS
                request.setRequestProperty("Accept-Encoding", "identity")
                if (have > 0) request.setRequestProperty("Range", "bytes=$have-")
                if (cancelled) return
                val continues = when (request.responseCode) {
                    HttpURLConnection.HTTP_PARTIAL ->
                        request.getHeaderField("Content-Range")?.startsWith("bytes $have-") == true
                    HttpURLConnection.HTTP_OK -> false
                    else -> throw IOException("HTTP ${request.responseCode}")
                }
                // A server that cannot continue sends the whole file again.
                var done = if (continues) have else 0L
                FileOutputStream(part, continues).use { output ->
                    request.inputStream.use { input ->
                        val buffer = ByteArray(BUFFER_BYTES)
                        while (!cancelled) {
                            val count = input.read(buffer)
                            if (count < 0) break
                            if (done + count > size) throw IOException("The file is too long")
                            output.write(buffer, 0, count)
                            done += count
                            onStatus(RUNNING, done, size)
                        }
                    }
                }
            } finally {
                request.disconnect()
            }
        }

        private fun checksum(file: File): String {
            val digest = MessageDigest.getInstance("SHA-256")
            file.inputStream().use { input ->
                val buffer = ByteArray(BUFFER_BYTES)
                while (true) {
                    val count = input.read(buffer)
                    if (count < 0) break
                    digest.update(buffer, 0, count)
                }
            }
            return digest.digest().joinToString("") { "%02x".format(it) }
        }
    }

    companion object {
        // Same numbers as DownloadStatus::State in host.h.
        const val IDLE = 0
        const val RUNNING = 1
        const val PAUSED = 2
        const val CHECKING = 3
        const val READY = 4
        const val FAILED = 5

        private const val TIMEOUT_MILLIS = 15_000
        private const val RETRY_MILLIS = 1_000L
        private const val BUFFER_BYTES = 64 * 1024
        private const val SPARE_BYTES = 20L * 1024 * 1024
    }
}
