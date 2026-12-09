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

/** Opens the front or back camera and draws its pictures into one Surface (the encoder's). */
class CameraFeed(
    private val context: Context,
    private val front: Boolean,
    private val onProblem: (String) -> Unit,
) {
    private val manager = context.getSystemService(CameraManager::class.java)
    private val thread = HandlerThread("Tumon camera").also { it.start() }
    private val handler = Handler(thread.looper)
    private var device: CameraDevice? = null
    private var session: CameraCaptureSession? = null
    @Volatile private var closed = false

    /** The id of the wanted camera, or the first one if the phone has none facing that way. */
    private fun chooseCamera(): String? {
        val facing = if (front) CameraCharacteristics.LENS_FACING_FRONT else CameraCharacteristics.LENS_FACING_BACK
        val ids = manager.cameraIdList
        return ids.firstOrNull { manager.getCameraCharacteristics(it).get(CameraCharacteristics.LENS_FACING) == facing }
            ?: ids.firstOrNull()
    }

    /** The camera permission is checked by the caller before the service starts. */
    @SuppressLint("MissingPermission")
    fun open(target: Surface) {
        val id = chooseCamera() ?: return onProblem("no camera")
        val fps = manager.getCameraCharacteristics(id)
            .get(CameraCharacteristics.CONTROL_AE_AVAILABLE_TARGET_FPS_RANGES)
            ?.filter { it.upper == 30 }?.maxByOrNull { it.lower } ?: Range(15, 30)
        try {
            manager.openCamera(id, object : CameraDevice.StateCallback() {
                override fun onOpened(camera: CameraDevice) {
                    if (closed) return camera.close()
                    device = camera
                    start(camera, target, fps)
                }

                override fun onDisconnected(camera: CameraDevice) {
                    camera.close()
                    if (!closed) onProblem("camera disconnected")
                }

                override fun onError(camera: CameraDevice, error: Int) {
                    camera.close()
                    if (!closed) onProblem("camera error $error")
                }
            }, handler)
        } catch (e: Exception) {
            onProblem(e.message ?: e.javaClass.simpleName)
        }
    }

    @Suppress("DEPRECATION")  // the list form works on every supported Android version
    private fun start(camera: CameraDevice, target: Surface, fps: Range<Int>) {
        try {
            camera.createCaptureSession(listOf(target), object : CameraCaptureSession.StateCallback() {
                override fun onConfigured(s: CameraCaptureSession) {
                    if (closed) return s.close()
                    session = s
                    val request = camera.createCaptureRequest(CameraDevice.TEMPLATE_RECORD).apply {
                        addTarget(target)
                        set(CaptureRequest.CONTROL_AE_TARGET_FPS_RANGE, fps)
                        set(CaptureRequest.CONTROL_MODE, CaptureRequest.CONTROL_MODE_AUTO)
                    }
                    s.setRepeatingRequest(request.build(), null, handler)
                }

                override fun onConfigureFailed(s: CameraCaptureSession) {
                    onProblem("camera session failed")
                }
            }, handler)
        } catch (e: Exception) {
            onProblem(e.message ?: e.javaClass.simpleName)
        }
    }

    fun close() {
        closed = true
        val done = CountDownLatch(1)
        handler.post {
            try {
                session?.close()
                device?.close()
            } catch (_: Exception) {
            }
            done.countDown()
        }
        done.await(1, TimeUnit.SECONDS)
        thread.quitSafely()
    }
}
