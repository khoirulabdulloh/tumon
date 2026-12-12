package com.skillshub.tumon

import android.annotation.SuppressLint
import android.content.Context
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.hardware.camera2.CaptureRequest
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
) {
    private val manager = context.getSystemService(CameraManager::class.java)
    private val thread = HandlerThread("Tumon camera").also { it.start() }
    private val handler = Handler(thread.looper)
    private var target: Surface? = null
    private var device: CameraDevice? = null
    private var session: CameraCaptureSession? = null
    private var fps: Range<Int> = Range(15, 30)
    @Volatile private var closed = false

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
            fps = manager.getCameraCharacteristics(id)
                .get(CameraCharacteristics.CONTROL_AE_AVAILABLE_TARGET_FPS_RANGES)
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
        try {
            session?.close()
            session = null
            camera.createCaptureSession(outputs, object : CameraCaptureSession.StateCallback() {
                override fun onConfigured(s: CameraCaptureSession) {
                    if (closed || camera != device) return s.close()
                    session = s
                    try {
                        val request = camera.createCaptureRequest(CameraDevice.TEMPLATE_RECORD).apply {
                            outputs.forEach { addTarget(it) }
                            set(CaptureRequest.CONTROL_AE_TARGET_FPS_RANGE, fps)
                            set(CaptureRequest.CONTROL_MODE, CaptureRequest.CONTROL_MODE_AUTO)
                        }
                        s.setRepeatingRequest(request.build(), null, handler)
                        onRestarted()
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
