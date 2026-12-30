package com.totoyo.game

import android.Manifest
import android.content.pm.PackageManager
import android.net.ConnectivityManager
import android.os.Build
import android.os.Bundle
import android.view.Display
import android.view.WindowManager
import androidx.activity.OnBackPressedCallback
import androidx.activity.result.contract.ActivityResultContracts
import androidx.annotation.Keep
import androidx.core.content.ContextCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import com.google.androidgamesdk.GameActivity
import java.io.File
import java.security.MessageDigest
import kotlin.math.abs
import kotlin.math.roundToInt

/**
 * Thin host: a full-screen window, the Back button, the download of new content and of new versions of the app.
 * All game code is C++ in libtotoyo.so.
 */
@Keep
class MainActivity : GameActivity() {

    private lateinit var downloader: ContentDownloader
    private lateinit var updater: AppUpdater
    private val online = OnlineSocket(::onNetMessage, ::onNetState)

    // Voice chat. The question appears only when the player turns the microphone on.
    private val microphoneQuestion = registerForActivityResult(ActivityResultContracts.RequestPermission()) { allowed ->
        onMicrophoneAnswer(allowed)
    }

    // C++ functions, in android_host.cpp.
    private external fun onBackPress()
    private external fun onDownloadStatus(state: Int, done: Long, total: Long, revision: Int)
    private external fun onAppUpdate(state: Int, done: Long, total: Long, text: ByteArray)
    private external fun onAppKey(key: ByteArray)
    private external fun onScreenRate(rate: Int)
    private external fun onNetMessage(message: ByteArray)
    private external fun onNetState(state: Int, ping: Int)
    private external fun onMicrophoneAnswer(allowed: Boolean)

    override fun onCreate(savedInstanceState: Bundle?) {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        drawBehindCameraCutout()

        onScreenRate(screenModes().maxOfOrNull { it.refreshRate }?.roundToInt() ?: 60)

        onAppKey(signedBy().toByteArray())

        // The address of the own game server. All data and the online game come from there.
        val servers = listOf(assets.open("server.txt").bufferedReader().use { it.readText().trim() })
        online.setHosts(servers)

        // The game reads the status at its start, so look before it runs.
        downloader = ContentDownloader(
            folder = File(filesDir, "content"),
            url = "https://${servers.first()}/content",
            onStatus = ::onDownloadStatus,
            needed = assets.open("needed.txt").bufferedReader().useLines { lines -> lines.map(String::trim).filter(String::isNotEmpty).toSet() },
        )
        downloader.refresh()
        updater = makeUpdater(this, servers, ::onAppUpdate)
        // From versions before 0.14.0.
        Thread { File(filesDir, "gamedata").deleteRecursively() }.start()

        super.onCreate(savedInstanceState)
        hideSystemBars()
        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() = onBackPress()
        })
    }

    override fun onStart() {
        super.onStart()
        online.start()
    }

    override fun onResume() {
        super.onResume()
        updater.resumed()
    }

    // In the background the player is offline, and the phone can rest.
    override fun onStop() {
        online.stop()
        super.onStop()
    }

    override fun onDestroy() {
        downloader.pause()
        updater.close()
        super.onDestroy()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (!hasFocus) return
        hideSystemBars()
        // Some phones show the gesture bar again right after the app opens.
        window.decorView.postDelayed(::hideSystemBars, 600)
        window.decorView.postDelayed(::hideSystemBars, 2_500)
    }

    /** The SHA-256 of the key that signed this app. The server compares it with the real one. */
    private fun signedBy(): String = try {
        val signature = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            packageManager.getPackageInfo(packageName, PackageManager.GET_SIGNING_CERTIFICATES).signingInfo?.apkContentsSigners
        } else {
            @Suppress("DEPRECATION")
            packageManager.getPackageInfo(packageName, PackageManager.GET_SIGNATURES).signatures
        }?.firstOrNull()
        signature?.let { MessageDigest.getInstance("SHA-256").digest(it.toByteArray()).joinToString("") { b -> "%02x".format(b) } }.orEmpty()
    } catch (_: PackageManager.NameNotFoundException) {
        ""
    }

    // The next ones are called by C++ on the game thread.

    @Keep
    fun startDownload() = downloader.start()

    @Keep
    fun pauseDownload() = downloader.pause()

    @Keep
    fun lookForUpdate() = downloader.look()

    @Keep
    fun lookForApp() = updater.look()

    @Keep
    fun startApp() = updater.start()

    @Keep
    fun pauseApp() = updater.pause()

    @Keep
    fun installApp() = updater.install()

    @Keep
    fun sendNet(message: ByteArray) {
        online.send(message)
    }

    @Keep
    fun connectionCostsMoney(): Boolean =
        getSystemService(ConnectivityManager::class.java)?.isActiveNetworkMetered ?: false

    @Keep
    fun microphoneAllowed(): Boolean =
        ContextCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED

    @Keep
    fun askForMicrophone() = runOnUiThread { microphoneQuestion.launch(Manifest.permission.RECORD_AUDIO) }

    @Keep
    fun useFrameRate(framesPerSecond: Int) {
        runOnUiThread {
            // The slowest mode that shows every picture equally long. Otherwise the fastest one.
            val modes = screenModes().sortedBy { it.refreshRate }
            val mode = modes.firstOrNull {
                val times = it.refreshRate / framesPerSecond
                times > 0.95f && abs(times - times.roundToInt()) < 0.05f
            } ?: modes.lastOrNull() ?: return@runOnUiThread
            val attributes = window.attributes
            if (attributes.preferredDisplayModeId != mode.modeId) {
                attributes.preferredDisplayModeId = mode.modeId
                window.attributes = attributes
            }
        }
    }

    /** The modes of the screen with the resolution in use. They differ in speed only. */
    private fun screenModes(): List<Display.Mode> {
        @Suppress("DEPRECATION") // Its replacement needs Android 11.
        val display = windowManager.defaultDisplay
        val now = display.mode
        return display.supportedModes.filter {
            it.physicalWidth == now.physicalWidth && it.physicalHeight == now.physicalHeight
        }
    }

    private fun drawBehindCameraCutout() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P) return
        val attributes = window.attributes
        attributes.layoutInDisplayCutoutMode =
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
            } else {
                WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
            }
        window.attributes = attributes
    }

    private fun hideSystemBars() {
        WindowInsetsControllerCompat(window, window.decorView).apply {
            hide(WindowInsetsCompat.Type.systemBars())
            systemBarsBehavior =
                WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        }
    }

    companion object {
        init {
            System.loadLibrary("totoyo")
        }
    }
}
