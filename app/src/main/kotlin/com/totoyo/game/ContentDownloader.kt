package com.totoyo.game

import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest

/**
 * Keeps the skins, maps and pictures of the game up to date without a new version of the app.
 *
 * A small list on the server names every file with its size and SHA-256. Only files that are not on the
 * phone yet are downloaded. The download can pause and continues where it stopped, also after the app was
 * closed. The new list is used only after every file was checked, so the game never sees half an update.
 *
 * The list on GitHub can name the game server with a line like "server=play.example.com". From then on the list and the
 * files come from there, so that the admin page decides. [onServer] hears its name, or null.
 *
 * The app itself has only the program. The game cannot start without the files named in [needed], so a list
 * that has them all always wins over one that does not, whatever its number is.
 *
 * [onStatus] gets one of the state numbers below, the bytes done, the bytes in total and the number of the
 * newest update that is known. It is called from several threads.
 */
class ContentDownloader(
    private val folder: File,
    private val listUrl: String,
    private val filesUrl: String,
    private val onServer: (String?) -> Unit = {},
    private val serverUrl: (String) -> String = { "https://$it/content" },
    private val needed: Set<String> = emptySet(),
    private val onStatus: (state: Int, done: Long, total: Long, revision: Int) -> Unit,
) {
    private data class Item(val sum: String, val size: Long)
    private class Listing(val text: String, val revision: Int, val items: List<Item>, val names: Set<String>, val server: String?) {
        val total = items.sumOf { it.size }
    }

    private val installedFile = File(folder, "installed.txt")
    private val availableFile = File(folder, "available.txt")
    private val serverFile = File(folder, "server.txt")

    @Volatile
    private var worker: Worker? = null

    /** Shows what is on the phone, then asks the server for news. Call it once at the start. */
    fun refresh() {
        knownServer()?.let(onServer)
        val installed = installed()?.takeIf(::complete)
        if (installed != null) {
            onStatus(READY, installed.total, installed.total, installed.revision)
        } else {
            onStatus(IDLE, 0, 0, 0)
        }
        run(download = false)
    }

    /** Downloads the newest update, or looks for one if none is known. */
    fun start() = run(download = true)

    /** Looks for something new without downloading it. A running download is not disturbed. */
    fun look() {
        if (worker?.isAlive != true) run(download = false)
    }

    @Synchronized
    fun pause() {
        worker?.cancel()
    }

    @Synchronized
    private fun run(download: Boolean) {
        val last = worker
        if (last != null && last.isAlive && !last.cancelled && last.download == download) return
        worker = Worker(last, download).also { it.start() }
    }

    private fun parse(text: String): Listing? {
        val lines = text.lines().map { it.trimEnd() }
        if (lines.firstOrNull() != "totoyo-content=$FORMAT") return null
        var revision = 0
        var server: String? = null
        val items = mutableListOf<Item>()
        val names = mutableSetOf<String>()
        for (line in lines) {
            when {
                line.startsWith("revision=") -> revision = line.substringAfter('=').toIntOrNull() ?: return null
                line.startsWith("server=") -> server = line.substringAfter('=').takeIf(HOST::matches)
                line.startsWith("file=") -> {
                    val parts = line.substringAfter('=').split(' ', limit = 3)
                    val size = parts.getOrNull(1)?.toLongOrNull() ?: return null
                    // The sum becomes a file name, so nothing else than a sum may be in it.
                    if (parts.size != 3 || !SUM.matches(parts[0]) || size !in 1..LARGEST_FILE) return null
                    items += Item(parts[0], size)
                    names += parts[2]
                }
            }
        }
        if (revision < 1 || items.isEmpty() || items.size > MOST_FILES) return null
        return Listing(text, revision, items.distinct(), names, server)
    }

    private fun complete(list: Listing) = list.names.containsAll(needed)

    private fun knownServer(): String? = try {
        if (serverFile.isFile) serverFile.readText().trim().takeIf(HOST::matches) else null
    } catch (_: IOException) {
        null
    }

    private fun read(file: File): Listing? = try {
        if (file.isFile) parse(file.readText()) else null
    } catch (_: IOException) {
        null
    }

    private fun installed(): Listing? = read(installedFile)?.takeIf { list -> list.items.all(::isThere) }

    private fun ready(item: Item) = File(folder, "${item.sum}.bin")
    private fun part(item: Item) = File(folder, "${item.sum}.part")
    private fun isThere(item: Item) = ready(item).length() == item.size

    /** [before] is the last worker. It must end first, because both write to the same files. */
    private inner class Worker(private val before: Worker?, val download: Boolean) : Thread("Content") {
        @Volatile
        var cancelled = false
            private set

        @Volatile
        private var connection: HttpURLConnection? = null

        private var known: Listing? = null
        private var missing: List<Item> = emptyList()
        private var total = 0L
        private var sources = listOf(filesUrl)
        private var source = filesUrl

        fun cancel() {
            cancelled = true
            // Closing the connection can block for a moment, so it is not done on the caller.
            Thread { connection?.disconnect() }.start()
        }

        override fun run() {
            before?.join()
            try {
                folder.mkdirs()
                look()
                when {
                    known == null -> tellInstalled()
                    download && !cancelled -> tell(fetchAll())
                    // Only small changes without new files need no question.
                    missing.isEmpty() && !cancelled -> tell(install())
                    else -> tell(if (done() > 0) PAUSED else IDLE)
                }
            } catch (_: IOException) {
                tell(if (cancelled) PAUSED else FAILED)
            }
        }

        private fun done() = missing.sumOf { if (isThere(it)) it.size else part(it).length().coerceAtMost(it.size) }

        private fun tell(state: Int) {
            val list = known ?: return tellInstalled()
            if (state == READY) {
                onStatus(READY, list.total, list.total, list.revision)
            } else {
                onStatus(if (cancelled && state != IDLE) PAUSED else state, done(), total, list.revision)
            }
        }

        private fun tellInstalled() {
            val list = installed()?.takeIf(::complete)
            if (list != null) onStatus(READY, list.total, list.total, list.revision) else onStatus(IDLE, 0, 0, 0)
        }

        /** Finds the newest list that is not installed yet: from the server, or the one from last time. */
        private fun look() {
            val installed = installed()
            val fromGitHub = fetchList(listUrl)
            if (fromGitHub != null && fromGitHub.server != knownServer()) {
                if (fromGitHub.server != null) serverFile.writeText(fromGitHub.server) else serverFile.delete()
                onServer(fromGitHub.server)
            }
            // The game server knows it better. Its numbers are always higher. Only when it does not have
            // everything that this version of the app needs, the list on GitHub takes its place.
            val fromServer = knownServer()?.let { fetchList(serverUrl(it) + "/content-1.txt") }
            val found = listOfNotNull(fromServer, fromGitHub)
            val best = found.firstOrNull(::complete)
            if (best != null) availableFile.writeText(best.text)
            val newest = best ?: read(availableFile)?.takeIf(::complete)
            val old = installed?.takeIf(::complete)
            if (newest == null || (old != null && newest.revision <= old.revision)) {
                cleanUp(listOfNotNull(installed))
                return
            }
            known = newest
            val server = knownServer()
            // Files are named by what is in them, so the same file can come from both places.
            val near = server?.let { serverUrl(it) + "/files" }
            sources = if (newest.revision >= SERVER_REVISION) listOfNotNull(near, filesUrl) else listOfNotNull(filesUrl, near)
            source = sources.first()
            missing = newest.items.filterNot(::isThere)
            total = missing.sumOf { it.size }
            cleanUp(listOfNotNull(installed, newest))
        }

        /** Files of older updates only take room. */
        private fun cleanUp(used: List<Listing>) {
            val keep = used.flatMap { it.items }.flatMap { listOf(ready(it), part(it)) }.toSet() + installedFile + availableFile + serverFile
            folder.listFiles()?.filter { it !in keep }?.forEach { it.delete() }
        }

        private fun fetchList(url: String): Listing? = try {
            parse(fetchText(url))
        } catch (_: IOException) {
            null
        }

        private fun fetchText(url: String): String {
            val request = open(url)
            try {
                if (request.responseCode != HttpURLConnection.HTTP_OK) throw IOException("HTTP ${request.responseCode}")
                val bytes = request.inputStream.use { input ->
                    val buffer = ByteArray(LONGEST_LIST + 1)
                    var have = 0
                    while (have < buffer.size) {
                        val count = input.read(buffer, have, buffer.size - have)
                        if (count < 0) break
                        have += count
                    }
                    if (have > LONGEST_LIST) throw IOException("The list is too long")
                    buffer.copyOf(have)
                }
                return String(bytes, Charsets.UTF_8)
            } finally {
                request.disconnect()
            }
        }

        private fun open(url: String): HttpURLConnection {
            val request = URL(url).openConnection() as HttpURLConnection
            connection = request
            request.connectTimeout = TIMEOUT_MILLIS
            request.readTimeout = TIMEOUT_MILLIS
            request.setRequestProperty("Accept-Encoding", "identity")
            return request
        }

        private fun fetchAll(): Int {
            onStatus(RUNNING, done(), total, known!!.revision)
            if (folder.usableSpace < total - done() + SPARE_BYTES) return FAILED
            for (item in missing) {
                var triesLeft = 4
                var place = 0
                source = sources[place]
                while (!isThere(item)) {
                    val before = part(item).length()
                    try {
                        if (before < item.size) fetch(item)
                    } catch (_: IOException) {
                        // A weak signal is normal on phones: try again as long as it moves on.
                    }
                    if (cancelled) return PAUSED
                    if (part(item).length() >= item.size) {
                        if (part(item).length() == item.size && checksum(part(item)) == item.sum && part(item).renameTo(ready(item))) break
                        part(item).delete()
                        triesLeft = minOf(triesLeft, 2)
                    }
                    triesLeft = if (part(item).length() > before) 4 else triesLeft - 1
                    if (triesLeft <= 0) {
                        if (++place >= sources.size) return FAILED
                        source = sources[place]
                        triesLeft = 3
                    }
                    sleep(RETRY_MILLIS)
                }
            }
            onStatus(CHECKING, total, total, known!!.revision)
            return install()
        }

        private fun install(): Int {
            val list = known ?: return FAILED
            if (!list.items.all(::isThere)) return FAILED
            // One step, so there is always a complete list.
            val next = File(folder, "installed.new")
            next.writeText(list.text)
            return if (next.renameTo(installedFile)) READY else FAILED
        }

        private fun fetch(item: Item) {
            val part = part(item)
            val have = part.length()
            val others = done() - have
            val request = open("$source/${item.sum}.bin")
            try {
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
                            if (done + count > item.size) {
                                part.delete()
                                throw IOException("The file is too long")
                            }
                            output.write(buffer, 0, count)
                            done += count
                            onStatus(RUNNING, others + done, total, known!!.revision)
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

        // The same limits as in game/content.cpp.
        private const val FORMAT = 1
        private const val MOST_FILES = 400
        private const val LARGEST_FILE = 64L * 1024 * 1024
        private const val LONGEST_LIST = 256 * 1024
        private const val SERVER_REVISION = 100_000
        private val SUM = Regex("[0-9a-f]{64}")
        private val HOST = Regex("[a-z0-9]([a-z0-9-]*[a-z0-9])?(\\.[a-z0-9-]+)+")

        private const val TIMEOUT_MILLIS = 15_000
        private const val RETRY_MILLIS = 1_000L
        private const val BUFFER_BYTES = 64 * 1024
        private const val SPARE_BYTES = 20L * 1024 * 1024
    }
}
