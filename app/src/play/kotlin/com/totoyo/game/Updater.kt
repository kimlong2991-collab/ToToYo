package com.totoyo.game

import android.app.Activity
import androidx.activity.result.contract.ActivityResultContracts
import com.google.android.play.core.appupdate.AppUpdateInfo
import com.google.android.play.core.appupdate.AppUpdateManagerFactory
import com.google.android.play.core.appupdate.AppUpdateOptions
import com.google.android.play.core.install.InstallState
import com.google.android.play.core.install.InstallStateUpdatedListener
import com.google.android.play.core.install.model.AppUpdateType
import com.google.android.play.core.install.model.InstallStatus
import com.google.android.play.core.install.model.UpdateAvailability
import com.totoyo.game.AppUpdater.Companion.AVAILABLE
import com.totoyo.game.AppUpdater.Companion.FAILED
import com.totoyo.game.AppUpdater.Companion.INSTALLING
import com.totoyo.game.AppUpdater.Companion.NET
import com.totoyo.game.AppUpdater.Companion.NONE
import com.totoyo.game.AppUpdater.Companion.READY
import com.totoyo.game.AppUpdater.Companion.RUNNING

fun makeUpdater(activity: MainActivity, @Suppress("UNUSED_PARAMETER") servers: List<String>, report: AppUpdateReport): AppUpdater =
    PlayUpdater(activity, report)

/**
 * Updates from Google Play, in the background ("flexible"), while the game shows how far it is. An app from the
 * store must not bring an APK by itself, so that part is only in the other version.
 */
private class PlayUpdater(private val activity: MainActivity, private val report: AppUpdateReport) : AppUpdater {
    private val manager = AppUpdateManagerFactory.create(activity)
    private var must = false
    private var total = 0L

    @Volatile
    private var state = NONE

    // Google Play asks the player with its own window first.
    private val question = activity.registerForActivityResult(ActivityResultContracts.StartIntentSenderForResult()) { result ->
        if (result.resultCode == Activity.RESULT_OK) {
            if (state == AVAILABLE) tell(RUNNING)
        } else if (state != READY && state != RUNNING) {
            tell(AVAILABLE)
        }
    }

    private val listener = InstallStateUpdatedListener(::changed)

    init {
        manager.registerListener(listener)
        look()
    }

    private fun tell(now: Int, done: Long = 0, problem: String = "") {
        state = now
        report(now, if (now == READY) total else done, total, AppUpdater.text("", must, true, problem))
    }

    private fun changed(now: InstallState) {
        if (now.totalBytesToDownload() > 0) total = now.totalBytesToDownload()
        show(now.installStatus(), now.bytesDownloaded())
    }

    private fun show(status: Int, done: Long) {
        when (status) {
            InstallStatus.PENDING, InstallStatus.DOWNLOADING -> tell(RUNNING, done)
            InstallStatus.DOWNLOADED -> tell(READY)
            InstallStatus.INSTALLING -> tell(INSTALLING, total)
            InstallStatus.FAILED -> tell(FAILED, 0, NET)
            InstallStatus.CANCELED -> tell(AVAILABLE)
            else -> Unit
        }
    }

    private fun ask(then: (AppUpdateInfo) -> Unit) {
        // Not from Google Play, or no internet: there is simply no update.
        manager.appUpdateInfo.addOnSuccessListener { then(it) }.addOnFailureListener { if (state == NONE) tell(NONE) }
    }

    override fun look() = ask { info ->
        must = info.updatePriority() >= 4
        if (info.totalBytesToDownload() > 0) total = info.totalBytesToDownload()
        when {
            info.installStatus() != InstallStatus.UNKNOWN && info.installStatus() != InstallStatus.FAILED && info.installStatus() != InstallStatus.CANCELED &&
                info.installStatus() != InstallStatus.INSTALLED -> show(info.installStatus(), info.bytesDownloaded())
            info.updateAvailability() == UpdateAvailability.UPDATE_AVAILABLE && info.isUpdateTypeAllowed(AppUpdateType.FLEXIBLE) -> tell(AVAILABLE)
            else -> tell(NONE)
        }
    }

    override fun start() = ask { info ->
        // Every answer of Google Play can start an update only once, so it is always a fresh one.
        if (info.updateAvailability() == UpdateAvailability.UPDATE_AVAILABLE && info.isUpdateTypeAllowed(AppUpdateType.FLEXIBLE)) {
            activity.runOnUiThread { manager.startUpdateFlowForResult(info, question, AppUpdateOptions.newBuilder(AppUpdateType.FLEXIBLE).build()) }
        } else {
            look()
        }
    }

    // Google Play has no pause.
    override fun pause() = Unit

    override fun install() {
        tell(INSTALLING, total)
        manager.completeUpdate().addOnFailureListener { look() }
    }

    override fun resumed() = look()

    override fun close() = manager.unregisterListener(listener)
}
