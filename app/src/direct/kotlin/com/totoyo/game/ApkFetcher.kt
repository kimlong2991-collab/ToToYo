package com.totoyo.game

import com.totoyo.game.AppUpdater.Companion.AVAILABLE
import com.totoyo.game.AppUpdater.Companion.CHECKING
import com.totoyo.game.AppUpdater.Companion.DAMAGED
import com.totoyo.game.AppUpdater.Companion.FAILED
import com.totoyo.game.AppUpdater.Companion.NET
import com.totoyo.game.AppUpdater.Companion.NONE
import com.totoyo.game.AppUpdater.Companion.OTHER_KEY
import com.totoyo.game.AppUpdater.Companion.PAUSED
import com.totoyo.game.AppUpdater.Companion.READY
import com.totoyo.game.AppUpdater.Companion.RUNNING
import com.totoyo.game.AppUpdater.Companion.SPACE
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest

/**
 * Finds a newer APK on the game server and downloads it. It can pause and goes on where it stopped, also after the
 * app was closed. The file is used only if its size and SHA-256 are right and [trusted] says that it is this app
 * with the same key.
 *
 * [urls] are addresses of the same server. "URL/PACKAGE.txt" tells what is there, "URL/SUM.apk" is the file.
 */
class ApkFetcher(
    private val folder: File,
    private val urls: List<String>,
    private val app: String,
    private val installed: Long,
    private val trusted: (File) -> Boolean,
    private val report: AppUpdateReport,
) {
    class Offer(val code: Long, val name: String, val size: Long, val sum: String, val oldest: Long, val news: List<String>)

    @Volatile
    var offer: Offer? = null
        private set

    @Volatile
    private var worker: Worker? = null

    fun ready(offer: Offer) = File(folder, "${offer.sum}.apk")
    private fun part(offer: Offer) = File(folder, "${offer.sum}.part")

    @Synchronized
    fun look() {
        if (worker?.isAlive != true) worker = Worker(false).also { it.start() }
    }

    @Synchronized
    fun start() {
        val last = worker
        if (last != null && last.isAlive && last.download && !last.cancelled) return
        worker = Worker(true, last).also { it.start() }
    }

    @Synchronized
    fun pause() {
        worker?.cancel()
    }

    fun tell(state: Int, problem: String = "") {
        val o = offer ?: return report(NONE, 0, 0, ByteArray(0))
        val done = if (ready(o).isFile) o.size else part(o).length().coerceAtMost(o.size)
        report(state, done, o.size, AppUpdater.text(o.name, installed < o.oldest, false, problem, o.news))
    }

    private fun parse(text: String): Offer? {
        val lines = text.lines().map(String::trim)
        if (lines.firstOrNull() != "totoyo-app=1") return null
        fun value(key: String) = lines.firstOrNull { it.startsWith("$key=") }?.substringAfter('=')
        if (value("package") != app) return null
        val code = value("code")?.toLongOrNull() ?: return null
        val size = value("size")?.toLongOrNull()?.takeIf { it in 1..LARGEST } ?: return null
        val sum = value("sum")?.takeIf(SUM::matches) ?: return null // it becomes a file name
        val news = lines.filter { it.startsWith("news=") }.map { it.substringAfter('=').take(80) }.take(4)
        return Offer(code, value("name").orEmpty().take(24), size, sum, value("oldest")?.toLongOrNull() ?: 0, news)
    }

    private inner class Worker(val download: Boolean, private val before: Worker? = null) : Thread("App update") {
        @Volatile
        var cancelled = false
            private set

        @Volatile
        private var connection: HttpURLConnection? = null
        private var base = urls.first()

        fun cancel() {
            cancelled = true
            Thread { connection?.disconnect() }.start()
        }

        override fun run() {
            before?.join()
            val known = find()
            if (known != null) offer = known.takeIf { it.code > installed }
            val o = offer
            // Nothing new, or it is installed already: the files only take room.
            if (o == null) {
                if (known != null) folder.deleteRecursively()
                return if (known != null || !download) tell(NONE) else report(NONE, 0, 0, ByteArray(0))
            }
            folder.mkdirs()
            folder.listFiles()?.filter { it != ready(o) && it != part(o) }?.forEach { it.delete() }
            when {
                ready(o).isFile -> tell(READY)
                download -> fetchAll(o)
                else -> tell(if (part(o).length() > 0) PAUSED else AVAILABLE)
            }
        }

        private fun find(): Offer? {
            for (url in urls) {
                try {
                    val request = open("$url/$app.txt")
                    try {
                        if (request.responseCode != HttpURLConnection.HTTP_OK) continue
                        val text = request.inputStream.use { input -> ByteArray(16_384).let { b -> var n = 0; while (n < b.size) { val c = input.read(b, n, b.size - n); if (c < 0) break; n += c }; String(b, 0, n) } }
                        parse(text)?.let { base = url; return it }
                    } finally {
                        request.disconnect()
                    }
                } catch (_: IOException) {
                    // The next address.
                }
            }
            return null
        }

        private fun open(url: String): HttpURLConnection {
            val request = URL(url).openConnection() as HttpURLConnection
            connection = request
            request.connectTimeout = 15_000
            request.readTimeout = 15_000
            request.setRequestProperty("Accept-Encoding", "identity")
            return request
        }

        private fun fetchAll(o: Offer) {
            tell(RUNNING)
            // The phone needs the room twice: for the file and for the installed app.
            if (folder.usableSpace < (o.size - part(o).length()) + o.size + SPARE) return tell(FAILED, SPACE)
            var triesLeft = 4
            var damaged = false
            while (true) {
                val before = part(o).length()
                try {
                    if (before < o.size) fetch(o)
                } catch (_: IOException) {
                    if (part(o).length() == before) base = urls[(urls.indexOf(base) + 1) % urls.size]
                }
                if (cancelled) return tell(PAUSED)
                if (part(o).length() >= o.size) {
                    tell(CHECKING)
                    if (part(o).length() == o.size && checksum(part(o)) == o.sum) break
                    part(o).delete()
                    if (damaged) return tell(FAILED, DAMAGED)
                    damaged = true
                    continue
                }
                triesLeft = if (part(o).length() > before) 4 else triesLeft - 1
                if (triesLeft <= 0) return tell(FAILED, NET)
                sleep(1_000)
            }
            if (!part(o).renameTo(ready(o))) return tell(FAILED, SPACE)
            // Android would refuse it as well, but only with a riddle for the player.
            if (!trusted(ready(o))) {
                ready(o).delete()
                return tell(FAILED, OTHER_KEY)
            }
            tell(READY)
        }

        private fun fetch(o: Offer) {
            val have = part(o).length()
            val request = open("$base/${o.sum}.apk")
            try {
                if (have > 0) request.setRequestProperty("Range", "bytes=$have-")
                if (cancelled) return
                val goesOn = when (request.responseCode) {
                    HttpURLConnection.HTTP_PARTIAL -> request.getHeaderField("Content-Range")?.startsWith("bytes $have-") == true
                    HttpURLConnection.HTTP_OK -> false
                    else -> throw IOException("HTTP ${request.responseCode}")
                }
                var done = if (goesOn) have else 0L
                FileOutputStream(part(o), goesOn).use { output ->
                    request.inputStream.use { input ->
                        val buffer = ByteArray(64 * 1024)
                        while (!cancelled) {
                            val count = input.read(buffer)
                            if (count < 0) break
                            done += count
                            if (done > o.size) break
                            output.write(buffer, 0, count)
                            tell(RUNNING)
                        }
                    }
                }
                if (done > o.size) part(o).delete()
            } finally {
                request.disconnect()
            }
        }

        private fun checksum(file: File): String {
            val digest = MessageDigest.getInstance("SHA-256")
            file.inputStream().use { input ->
                val buffer = ByteArray(64 * 1024)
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
        private const val LARGEST = 1024L * 1024 * 1024
        private const val SPARE = 30L * 1024 * 1024
        private val SUM = Regex("[0-9a-f]{64}")
    }
}
