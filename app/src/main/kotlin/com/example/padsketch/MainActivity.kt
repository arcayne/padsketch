// SPDX-License-Identifier: GPL-3.0-or-later
package com.example.padsketch

import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.BasicText
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

private const val POLL_INTERVAL_MS = 500L

class MainActivity : ComponentActivity() {
    private val handler = Handler(Looper.getMainLooper())
    private var toneOn by mutableStateOf(false)
    private var streamInfo by mutableStateOf("")

    private val poll = object : Runnable {
        override fun run() {
            // Does nothing while audio runs. Otherwise it reopens the stream after an error, or
            // tries again after a failed start.
            EngineBridge.startAudio()
            streamInfo = EngineBridge.streamInfo()
            handler.postDelayed(this, POLL_INTERVAL_MS)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // The five-minute listening test must not be cut short by the screen timeout.
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        val engineVersion = EngineBridge.engineVersion()
        setContent {
            ToneScreen(engineVersion, toneOn, streamInfo, onToggleTone = { setTone(!toneOn) })
        }
    }

    override fun onStart() {
        super.onStart()
        EngineBridge.startAudio()
        handler.post(poll)
    }

    override fun onStop() {
        handler.removeCallbacks(poll)
        setTone(false)
        EngineBridge.stopAudio()
        super.onStop()
    }

    private fun setTone(on: Boolean) {
        toneOn = on
        EngineBridge.setToneEnabled(on)
    }
}

@Composable
private fun ToneScreen(
    engineVersion: String,
    toneOn: Boolean,
    streamInfo: String,
    onToggleTone: () -> Unit,
) {
    Column(modifier = Modifier.fillMaxSize().safeDrawingPadding().padding(16.dp)) {
        BasicText("padsketch engine $engineVersion")
        Box(
            modifier = Modifier
                .weight(1f)
                .fillMaxWidth()
                .padding(vertical = 16.dp)
                .background(if (toneOn) Color(0xFF2E7D32) else Color(0xFF455A64))
                .clickable(onClick = onToggleTone),
            contentAlignment = Alignment.Center,
        ) {
            BasicText(
                text = if (toneOn) "Tone on. Tap to stop." else "Tone off. Tap to play.",
                style = TextStyle(color = Color.White, fontSize = 24.sp),
            )
        }
        BasicText(
            text = streamInfo,
            modifier = Modifier.weight(1f).verticalScroll(rememberScrollState()),
            style = TextStyle(fontFamily = FontFamily.Monospace),
        )
    }
}
