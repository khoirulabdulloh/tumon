package com.skillshub.tumon

import android.Manifest
import android.app.Activity
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.widget.Button
import android.widget.RadioButton
import android.widget.TextView
import java.net.Inet4Address
import java.net.NetworkInterface

/**
 * One screen: Start or Stop, what the app is doing, the address and code to type into Tumon, and which camera.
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
        // The camera is opened when a laptop connects, so the choice counts from the next connection.
        if (StreamStatus.state == StreamStatus.State.SENDING) {
            notice.text = getString(R.string.camera_next_time)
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
    }
}
