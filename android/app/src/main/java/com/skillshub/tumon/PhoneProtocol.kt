package com.skillshub.tumon

import java.nio.ByteBuffer
import java.security.SecureRandom

/**
 * The wire format between this app and Tumon on the laptop, version 3 (docs/phone-protocol.md); version 2, the same
 * without camera controls, is still answered for Tumon 0.9.x.
 * No Android classes, so it is unit-tested on the JVM. The laptop side is cpp/src/feeder/phone_protocol.cpp.
 */
object PhoneProtocol {
    const val DEFAULT_PORT = 47810
    const val CODE_LENGTH = 6
    const val HELLO_SIZE = 16
    const val REPLY_SIZE = 14
    const val HEADER_SIZE = 13
    const val MAX_PACKET = 4 shl 20

    const val STATUS_OK = 0
    const val STATUS_WRONG_CODE = 1
    const val STATUS_BUSY = 2
    const val STATUS_LOCKED = 3

    const val FLAG_CONFIG = 1
    const val FLAG_KEY_FRAME = 2
    const val FLAG_CONTROLS = 4  // not a picture: the camera's controls (version 3)

    const val SET_SIZE = 6
    const val CONTROL_ENTRY_SIZE = 13

    // Camera controls (version 3); the same as PhoneControlId in cpp/src/feeder/phone_protocol.h.
    const val CONTROL_CAMERA = 1         // 0 back, 1 front
    const val CONTROL_ZOOM = 2           // percent, 100 = no zoom
    const val CONTROL_TORCH = 3          // 0 off, 1 on
    const val CONTROL_AUTOFOCUS = 4      // 0 off (CONTROL_FOCUS applies), 1 on
    const val CONTROL_FOCUS = 5          // 0 far (infinity) to 100 the nearest the lens can focus
    const val CONTROL_EXPOSURE = 6       // exposure compensation steps, 0 normal
    const val CONTROL_WHITE_BALANCE = 7  // 0 automatic, 1 incandescent, 2 fluorescent, 3 daylight, 4 cloudy

    private val MAGIC = "TUMONPH1".toByteArray(Charsets.US_ASCII)
    const val VERSION = 3
    const val OLD_VERSION = 2

    /** One camera control as sent to the laptop. */
    data class Control(val id: Int, val minimum: Int, val maximum: Int, val value: Int)

    /** A new six-digit code, from a secure random source. */
    fun newCode(random: SecureRandom = SecureRandom()): String =
        (0 until CODE_LENGTH).joinToString("") { random.nextInt(10).toString() }

    fun isCode(code: String): Boolean = code.length == CODE_LENGTH && code.all { it in '0'..'9' }

    /** The code the laptop gave in its hello, or null if the hello is not from Tumon protocol version 2 or 3 (inside TLS). */
    fun codeFromHello(hello: ByteArray): String? {
        if (versionOfHello(hello) == null || hello[9].toInt() != CODE_LENGTH) return null
        val code = String(hello, 10, CODE_LENGTH, Charsets.US_ASCII)
        return if (isCode(code)) code else null
    }

    /** The protocol version the laptop asked for (2 or 3), or null if it is not a Tumon hello. */
    fun versionOfHello(hello: ByteArray): Int? {
        if (hello.size < HELLO_SIZE) return null
        if (!hello.copyOfRange(0, 8).contentEquals(MAGIC)) return null
        val version = hello[8].toInt()
        return if (version == VERSION || version == OLD_VERSION) version else null
    }

    /** The payload of a FLAG_CONTROLS packet: a count, then per control its id, minimum, maximum and value. */
    fun controls(list: List<Control>): ByteArray {
        require(list.size <= 32)
        val buffer = ByteBuffer.allocate(1 + list.size * CONTROL_ENTRY_SIZE).put(list.size.toByte())
        for (c in list) buffer.put(c.id.toByte()).putInt(c.minimum).putInt(c.maximum).putInt(c.value)
        return buffer.array()
    }

    /** A control change from the laptop (kind 1 = set): the id and the value, or null if it is not one. */
    fun parseSet(message: ByteArray): Pair<Int, Int>? {
        if (message.size != SET_SIZE || message[0].toInt() != 1) return null
        return Pair(message[1].toInt() and 0xFF, ByteBuffer.wrap(message, 2, 4).int)
    }

    fun reply(status: Int, width: Int, height: Int): ByteArray =
        ByteBuffer.allocate(REPLY_SIZE).put(MAGIC).put(status.toByte()).put(0)
            .putShort(width.toShort()).putShort(height.toShort()).array()

    /** The 13-byte header in front of a payload of `length` bytes. */
    fun header(length: Int, flags: Int, timestampUs: Long): ByteArray {
        require(length in 0..MAX_PACKET)
        return ByteBuffer.allocate(HEADER_SIZE).putInt(length).put(flags.toByte()).putLong(timestampUs).array()
    }

    /** Compares codes in a time that does not depend on where they differ. */
    fun sameCode(a: String, b: String): Boolean {
        if (a.length != b.length) return false
        var difference = 0
        for (i in a.indices) difference = difference or (a[i].code xor b[i].code)
        return difference == 0
    }
}

/**
 * Wrong codes: after [limit] in a row everyone is refused for [lockMs] without looking at the code, so the code
 * cannot be guessed by trying (a million codes at three tries per 30 seconds takes years).
 */
class PairingGuard(
    private val limit: Int = 3,
    private val lockMs: Long = 30_000,
    private val clock: () -> Long = { System.nanoTime() / 1_000_000 },
) {
    private var wrong = 0
    private var lockedUntil = 0L

    /** The status to answer for a laptop that gave `given` while the right code is `code`. */
    @Synchronized
    fun check(given: String?, code: String): Int {
        val now = clock()
        if (now < lockedUntil) return PhoneProtocol.STATUS_LOCKED
        if (given != null && PhoneProtocol.sameCode(given, code)) {
            wrong = 0
            return PhoneProtocol.STATUS_OK
        }
        if (++wrong >= limit) {
            wrong = 0
            lockedUntil = now + lockMs
        }
        return PhoneProtocol.STATUS_WRONG_CODE
    }

    @Synchronized
    fun reset() {
        wrong = 0
        lockedUntil = 0
    }
}
