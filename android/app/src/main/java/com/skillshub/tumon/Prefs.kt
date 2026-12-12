package com.skillshub.tumon

import android.content.Context

/** The pairing code, the chosen camera and the screen choices, kept on the phone only. */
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

    /** Shows the preview as in a mirror. Only this screen: the picture sent to the laptop is not changed. */
    var mirrorPreview: Boolean
        get() = store.getBoolean(KEY_MIRROR, false)
        set(value) = store.edit().putBoolean(KEY_MIRROR, value).apply()

    /** Draws a rule-of-thirds grid over the preview. */
    var showGrid: Boolean
        get() = store.getBoolean(KEY_GRID, false)
        set(value) = store.edit().putBoolean(KEY_GRID, value).apply()

    /** Dims the screen while sending, to save power. */
    var dimScreen: Boolean
        get() = store.getBoolean(KEY_DIM, false)
        set(value) = store.edit().putBoolean(KEY_DIM, value).apply()

    private companion object {
        const val KEY_CODE = "code"
        const val KEY_FRONT = "front"
        const val KEY_MIRROR = "mirror_preview"
        const val KEY_GRID = "grid"
        const val KEY_DIM = "dim"
    }
}
