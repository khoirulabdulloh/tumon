package com.skillshub.tumon

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class PhoneProtocolTest {
    private fun hello(code: String, version: Int = 1): ByteArray =
        "TUMONPH1".toByteArray() + byteArrayOf(version.toByte(), 6) + code.toByteArray()

    @Test
    fun codes() {
        repeat(100) { assertTrue(PhoneProtocol.isCode(PhoneProtocol.newCode())) }
        assertFalse(PhoneProtocol.isCode("12345"))
        assertFalse(PhoneProtocol.isCode("12a456"))
        assertTrue(PhoneProtocol.sameCode("123456", "123456"))
        assertFalse(PhoneProtocol.sameCode("123456", "123457"))
    }

    @Test
    fun helloFromTumon() {
        assertEquals("482913", PhoneProtocol.codeFromHello(hello("482913")))
        assertNull(PhoneProtocol.codeFromHello(hello("482913", version = 2)))
        assertNull(PhoneProtocol.codeFromHello(hello("48291x")))
        assertNull(PhoneProtocol.codeFromHello("GET / HTTP/1.1\r\n\r\n".toByteArray()))
        assertNull(PhoneProtocol.codeFromHello(ByteArray(3)))
    }

    @Test
    fun replyLayoutMatchesTheLaptop() {
        // The same bytes as okReply in cpp/tests/test_phone_protocol.cpp.
        val expected = byteArrayOf(
            'T'.code.toByte(), 'U'.code.toByte(), 'M'.code.toByte(), 'O'.code.toByte(), 'N'.code.toByte(),
            'P'.code.toByte(), 'H'.code.toByte(), '1'.code.toByte(), 0, 0, 0x05, 0x00, 0x02, 0xD0.toByte(),
        )
        assertArrayEquals(expected, PhoneProtocol.reply(PhoneProtocol.STATUS_OK, 1280, 720))
    }

    @Test
    fun header() {
        val h = PhoneProtocol.header(0x00010203, PhoneProtocol.FLAG_KEY_FRAME, 33333)
        assertArrayEquals(byteArrayOf(0, 1, 2, 3, 2, 0, 0, 0, 0, 0, 0, 0x82.toByte(), 0x35), h)
        // Larger than one coded picture may be: refused.
        assertTrue(runCatching { PhoneProtocol.header(PhoneProtocol.MAX_PACKET + 1, 0, 0) }.isFailure)
    }

    @Test
    fun wrongCodesLock() {
        var now = 0L
        val guard = PairingGuard(limit = 3, lockMs = 30_000, clock = { now })
        assertEquals(PhoneProtocol.STATUS_WRONG_CODE, guard.check("000000", "123456"))
        assertEquals(PhoneProtocol.STATUS_WRONG_CODE, guard.check("000001", "123456"))
        assertEquals(PhoneProtocol.STATUS_WRONG_CODE, guard.check(null, "123456"))
        // Locked: even the right code is refused.
        assertEquals(PhoneProtocol.STATUS_LOCKED, guard.check("123456", "123456"))
        now = 29_999
        assertEquals(PhoneProtocol.STATUS_LOCKED, guard.check("123456", "123456"))
        now = 30_000
        assertEquals(PhoneProtocol.STATUS_OK, guard.check("123456", "123456"))
        // The right code clears the count.
        guard.check("000000", "123456")
        guard.check("000000", "123456")
        assertEquals(PhoneProtocol.STATUS_OK, guard.check("123456", "123456"))
        assertEquals(PhoneProtocol.STATUS_WRONG_CODE, guard.check("000000", "123456"))
    }
}
