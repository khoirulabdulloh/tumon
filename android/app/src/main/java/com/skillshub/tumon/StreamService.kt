package com.skillshub.tumon

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.net.wifi.WifiManager
import android.os.Build
import android.os.IBinder
import android.os.PowerManager
import android.os.VibrationEffect
import android.os.Vibrator
import android.view.Surface

/**
 * Runs while Start is on: listens for Tumon, and opens the camera only while a laptop that gave the code is
 * connected. A foreground service of type camera, so Android shows its notification and the camera keeps working
 * with the screen off.
 */
class StreamService : Service() {
    private var server: StreamServer? = null
    private var camera: CameraFeed? = null
    private var encoder: H264Encoder? = null
    private var wakeLock: PowerManager.WakeLock? = null
    private var wifiLock: WifiManager.WifiLock? = null
    private val guard = PairingGuard()
    private var announcement: NsdManager.RegistrationListener? = null

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (server != null) return START_NOT_STICKY
        val notification = notification(getString(R.string.notification_waiting))
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            startForeground(NOTIFICATION_ID, notification, ServiceInfo.FOREGROUND_SERVICE_TYPE_CAMERA)
        } else {
            startForeground(NOTIFICATION_ID, notification)
        }
        val prefs = Prefs(this)
        val code = prefs.code
        server = StreamServer(PhoneProtocol.DEFAULT_PORT, { code }, guard) { session -> onLaptop(session) }
        try {
            server?.start()
            announce()
            current = this
            StreamStatus.set(StreamStatus.State.WAITING)
        } catch (e: Exception) {
            server = null
            StreamStatus.set(StreamStatus.State.PROBLEM, getString(R.string.problem_port, PhoneProtocol.DEFAULT_PORT))
            stopSelf()
        }
        return START_NOT_STICKY  // after being killed, start again only when the user presses Start
    }

    @Synchronized
    private fun onLaptop(session: StreamServer.Session?) {
        closeCamera()
        if (session == null) {
            if (server != null) {
                StreamStatus.set(StreamStatus.State.WAITING)
                update(getString(R.string.notification_waiting))
                buzz(longArrayOf(0, 80, 80, 80))
            }
            return
        }
        try {
            val e = H264Encoder(StreamServer.WIDTH, StreamServer.HEIGHT) { f, t, d -> session.offer(f, t, d) }
            e.start()
            session.onDropped = { e.requestKeyFrame() }
            encoder = e
            camera = CameraFeed(
                this, Prefs(this).frontCamera, previewSurface,
                onProblem = { problem ->
                    StreamStatus.set(StreamStatus.State.PROBLEM, problem)
                    Thread { session.close() }.start()  // not on the camera's own thread, which closing waits for
                },
                onRestarted = { e.requestKeyFrame() },
                onControls = { list -> session.sendControls(list) },
            ).also { it.open(e.surface) }
            session.onSet = { id, value -> laptopSets(id, value) }
            holdLocks()
            StreamStatus.set(StreamStatus.State.SENDING, laptop = session.address)
            update(getString(R.string.notification_sending, session.address))
            buzz(longArrayOf(0, 150))
        } catch (e: Exception) {
            StreamStatus.set(StreamStatus.State.PROBLEM, e.message ?: e.javaClass.simpleName)
            session.close()
        }
    }

    /** A camera control changed from Tumon on the laptop (protocol version 3). */
    private fun laptopSets(id: Int, value: Int) {
        if (id == PhoneProtocol.CONTROL_CAMERA) {
            if (value != 0 && value != 1) return
            Prefs(this).frontCamera = value == 1  // the phone's screen shows the same choice
            useCamera(value == 1)
            StreamStatus.changed()
        } else {
            synchronized(this) { camera?.set(id, value) }
        }
    }

    /** Switches the camera while sending; when not sending, the choice is used at the next connection. */
    @Synchronized
    private fun useCamera(front: Boolean) {
        camera?.switchTo(front)
    }

    @Synchronized
    private fun preview(surface: Surface?) {
        camera?.setPreview(surface)
    }

    private fun closeCamera() {
        camera?.close()
        camera = null
        encoder?.stop()
        encoder = null
        releaseLocks()
    }

    /**
     * Tells laptops on the network that this phone is here (DNS-SD over mDNS), so Tumon can list it. Only while
     * Start is on; the name is the phone's model, never the owner's name.
     */
    private fun announce() {
        val info = NsdServiceInfo().apply {
            serviceName = getString(R.string.service_name, Build.MODEL)
            serviceType = SERVICE_TYPE
            port = PhoneProtocol.DEFAULT_PORT
            setAttribute("v", PhoneProtocol.VERSION.toString())
        }
        val listener = object : NsdManager.RegistrationListener {
            override fun onServiceRegistered(info: NsdServiceInfo) {}
            override fun onRegistrationFailed(info: NsdServiceInfo, error: Int) {}  // typing the address still works
            override fun onServiceUnregistered(info: NsdServiceInfo) {}
            override fun onUnregistrationFailed(info: NsdServiceInfo, error: Int) {}
        }
        try {
            getSystemService(NsdManager::class.java).registerService(info, NsdManager.PROTOCOL_DNS_SD, listener)
            announcement = listener
        } catch (_: Exception) {
        }
    }

    private fun stopAnnouncing() {
        val listener = announcement ?: return
        announcement = null
        try {
            getSystemService(NsdManager::class.java).unregisterService(listener)
        } catch (_: Exception) {
        }
    }

    override fun onDestroy() {
        if (current == this) current = null
        stopAnnouncing()
        val running = server
        server = null
        running?.stop()
        synchronized(this) { closeCamera() }
        if (StreamStatus.state != StreamStatus.State.PROBLEM) StreamStatus.set(StreamStatus.State.STOPPED)
        super.onDestroy()
    }

    // The phone must not sleep or slow its Wi-Fi while sending.
    @Suppress("DEPRECATION")
    private fun holdLocks() {
        if (wakeLock == null) {
            wakeLock = getSystemService(PowerManager::class.java)
                .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "Tumon:sending").apply { acquire(12 * 60 * 60 * 1000L) }
        }
        if (wifiLock == null) {
            val mode = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
                WifiManager.WIFI_MODE_FULL_LOW_LATENCY
            } else {
                WifiManager.WIFI_MODE_FULL_HIGH_PERF
            }
            wifiLock = applicationContext.getSystemService(WifiManager::class.java)
                .createWifiLock(mode, "Tumon:sending").apply { acquire() }
        }
    }

    private fun releaseLocks() {
        wakeLock?.takeIf { it.isHeld }?.release()
        wakeLock = null
        wifiLock?.takeIf { it.isHeld }?.release()
        wifiLock = null
    }

    // A short vibration when a laptop connects or goes: felt without looking or listening.
    private fun buzz(pattern: LongArray) {
        val vibrator = getSystemService(Vibrator::class.java) ?: return
        if (vibrator.hasVibrator()) vibrator.vibrate(VibrationEffect.createWaveform(pattern, -1))
    }

    private fun notification(text: String): Notification {
        val manager = getSystemService(NotificationManager::class.java)
        if (manager.getNotificationChannel(CHANNEL) == null) {
            manager.createNotificationChannel(
                NotificationChannel(CHANNEL, getString(R.string.notification_channel), NotificationManager.IMPORTANCE_LOW),
            )
        }
        val open = PendingIntent.getActivity(
            this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE,
        )
        return Notification.Builder(this, CHANNEL)
            .setSmallIcon(R.drawable.ic_notification)
            .setContentTitle(getString(R.string.app_name))
            .setContentText(text)
            .setContentIntent(open)
            .setOngoing(true)
            .build()
    }

    private fun update(text: String) {
        getSystemService(NotificationManager::class.java).notify(NOTIFICATION_ID, notification(text))
    }

    companion object {
        private const val CHANNEL = "sending"
        /** The same as kPhoneServiceType in cpp/src/feeder/phone_protocol.h. */
        const val SERVICE_TYPE = "_tumon-camera._tcp"
        private const val NOTIFICATION_ID = 1

        @Volatile private var current: StreamService? = null
        /** The app screen's preview Surface while it is showing; the camera draws into it while sending. */
        @Volatile private var previewSurface: Surface? = null

        /** Called by the screen when the user picks the other camera. */
        fun useCamera(front: Boolean) {
            current?.useCamera(front)
        }

        /** Called by the screen when its preview appears (a Surface) or goes away (null; waits until it is safe). */
        fun showPreview(surface: Surface?) {
            previewSurface = surface
            current?.preview(surface)
        }

        fun start(context: Context) {
            context.startForegroundService(Intent(context, StreamService::class.java))
        }

        fun stop(context: Context) {
            context.stopService(Intent(context, StreamService::class.java))
        }
    }
}
