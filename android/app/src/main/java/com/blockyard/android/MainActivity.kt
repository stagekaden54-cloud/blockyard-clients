package com.blockyard.android

import android.app.Activity
import android.os.Bundle
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.TextView

class MainActivity : Activity() {
    private external fun nativeRuntimeInfo(): String

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        val title = TextView(this).apply {
            text = "BLOCKYARD"
            textSize = 28f
            gravity = Gravity.CENTER
        }

        val subtitle = TextView(this).apply {
            text = "Android client foundation"
            textSize = 16f
            gravity = Gravity.CENTER
        }

        val runtimeStatus = TextView(this).apply {
            textSize = 14f
            gravity = Gravity.CENTER
            text = try {
                nativeRuntimeInfo()
            } catch (error: UnsatisfiedLinkError) {
                "Native runtime failed to load: ${error.message}"
            }
        }

        val content = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(32, 32, 32, 32)
            addView(title)
            addView(subtitle)
            addView(runtimeStatus)
        }

        setContentView(content)
    }

    companion object {
        init {
            System.loadLibrary("blockyard-android-core")
        }
    }
}
