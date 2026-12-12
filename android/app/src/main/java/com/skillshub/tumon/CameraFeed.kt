package com.skillshub.tumon

import android.annotation.SuppressLint
import android.content.Context
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.hardware.camera2.CaptureRequest
import android.graphics.Rect
import android.os.Handler
import android.os.HandlerThread
import android.util.Range
import android.view.Surface
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/**
 * Opens the front or back camera and draws its pictures into the encoder's Surface and, while the app's screen is
 * showing, into a preview Surface as well. The camera can be switched while sending. Everything that touches the
 * camera runs on the camera's own thread.
 */
class CameraFeed(
    private val context: Context,
    private var front: Boolean,
    private var preview: Surface?,
    private val onProblem: (String) -> Unit,
    /** Called after the pictures start again (a new camera or preview): the encoder should make a key frame. */
    private val onRestarted: () -> Unit,
    /** Called on the camera's thread with what this camera offers, after it opens and after every change. */
    private val onControls: (List<PhoneProtocol.Control>) -> Unit = {},
) {
    private val manager = context.getSystemService(CameraManager::class.java)
    private val thread = HandlerThread("Tumon camera").also { it.start() }
    private val handler = Handler(thread.looper)
    private var target: Surface? = null
    private var device: CameraDevice? = null
    private var session: CameraCaptureSession? = null
    private var fps: Range<Int> = Range(15, 30)
    private var characteristics: CameraCharacteristics? = null
    @Volatile private var closed = false

    // What the laptop chose (protocol version 3). Zoom, torch and focus start again for each camera; exposure and
    // white balance are kept.
    private var zoom = 100
    private var torch = false
    private var autofocus = true
    private var focus = 0
    private var exposure = 0
    private var whiteBalance = 0

    /** Starts sending into the encoder's Surface. The camera permission is checked before the service starts. */
    fun open(target: Surface) {
        handler.post {
            this.target = target
            openCamera()
        }
    }

    /** Changes to the front or back camera; the encoder's Surface stays the same, so the laptop sees no break. */
    fun switchTo(front: Boolean) {
        handler.post {
            if (closed || this.front == front) return@post
            this.front = front
            closeDevice()
            openCamera()
        }
    }

    /** Changes one of the camera's controls (PhoneProtocol.CONTROL_*, not the camera itself); bad values are ignored. */
    fun set(id: Int, value: Int) {
        handler.post {
            if (closed) return@post
            val offered = controls().firstOrNull { it.id == id } ?: return@post
            if (value < offered.minimum || value > offered.maximum) return@post
            when (id) {
                PhoneProtocol.CONTROL_ZOOM -> zoom = value
                PhoneProtocol.CONTROL_TORCH -> torch = value == 1
                PhoneProtocol.CONTROL_AUTOFOCUS -> autofocus = value == 1
                PhoneProtocol.CONTROL_FOCUS -> { focus = value; autofocus = false }
                PhoneProtocol.CONTROL_EXPOSURE -> exposure = value
                PhoneProtocol.CONTROL_WHITE_BALANCE -> whiteBalance = value
                else -> return@post
            }
            applyNow()
            onControls(controls())
        }
    }

    /** What the open camera offers, with the current values. Only on the camera's thread. */
    private fun controls(): List<PhoneProtocol.Control> {
        val c = characteristics ?: return emptyList()
        val list = mutableListOf<PhoneProtocol.Control>()
        val facings = try {
            manager.cameraIdList.mapNotNull { manager.getCameraCharacteristics(it).get(CameraCharacteristics.LENS_FACING) }
        } catch (_: Exception) {
            emptyList()
        }
        if (CameraCharacteristics.LENS_FACING_FRONT in facings && CameraCharacteristics.LENS_FACING_BACK in facings) {
            list += PhoneProtocol.Control(PhoneProtocol.CONTROL_CAMERA, 0, 1, if (front) 1 else 0)
        }
        val maxZoom = ((c.get(CameraCharacteristics.SCALER_AVAILABLE_MAX_DIGITAL_ZOOM) ?: 1f) * 100).toInt().coerceAtMost(1000)
        if (maxZoom > 100) list += PhoneProtocol.Control(PhoneProtocol.CONTROL_ZOOM, 100, maxZoom, zoom.coerceIn(100, maxZoom))
        if (c.get(CameraCharacteristics.FLASH_INFO_AVAILABLE) == true) {
            list += PhoneProtocol.Control(PhoneProtocol.CONTROL_TORCH, 0, 1, if (torch) 1 else 0)
        }
        if (canFocusByHand(c)) {
            list += PhoneProtocol.Control(PhoneProtocol.CONTROL_AUTOFOCUS, 0, 1, if (autofocus) 1 else 0)
            list += PhoneProtocol.Control(PhoneProtocol.CONTROL_FOCUS, 0, 100, focus)
        }
        val steps = c.get(CameraCharacteristics.CONTROL_AE_COMPENSATION_RANGE)
        if (steps != null && steps.lower < steps.upper) {
            list += PhoneProtocol.Control(PhoneProtocol.CONTROL_EXPOSURE, steps.lower, steps.upper, exposure.coerceIn(steps.lower, steps.upper))
        }
        val balances = c.get(CameraCharacteristics.CONTROL_AWB_AVAILABLE_MODES) ?: IntArray(0)
        if (WHITE_BALANCES.drop(1).any { it in balances }) {
            list += PhoneProtocol.Control(PhoneProtocol.CONTROL_WHITE_BALANCE, 0, WHITE_BALANCES.size - 1, whiteBalance)
        }
        return list
    }

    private fun canFocusByHand(c: CameraCharacteristics): Boolean {
        val modes = c.get(CameraCharacteristics.CONTROL_AF_AVAILABLE_MODES) ?: IntArray(0)
        val nearest = c.get(CameraCharacteristics.LENS_INFO_MINIMUM_FOCUS_DISTANCE) ?: 0f
        return nearest > 0f && CaptureRequest.CONTROL_AF_MODE_OFF in modes &&
            CaptureRequest.CONTROL_AF_MODE_CONTINUOUS_VIDEO in modes
    }

    /** Puts the laptop's choices into a request. */
    private fun applyChoices(request: CaptureRequest.Builder) {
        val c = characteristics ?: return
        val area = c.get(CameraCharacteristics.SENSOR_INFO_ACTIVE_ARRAY_SIZE)
        if (area != null && zoom > 100) {
            val w = area.width() * 100 / zoom
            val h = area.height() * 100 / zoom
            val left = (area.width() - w) / 2
            val top = (area.height() - h) / 2
            request.set(CaptureRequest.SCALER_CROP_REGION, Rect(left, top, left + w, top + h))
        }
        if (c.get(CameraCharacteristics.FLASH_INFO_AVAILABLE) == true) {
            request.set(CaptureRequest.FLASH_MODE, if (torch) CaptureRequest.FLASH_MODE_TORCH else CaptureRequest.FLASH_MODE_OFF)
        }
        val afModes = c.get(CameraCharacteristics.CONTROL_AF_AVAILABLE_MODES) ?: IntArray(0)
        if (canFocusByHand(c) && !autofocus) {
            val nearest = c.get(CameraCharacteristics.LENS_INFO_MINIMUM_FOCUS_DISTANCE) ?: 0f
            request.set(CaptureRequest.CONTROL_AF_MODE, CaptureRequest.CONTROL_AF_MODE_OFF)
            request.set(CaptureRequest.LENS_FOCUS_DISTANCE, nearest * focus / 100f)
        } else if (CaptureRequest.CONTROL_AF_MODE_CONTINUOUS_VIDEO in afModes) {
            request.set(CaptureRequest.CONTROL_AF_MODE, CaptureRequest.CONTROL_AF_MODE_CONTINUOUS_VIDEO)
        }
        val steps = c.get(CameraCharacteristics.CONTROL_AE_COMPENSATION_RANGE)
        if (steps != null && steps.lower < steps.upper) {
            request.set(CaptureRequest.CONTROL_AE_EXPOSURE_COMPENSATION, exposure.coerceIn(steps.lower, steps.upper))
        }
        val balances = c.get(CameraCharacteristics.CONTROL_AWB_AVAILABLE_MODES) ?: IntArray(0)
        val balance = WHITE_BALANCES.getOrElse(whiteBalance) { WHITE_BALANCES[0] }
        request.set(CaptureRequest.CONTROL_AWB_MODE, if (balance in balances) balance else CaptureRequest.CONTROL_AWB_MODE_AUTO)
    }

    /** Sends the repeating request again with the current choices, on the session that is open. */
    private fun applyNow() {
        val s = session ?: return
        val camera = device ?: return
        try {
            s.setRepeatingRequest(request(camera, outputs).build(), null, handler)
        } catch (e: Exception) {
            onProblem(e.message ?: e.javaClass.simpleName)
        }
    }

    private var outputs: List<Surface> = emptyList()

    private fun request(camera: CameraDevice, targets: List<Surface>): CaptureRequest.Builder =
        camera.createCaptureRequest(CameraDevice.TEMPLATE_RECORD).apply {
            targets.forEach { addTarget(it) }
            set(CaptureRequest.CONTROL_AE_TARGET_FPS_RANGE, fps)
            set(CaptureRequest.CONTROL_MODE, CaptureRequest.CONTROL_MODE_AUTO)
            applyChoices(this)
        }

    /**
     * Adds or removes the preview Surface. When it is removed (the screen is going away) this waits until the
     * camera no longer draws into it, so the screen can release it safely.
     */
    fun setPreview(surface: Surface?) {
        val done = CountDownLatch(1)
        val posted = handler.post {
            if (surface == null) {
                try {
                    session?.stopRepeating()
                    session?.abortCaptures()
                } catch (_: Exception) {
                }
            }
            preview = surface
            done.countDown()
            device?.let { if (!closed) startSession(it) }
        }
        if (posted && surface == null) done.await(1, TimeUnit.SECONDS)
    }

    @SuppressLint("MissingPermission")
    private fun openCamera() {
        if (closed) return
        try {
            val id = find(manager, front) ?: return onProblem("no camera")
            val chars = manager.getCameraCharacteristics(id)
            characteristics = chars
            zoom = 100
            torch = false
            autofocus = true
            focus = 0
            fps = chars.get(CameraCharacteristics.CONTROL_AE_AVAILABLE_TARGET_FPS_RANGES)
                ?.filter { it.upper == 30 }?.maxByOrNull { it.lower } ?: Range(15, 30)
            manager.openCamera(id, object : CameraDevice.StateCallback() {
                override fun onOpened(camera: CameraDevice) {
                    if (closed) return camera.close()
                    device = camera
                    startSession(camera)
                }

                override fun onDisconnected(camera: CameraDevice) {
                    camera.close()
                    if (!closed && camera == device) onProblem("camera disconnected")
                }

                override fun onError(camera: CameraDevice, error: Int) {
                    camera.close()
                    if (!closed && camera == device) onProblem("camera error $error")
                }
            }, handler)
        } catch (e: Exception) {
            onProblem(e.message ?: e.javaClass.simpleName)
        }
    }

    @Suppress("DEPRECATION")  // the list form works on every supported Android version
    private fun startSession(camera: CameraDevice) {
        val encoderSurface = target ?: return
        val outputs = listOfNotNull(encoderSurface, preview)
        this.outputs = outputs
        try {
            session?.close()
            session = null
            camera.createCaptureSession(outputs, object : CameraCaptureSession.StateCallback() {
                override fun onConfigured(s: CameraCaptureSession) {
                    if (closed || camera != device) return s.close()
                    session = s
                    try {
                        s.setRepeatingRequest(request(camera, outputs).build(), null, handler)
                        onRestarted()
                        onControls(controls())
                    } catch (e: Exception) {
                        onProblem(e.message ?: e.javaClass.simpleName)
                    }
                }

                override fun onConfigureFailed(s: CameraCaptureSession) {
                    if (closed || camera != device) return
                    if (outputs.size > 1) {
                        // Some phones cannot draw into two Surfaces at this size: keep sending, without a preview.
                        preview = null
                        startSession(camera)
                    } else {
                        onProblem("camera session failed")
                    }
                }
            }, handler)
        } catch (e: Exception) {
            onProblem(e.message ?: e.javaClass.simpleName)
        }
    }

    private fun closeDevice() {
        try {
            session?.close()
            device?.close()
        } catch (_: Exception) {
        }
        session = null
        device = null
    }

    fun close() {
        closed = true
        val done = CountDownLatch(1)
        handler.post {
            closeDevice()
            done.countDown()
        }
        done.await(1, TimeUnit.SECONDS)
        thread.quitSafely()
    }

    companion object {
        /** White balance choices in the order of PhoneProtocol.CONTROL_WHITE_BALANCE values. */
        private val WHITE_BALANCES = intArrayOf(
            CaptureRequest.CONTROL_AWB_MODE_AUTO,
            CaptureRequest.CONTROL_AWB_MODE_INCANDESCENT,
            CaptureRequest.CONTROL_AWB_MODE_FLUORESCENT,
            CaptureRequest.CONTROL_AWB_MODE_DAYLIGHT,
            CaptureRequest.CONTROL_AWB_MODE_CLOUDY_DAYLIGHT,
        )

        /** The id of the wanted camera, or the first one if the phone has none facing that way. */
        fun find(manager: CameraManager, front: Boolean): String? {
            val facing = if (front) CameraCharacteristics.LENS_FACING_FRONT else CameraCharacteristics.LENS_FACING_BACK
            val ids = manager.cameraIdList
            return ids.firstOrNull { manager.getCameraCharacteristics(it).get(CameraCharacteristics.LENS_FACING) == facing }
                ?: ids.firstOrNull()
        }

        /** How far the camera's pictures are turned from the phone's natural way up, in degrees (usually 90 or 270). */
        fun sensorOrientation(context: Context, front: Boolean): Int = try {
            val manager = context.getSystemService(CameraManager::class.java)
            find(manager, front)?.let { manager.getCameraCharacteristics(it).get(CameraCharacteristics.SENSOR_ORIENTATION) } ?: 90
        } catch (_: Exception) {
            90
        }
    }
}
