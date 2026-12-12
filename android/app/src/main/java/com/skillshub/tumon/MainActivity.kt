package com.skillshub.tumon

import android.Manifest
import android.app.Activity
import android.content.pm.PackageManager
import android.graphics.Matrix
import android.graphics.RectF
import android.graphics.SurfaceTexture
import android.os.Build
import android.os.Bundle
import android.view.Surface
import android.view.TextureView
import android.view.View
import android.view.WindowManager
import android.widget.Button
import android.widget.CheckBox
import android.widget.FrameLayout
import android.widget.RadioButton
import android.widget.TextView
import java.net.Inet4Address
import java.net.NetworkInterface

/**
 * One screen: Start or Stop, what the app is doing, a preview while sending, the address and code to type into
 * Tumon, which camera, and screen choices (mirror the preview, grid, dim).
 * Built for TalkBack and Switch Access: every control has a spoken name, the status is a live region, text follows
 * the system size, and colours come from the system theme (also high-contrast text).
 */
class MainActivity : Activity() {
    private lateinit var prefs: Prefs
    private lateinit var startStop: Button
    private lateinit var status: TextView
    private lateinit var address: TextView
    private lateinit var code: TextView
    private lateinit var notice: TextView  // a live region for short messages that TalkBack should say
    private lateinit var previewBox: FrameLayout
    private lateinit var preview: TextureView
    private lateinit var grid: GridOverlay
    private var previewSurface: Surface? = null
    private var shownFront: Boolean? = null  // the camera the preview was last fitted for
    private val listener = { show() }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)
        prefs = Prefs(this)
        startStop = findViewById(R.id.start_stop)
        status = findViewById(R.id.status)
        address = findViewById(R.id.address)
        code = findViewById(R.id.code)
        notice = findViewById(R.id.notice)
        val back = findViewById<RadioButton>(R.id.camera_back)
        val front = findViewById<RadioButton>(R.id.camera_front)
        (if (prefs.frontCamera) front else back).isChecked = true
        back.setOnClickListener { chooseCamera(false) }
        front.setOnClickListener { chooseCamera(true) }
        previewBox = findViewById(R.id.preview_box)
        preview = findViewById(R.id.preview)
        grid = findViewById(R.id.grid)
        preview.surfaceTextureListener = previewListener
        preview.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> fitPreview() }
        previewBox.addOnLayoutChangeListener { _, left, _, right, _, oldLeft, _, oldRight, _ ->
            if (right - left != oldRight - oldLeft) previewBox.post { sizePreviewBox() }
        }
        findViewById<CheckBox>(R.id.mirror_preview).apply {
            isChecked = prefs.mirrorPreview
            setOnCheckedChangeListener { _, on -> prefs.mirrorPreview = on; fitPreview() }
        }
        findViewById<CheckBox>(R.id.show_grid).apply {
            isChecked = prefs.showGrid
            setOnCheckedChangeListener { _, on -> prefs.showGrid = on; show() }
        }
        findViewById<CheckBox>(R.id.dim_screen).apply {
            isChecked = prefs.dimScreen
            setOnCheckedChangeListener { _, on -> prefs.dimScreen = on; show() }
        }
        startStop.setOnClickListener { if (running()) StreamService.stop(this) else start() }
        findViewById<Button>(R.id.new_code).setOnClickListener {
            prefs.newCode()
            if (running()) {  // the running server keeps the old code: start again with the new one
                StreamService.stop(this)
                StreamService.start(this)
            }
            show()
            notice.text = getString(R.string.code_changed, spoken(prefs.code))
        }
    }

    override fun onStart() {
        super.onStart()
        StreamStatus.listen(listener)
        show()
    }

    override fun onStop() {
        StreamStatus.forget(listener)
        super.onStop()
    }

    private fun running() = StreamStatus.state == StreamStatus.State.WAITING || StreamStatus.state == StreamStatus.State.SENDING

    private fun chooseCamera(front: Boolean) {
        if (prefs.frontCamera == front) return
        prefs.frontCamera = front
        StreamService.useCamera(front)  // while sending, switches now; otherwise used when a laptop connects
        sizePreviewBox()
        if (StreamStatus.state == StreamStatus.State.SENDING) {
            notice.text = getString(if (front) R.string.camera_now_front else R.string.camera_now_back)
        }
    }

    private val previewListener = object : TextureView.SurfaceTextureListener {
        override fun onSurfaceTextureAvailable(texture: SurfaceTexture, width: Int, height: Int) {
            // The camera draws the same size as it sends; the view scales it to fit.
            texture.setDefaultBufferSize(StreamServer.WIDTH, StreamServer.HEIGHT)
            val surface = Surface(texture)
            previewSurface = surface
            StreamService.showPreview(surface)
            fitPreview()
        }

        override fun onSurfaceTextureSizeChanged(texture: SurfaceTexture, width: Int, height: Int) = fitPreview()

        override fun onSurfaceTextureDestroyed(texture: SurfaceTexture): Boolean {
            StreamService.showPreview(null)  // waits until the camera no longer draws into it
            previewSurface?.release()
            previewSurface = null
            return true
        }

        override fun onSurfaceTextureUpdated(texture: SurfaceTexture) {}
    }

    /** The screen's turn from the phone's natural way up, in degrees. */
    @Suppress("DEPRECATION")  // the form that works on every supported Android version
    private fun displayDegrees() = when (windowManager.defaultDisplay.rotation) {
        Surface.ROTATION_90 -> 90
        Surface.ROTATION_180 -> 180
        Surface.ROTATION_270 -> 270
        else -> 0
    }

    /**
     * The picture's width and height as it appears on the screen. Android turns the camera's pictures to the
     * phone's natural way up before the preview gets them; the screen itself may be turned from that.
     */
    private fun shownSize(): Pair<Float, Float> {
        val sensor = CameraFeed.sensorOrientation(this, prefs.frontCamera)
        val naturalTall = sensor % 180 == 90
        val w = StreamServer.WIDTH.toFloat()
        val h = StreamServer.HEIGHT.toFloat()
        val tall = naturalTall != (displayDegrees() % 180 == 90)
        return if (tall) Pair(h, w) else Pair(w, h)
    }

    /** Gives the preview the picture's shape: full width, at most half the screen high. */
    private fun sizePreviewBox() {
        val width = previewBox.width
        if (width == 0) return
        val (w, h) = shownSize()
        val wanted = (width * h / w).toInt().coerceAtMost(resources.displayMetrics.heightPixels / 2)
        if (previewBox.layoutParams.height != wanted) {
            previewBox.layoutParams = previewBox.layoutParams.apply { height = wanted }
        }
        fitPreview()
    }

    /**
     * Turns, scales and (if chosen) mirrors the preview so the picture keeps its shape and is upright, and puts the
     * grid over the picture. Only this screen changes; the picture sent to the laptop does not.
     */
    private fun fitPreview() {
        val vw = preview.width.toFloat()
        val vh = preview.height.toFloat()
        if (vw == 0f || vh == 0f) return
        val sensor = CameraFeed.sensorOrientation(this, prefs.frontCamera)
        val naturalTall = sensor % 180 == 90
        val cw = if (naturalTall) StreamServer.HEIGHT.toFloat() else StreamServer.WIDTH.toFloat()
        val ch = if (naturalTall) StreamServer.WIDTH.toFloat() else StreamServer.HEIGHT.toFloat()
        val degrees = displayDegrees()
        val cx = vw / 2
        val cy = vh / 2
        val matrix = Matrix()
        // The view first stretches the picture (upright for the natural way up) over itself: undo the stretch,
        matrix.setRectToRect(RectF(0f, 0f, vw, vh), RectF(cx - cw / 2, cy - ch / 2, cx + cw / 2, cy + ch / 2), Matrix.ScaleToFit.FILL)
        // turn it against the screen's turn,
        matrix.postRotate(-degrees.toFloat(), cx, cy)
        // and fit it whole inside the view.
        val turned = degrees % 180 == 90
        val rw = if (turned) ch else cw
        val rh = if (turned) cw else ch
        val scale = minOf(vw / rw, vh / rh)
        matrix.postScale(scale, scale, cx, cy)
        if (prefs.mirrorPreview) matrix.postScale(-1f, 1f, cx, cy)
        preview.setTransform(matrix)
        grid.setArea(RectF(cx - rw * scale / 2, cy - rh * scale / 2, cx + rw * scale / 2, cy + rh * scale / 2))
    }

    /** While sending: keep the screen on (and dim it if chosen) so the preview can be watched. */
    private fun keepScreen(sending: Boolean) {
        if (sending) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        val brightness = if (sending && prefs.dimScreen) DIM_BRIGHTNESS else WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_NONE
        if (window.attributes.screenBrightness != brightness) {
            window.attributes = window.attributes.apply { screenBrightness = brightness }
        }
    }

    private fun start() {
        val wanted = mutableListOf<String>()
        if (checkSelfPermission(Manifest.permission.CAMERA) != PackageManager.PERMISSION_GRANTED) {
            wanted += Manifest.permission.CAMERA
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
        ) {
            wanted += Manifest.permission.POST_NOTIFICATIONS
        }
        if (wanted.isEmpty()) StreamService.start(this) else requestPermissions(wanted.toTypedArray(), REQUEST_PERMISSIONS)
    }

    override fun onRequestPermissionsResult(requestCode: Int, permissions: Array<out String>, grantResults: IntArray) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (requestCode != REQUEST_PERMISSIONS) return
        if (checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) {
            StreamService.start(this)  // without the notification permission it still works; Android hides the notice
        } else {
            status.text = getString(R.string.status_no_permission)
        }
    }

    private fun show() {
        val state = StreamStatus.state
        val sending = state == StreamStatus.State.SENDING
        // The camera may also be chosen from the laptop.
        val front = prefs.frontCamera
        findViewById<RadioButton>(if (front) R.id.camera_front else R.id.camera_back).let { if (!it.isChecked) it.isChecked = true }
        if (front != shownFront) {
            shownFront = front
            sizePreviewBox()
        }
        previewBox.visibility = if (sending) View.VISIBLE else View.GONE
        grid.visibility = if (prefs.showGrid) View.VISIBLE else View.GONE
        keepScreen(sending)
        startStop.text = getString(if (running()) R.string.stop else R.string.start)
        status.text = when (state) {
            StreamStatus.State.STOPPED -> getString(R.string.status_stopped)
            StreamStatus.State.WAITING -> getString(R.string.status_waiting)
            StreamStatus.State.SENDING -> getString(R.string.status_sending, StreamStatus.laptop)
            StreamStatus.State.PROBLEM -> getString(R.string.status_problem, StreamStatus.detail)
        }
        val addresses = localAddresses()
        address.text = if (addresses.isEmpty()) {
            getString(R.string.address_none)
        } else {
            addresses.joinToString("\n") { getString(R.string.address_line, it, PhoneProtocol.DEFAULT_PORT) }
        }
        val digits = prefs.code
        code.text = digits
        // Read digit by digit, not as a large number.
        code.contentDescription = getString(R.string.code_spoken, spoken(digits))
    }

    private fun spoken(digits: String) = digits.toCharArray().joinToString(" ")

    /** The phone's IPv4 addresses on Wi-Fi, USB tethering and other local networks. */
    private fun localAddresses(): List<String> = try {
        NetworkInterface.getNetworkInterfaces().toList()
            .filter { it.isUp && !it.isLoopback }
            .flatMap { it.inetAddresses.toList() }
            .filterIsInstance<Inet4Address>()
            .filter { it.isSiteLocalAddress || it.isLinkLocalAddress }
            .mapNotNull { it.hostAddress }
            .distinct()
    } catch (_: Exception) {
        emptyList()
    }

    private companion object {
        const val REQUEST_PERMISSIONS = 1
        /** Low but not off: the preview can still be seen in a dark room. */
        const val DIM_BRIGHTNESS = 0.05f
    }
}
