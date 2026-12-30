package com.totoyo.game

/**
 * Brings a new version of the app itself. There are two of them, one for each way the app reaches a phone:
 * "direct" gets the APK from the own game server, "play" lets Google Play do it.
 *
 * The game shows everything with its own pictures. It gets a state number, the bytes done, the bytes in total and
 * a few lines of text: name of the version, 1 if it must be installed, 1 for Google Play, what went wrong, and
 * then one line for everything new.
 */
interface AppUpdater {
    /** Asks if there is a newer version. Does not disturb an update that runs. */
    fun look()

    /** Downloads it, or goes on where it stopped. */
    fun start()
    fun pause()

    /** Installs what was downloaded. The app ends for that. */
    fun install()

    /** The player is back in the app, maybe from a page of the phone settings. */
    fun resumed()
    fun close()

    companion object {
        // Same numbers as AppUpdate::State in host.h.
        const val NONE = 0
        const val AVAILABLE = 1
        const val RUNNING = 2
        const val PAUSED = 3
        const val CHECKING = 4
        const val READY = 5
        const val ALLOW = 6
        const val INSTALLING = 7
        const val FAILED = 8

        // What went wrong. The game has the words for it.
        const val NET = "net"
        const val SPACE = "space"
        const val DAMAGED = "damaged"
        const val OTHER_KEY = "key"
        const val REFUSED = "refused"

        fun text(name: String, must: Boolean, store: Boolean, problem: String = "", news: List<String> = emptyList()): ByteArray =
            (listOf(name, if (must) "1" else "0", if (store) "1" else "0", problem) + news).joinToString("\n").toByteArray()
    }
}

typealias AppUpdateReport = (state: Int, done: Long, total: Long, text: ByteArray) -> Unit
