package com.blockyard.android

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.view.MotionEvent
import android.view.View
import kotlin.math.hypot
import kotlin.math.min

data class TouchVector(val directionX: Double, val directionZ: Double)

object TouchInputMath {
    fun fromOffset(offsetX: Float, offsetY: Float, radius: Float): TouchVector {
        if (!radius.isFinite() || radius <= 0f ||
            !offsetX.isFinite() || !offsetY.isFinite()) {
            return TouchVector(0.0, 0.0)
        }
        var x = (offsetX / radius).toDouble()
        var z = (-offsetY / radius).toDouble()
        val magnitude = hypot(x, z)
        if (magnitude > 1.0) {
            x /= magnitude
            z /= magnitude
        }
        return TouchVector(x, z)
    }
}

class JoystickView(context: Context) : View(context) {
    private val basePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = 0x55333333
        style = Paint.Style.FILL
    }
    private val ringPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = 0xFF777777.toInt()
        style = Paint.Style.STROKE
        strokeWidth = dp(3f)
    }
    private val knobPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = 0xFF2878C8.toInt()
        style = Paint.Style.FILL
    }
    private var pointerId = MotionEvent.INVALID_POINTER_ID
    private var offsetX = 0f
    private var offsetY = 0f
    private var controlRadius = 1f

    init {
        isClickable = true
        isFocusable = true
    }

    fun inputVector(): TouchVector = TouchInputMath.fromOffset(offsetX, offsetY, controlRadius)

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val centerX = width / 2f
        val centerY = height / 2f
        controlRadius = min(width, height) * 0.34f
        val vector = inputVector()
        canvas.drawCircle(centerX, centerY, controlRadius, basePaint)
        canvas.drawCircle(centerX, centerY, controlRadius, ringPaint)
        canvas.drawCircle(
            centerX + vector.directionX.toFloat() * controlRadius,
            centerY - vector.directionZ.toFloat() * controlRadius,
            controlRadius * 0.38f,
            knobPaint
        )
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                pointerId = event.getPointerId(0)
                updateFrom(event, 0)
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                val index = event.findPointerIndex(pointerId)
                if (index >= 0) updateFrom(event, index)
                return true
            }
            MotionEvent.ACTION_POINTER_UP -> {
                if (event.getPointerId(event.actionIndex) == pointerId) resetInput()
                return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                resetInput()
                performClick()
                return true
            }
        }
        return true
    }

    override fun performClick(): Boolean {
        super.performClick()
        return true
    }

    private fun updateFrom(event: MotionEvent, index: Int) {
        val centerX = width / 2f
        val centerY = height / 2f
        controlRadius = min(width, height) * 0.34f
        val vector = TouchInputMath.fromOffset(
            event.getX(index) - centerX,
            event.getY(index) - centerY,
            controlRadius
        )
        offsetX = vector.directionX.toFloat() * controlRadius
        offsetY = -vector.directionZ.toFloat() * controlRadius
        invalidate()
    }

    private fun resetInput() {
        pointerId = MotionEvent.INVALID_POINTER_ID
        offsetX = 0f
        offsetY = 0f
        invalidate()
    }

    private fun dp(value: Float): Float = value * resources.displayMetrics.density
}
