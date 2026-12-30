package com.totoyo.game

import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageInfo
import android.content.pm.PackageInstaller
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.provider.Settings
import androidx.core.content.ContextCompat
import androidx.core.content.IntentCompat
import androidx.core.content.pm.PackageInfoCompat
import com.totoyo.game.AppUpdater.Companion.ALLOW
import com.totoyo.game.AppUpdater.Companion.FAILED
import com.totoyo.game.AppUpdater.Companion.INSTALLING
import com.totoyo.game.AppUpdater.Companion.OTHER_KEY
import com.totoyo.game.AppUpdater.Companion.READY
import com.totoyo.game.AppUpdater.Companion.REFUSED
import com.totoyo.game.AppUpdater.Companion.SPACE
import java.io.File
import java.io.IOException

fun makeUpdater(activity: MainActivity, servers: List<String>, report: AppUpdateReport): AppUpdater = DirectUpdater(activity, servers, report)

/** Updates from the own game server. Android itself asks the player before it installs something. */
private class DirectUpdater(private val activity: MainActivity, servers: List<String>, report: AppUpdateReport) : AppUpdater {
    private val packages: PackageManager = activity.packageManager
    private val own: PackageInfo = packages.getPackageInfo(activity.packageName, signatureFlag())

    @Volatile
    private var state = AppUpdater.NONE
    private val fetcher = ApkFetcher(
        folder = File(activity.filesDir, "update"),
        urls = servers.map { "https://$it/app" },
        app = activity.packageName,
        installed = PackageInfoCompat.getLongVersionCode(own),
        trusted = ::isOurs,
        report = { s, done, total, text -> state = s; report(s, done, total, text) },
    )

    private val answers = object : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) = answer(intent)
    }

    init {
        ContextCompat.registerReceiver(activity, answers, IntentFilter(action()), ContextCompat.RECEIVER_NOT_EXPORTED)
        fetcher.look()
    }

    override fun look() {
        if (state != INSTALLING) fetcher.look()
    }

    override fun start() = fetcher.start()
    override fun pause() = fetcher.pause()

    override fun close() {
        fetcher.pause()
        activity.unregisterReceiver(answers)
    }

    override fun resumed() {
        if (state == ALLOW && packages.canRequestPackageInstalls()) {
            install()
        } else if (state == INSTALLING) {
            // The question of Android was left without an answer.
            activity.window.decorView.postDelayed({ if (state == INSTALLING) fetcher.tell(READY) }, 5_000)
        }
    }

    override fun install() {
        val file = fetcher.offer?.let(fetcher::ready)?.takeIf(File::isFile) ?: return fetcher.start()
        if (state == INSTALLING) return
        if (!packages.canRequestPackageInstalls()) {
            // One switch in the settings of the phone, only for this app. resumed() goes on.
            fetcher.tell(ALLOW)
            activity.runOnUiThread { open(Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:${activity.packageName}"))) }
            return
        }
        fetcher.tell(INSTALLING)
        Thread({ hand(file) }, "Install").start()
    }

    /** Gives the file to the installer of Android. */
    private fun hand(file: File) {
        val installer = packages.packageInstaller
        try {
            // From a try that did not end.
            installer.mySessions.forEach { runCatching { installer.abandonSession(it.sessionId) } }
            val params = PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL)
            params.setAppPackageName(activity.packageName)
            params.setSize(file.length())
            // If this app has installed itself before, new phones do not ask again.
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED)
            installer.openSession(installer.createSession(params)).use { session ->
                session.openWrite("ToToYo", 0, file.length()).use { output ->
                    file.inputStream().use { it.copyTo(output, 256 * 1024) }
                    session.fsync(output)
                }
                // The installer writes its answer into the intent, so it must be changeable. It names this app, so nobody else gets it.
                val changeable = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) PendingIntent.FLAG_MUTABLE else 0
                val answer = PendingIntent.getBroadcast(activity, 1, Intent(action()).setPackage(activity.packageName), PendingIntent.FLAG_UPDATE_CURRENT or changeable)
                session.commit(answer.intentSender)
            }
        } catch (_: IOException) {
            fetcher.tell(FAILED, SPACE)
        } catch (_: RuntimeException) {
            fetcher.tell(FAILED, REFUSED)
        }
    }

    private fun answer(intent: Intent) {
        when (intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE)) {
            PackageInstaller.STATUS_PENDING_USER_ACTION ->
                IntentCompat.getParcelableExtra(intent, Intent.EXTRA_INTENT, Intent::class.java)?.let(::open)
            PackageInstaller.STATUS_SUCCESS -> Unit // the new version takes over
            PackageInstaller.STATUS_FAILURE_ABORTED -> fetcher.tell(READY)
            PackageInstaller.STATUS_FAILURE_STORAGE -> fetcher.tell(FAILED, SPACE)
            PackageInstaller.STATUS_FAILURE_CONFLICT -> fetcher.tell(FAILED, OTHER_KEY)
            else -> fetcher.tell(FAILED, REFUSED)
        }
    }

    private fun open(intent: Intent) {
        try {
            activity.startActivity(intent)
        } catch (_: RuntimeException) {
            fetcher.tell(FAILED, REFUSED)
        }
    }

    private fun action() = "${activity.packageName}.INSTALLED"

    private fun signatureFlag(): Int =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) PackageManager.GET_SIGNING_CERTIFICATES
        else @Suppress("DEPRECATION") PackageManager.GET_SIGNATURES

    private fun keys(info: PackageInfo): Set<String> {
        val all = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) info.signingInfo?.apkContentsSigners
        else @Suppress("DEPRECATION") info.signatures
        return all.orEmpty().filterNotNull().map { it.toCharsString() }.toSet()
    }

    /** The same app, newer, and signed with the same key. */
    private fun isOurs(file: File): Boolean {
        val info = packages.getPackageArchiveInfo(file.path, signatureFlag()) ?: return false
        val theirs = keys(info)
        // Some phones do not tell the key of a file. Then Android checks it alone, as it always does.
        return info.packageName == activity.packageName && PackageInfoCompat.getLongVersionCode(info) > PackageInfoCompat.getLongVersionCode(own) &&
            (theirs.isEmpty() || theirs == keys(own))
    }
}
