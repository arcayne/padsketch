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
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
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
import androidx.compose.ui.layout.layout
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

private const val POLL_INTERVAL_MS = 500L

class MainActivity : ComponentActivity() {
    private val handler = Handler(Looper.getMainLooper())
    private val padGrid = PadGridState()
    private var toneOn by mutableStateOf(false)
    private var infoText by mutableStateOf("")

    private val poll = object : Runnable {
        override fun run() {
            // Does nothing while audio runs. Otherwise it reopens the stream after an error, or
            // tries again after a failed start.
            EngineBridge.startAudio()
            infoText = padGrid.counters.describe() + EngineBridge.streamInfo()
            handler.postDelayed(this, POLL_INTERVAL_MS)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // The five-minute listening test must not be cut short by the screen timeout.
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        val engineVersion = EngineBridge.engineVersion()
        setContent {
            PadScreen(
                engineVersion = engineVersion,
                toneOn = toneOn,
                onToggleTone = { setTone(!toneOn) },
                padGrid = padGrid,
                infoText = { infoText },
            )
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
private fun PadScreen(
    engineVersion: String,
    toneOn: Boolean,
    onToggleTone: () -> Unit,
    padGrid: PadGridState,
    infoText: () -> String,
) {
    Column(modifier = Modifier.fillMaxSize().safeDrawingPadding().padding(16.dp)) {
        // At most two thirds of the height, so that the text below keeps at least a third.
        Column(
            modifier = Modifier.atMostTwoThirdsOfTheHeight().padding(bottom = 16.dp),
            verticalArrangement = Arrangement.spacedBy(16.dp),
        ) {
            BasicText("padsketch engine $engineVersion")
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                ScreenButton(
                    text = if (toneOn) "Tone on. Tap to stop." else "Tone off. Tap to play.",
                    color = if (toneOn) Color(0xFF2E7D32) else Color(0xFF455A64),
                    onClick = onToggleTone,
                    modifier = Modifier.weight(1f),
                )
                VelocityButton(padGrid, modifier = Modifier.weight(1f))
            }
            // aspectRatio takes the full width, or the height that is left if that is smaller.
            PadGrid(
                state = padGrid,
                modifier = Modifier.align(Alignment.CenterHorizontally).aspectRatio(1f),
            )
        }
        InfoText(infoText, modifier = Modifier.weight(1f).fillMaxWidth())
    }
}

/** Reads the velocity mode here, so that a change of the mode recomposes only this button. */
@Composable
private fun VelocityButton(padGrid: PadGridState, modifier: Modifier = Modifier) {
    ScreenButton(
        text = if (padGrid.fixedVelocity) "Velocity: fixed" else "Velocity: position",
        color = Color(0xFF455A64),
        onClick = { padGrid.fixedVelocity = !padGrid.fixedVelocity },
        modifier = modifier,
    )
}

@Composable
private fun ScreenButton(
    text: String,
    color: Color,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
) {
    Box(
        modifier = modifier.height(48.dp).background(color).clickable(onClick = onClick),
        contentAlignment = Alignment.Center,
    ) {
        BasicText(text = text, style = TextStyle(color = Color.White, fontSize = 14.sp))
    }
}

/**
 * Takes the text as a function and calls it here, so that the poll recomposes only this text and
 * never the pad grid.
 */
@Composable
private fun InfoText(text: () -> String, modifier: Modifier = Modifier) {
    BasicText(
        text = text(),
        modifier = modifier.verticalScroll(rememberScrollState()),
        style = TextStyle(fontFamily = FontFamily.Monospace),
    )
}

private fun Modifier.atMostTwoThirdsOfTheHeight(): Modifier = layout { measurable, constraints ->
    val placeable = measurable.measure(
        constraints.copy(minHeight = 0, maxHeight = constraints.maxHeight * 2 / 3),
    )
    layout(placeable.width, placeable.height) { placeable.place(0, 0) }
}
