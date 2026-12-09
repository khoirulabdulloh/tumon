package com.skillshub.tumon

import java.nio.ByteBuffer
import java.security.SecureRandom

/**
 * The wire format between this app and Tumon on the laptop, version 1 (docs/phone-protocol.md).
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

    private val MAGIC = "TUMONPH1".toByteArray(Charsets.US_ASCII)
    const val VERSION = 2

    /** A new six-digit code, from a secure random source. */
    fun newCode(random: SecureRandom = SecureRandom()): String =
        (0 until CODE_LENGTH).joinToString("") { random.nextInt(10).toString() }

    fun isCode(code: String): Boolean = code.length == CODE_LENGTH && code.all { it in '0'..'9' }

    /** The code the laptop gave in its hello, or null if the hello is not from Tumon protocol version 2 (inside TLS). */
    fun codeFromHello(hello: ByteArray): String? {
        if (hello.size < HELLO_SIZE) return null
        if (!hello.copyOfRange(0, 8).contentEquals(MAGIC)) return null
        if (hello[8].toInt() != VERSION || hello[9].toInt() != CODE_LENGTH) return null
        val code = String(hello, 10, CODE_LENGTH, Charsets.US_ASCII)
        return if (isCode(code)) code else null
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
