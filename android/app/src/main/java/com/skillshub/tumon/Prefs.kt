package com.skillshub.tumon

import android.content.Context

/** The pairing code and the chosen camera, kept on the phone only. */
class Prefs(context: Context) {
    private val store = context.getSharedPreferences("tumon", Context.MODE_PRIVATE)

    /** The six digits a laptop must give. Made the first time and kept until the user asks for a new one. */
    val code: String
        get() = store.getString(KEY_CODE, null)?.takeIf { PhoneProtocol.isCode(it) } ?: newCode()

    fun newCode(): String {
        val code = PhoneProtocol.newCode()
        store.edit().putString(KEY_CODE, code).apply()
        return code
    }

    var frontCamera: Boolean
        get() = store.getBoolean(KEY_FRONT, false)
        set(value) = store.edit().putBoolean(KEY_FRONT, value).apply()

    private companion object {
        const val KEY_CODE = "code"
        const val KEY_FRONT = "front"
    }
}
