package com.skillshub.tumon

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.util.AttributeSet
import android.view.View

/**
 * A rule-of-thirds grid drawn over the preview, to help place a face or an object. Each line is light with a dark
 * edge, so it shows on bright and dark pictures. Only drawn on the phone; never sent to the laptop.
 */
class GridOverlay(context: Context, attrs: AttributeSet? = null) : View(context, attrs) {
    private val area = RectF()
    private val density = resources.displayMetrics.density
    private val light = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(200, 255, 255, 255)
        strokeWidth = 1.5f * density
    }
    private val dark = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.argb(140, 0, 0, 0)
        strokeWidth = 3.5f * density
    }

    /** The part of the view where the picture is (the preview may have bars beside it). */
    fun setArea(rect: RectF) {
        if (area == rect) return
        area.set(rect)
        invalidate()
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        if (area.isEmpty) return
        for (paint in listOf(dark, light)) {
            for (i in 1..2) {
                val x = area.left + area.width() * i / 3
                val y = area.top + area.height() * i / 3
                canvas.drawLine(x, area.top, x, area.bottom, paint)
                canvas.drawLine(area.left, y, area.right, y, paint)
            }
        }
    }
}
