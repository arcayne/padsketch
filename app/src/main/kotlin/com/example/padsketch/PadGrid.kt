// SPDX-License-Identifier: GPL-3.0-or-later
package com.example.padsketch

import android.os.SystemClock
import androidx.compose.foundation.layout.Spacer
import androidx.compose.runtime.Composable
import androidx.compose.runtime.SideEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.input.pointer.PointerEvent
import androidx.compose.ui.input.pointer.changedToDown
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.dp

private val LIT_COLOR = Color(0xFFFFB300)
private val UNLIT_COLOR = Color(0xFF455A64)
private val PAD_GAP = 8.dp

/** What the pad grid keeps between touches. Main thread only. */
class PadGridState {
    val counters = PadCounters()

    /** True if every note plays at the same velocity. Read at the moment of each touch. */
    var fixedVelocity by mutableStateOf(false)

    /** Bit n is set while a pointer that went down on pad n is pressed. Read it only to draw. */
    var litPads by mutableIntStateOf(0)
        private set

    private val tracker = LitPadTracker()
    private val pressedIds = LongArray(MAX_POINTERS)

    /**
     * Plays a note for each pointer that has just gone down, and then updates the lit pads.
     *
     * Runs on the main thread while the view dispatches the touch event. It allocates nothing, so
     * it uses index loops. When the system cancels the touches, Compose sends an event in which
     * no pointer is pressed any more, and that clears the lit pads.
     */
    fun handle(event: PointerEvent, gridSize: IntSize) {
        val changes = event.changes
        for (i in changes.indices) {
            val change = changes[i]
            if (!change.changedToDown()) {
                continue
            }
            val pad = padAt(change.position.x, change.position.y, gridSize.width, gridSize.height)
            if (pad == NO_PAD) {
                continue
            }
            val velocity = velocityAt(change.position.y, gridSize.height, fixedVelocity)
            // Compose fills uptimeMillis from MotionEvent.getEventTime(), which is in the time
            // base of SystemClock.uptimeMillis().
            val delayMs = SystemClock.uptimeMillis() - change.uptimeMillis
            val accepted = EngineBridge.triggerPad(pad, velocity)
            change.consume()
            counters.countTouch(delayMs, accepted)
            tracker.pointerDown(change.id.value, pad)
        }

        var pressedCount = 0
        for (i in changes.indices) {
            if (changes[i].pressed && pressedCount < pressedIds.size) {
                pressedIds[pressedCount] = changes[i].id.value
                ++pressedCount
            }
        }
        litPads = tracker.update(pressedIds, pressedCount)
    }
}

/**
 * Draws the 16 pads and handles all their touches. [PadGridState.litPads] is read only while
 * drawing, so a touch redraws the grid without a recomposition.
 */
@Composable
fun PadGrid(state: PadGridState, modifier: Modifier = Modifier) {
    SideEffect { state.counters.countComposition() }
    Spacer(
        modifier = modifier
            .pointerInput(state) {
                awaitPointerEventScope {
                    while (true) {
                        state.handle(awaitPointerEvent(), size)
                    }
                }
            }
            .drawBehind { drawPads(state.litPads) },
    )
}

/** Every pad fills its cell except for half a gap on each side. */
private fun DrawScope.drawPads(litPads: Int) {
    val gap = PAD_GAP.toPx()
    val cell = Size(size.width / PADS_PER_SIDE, size.height / PADS_PER_SIDE)
    val padSize = Size(cell.width - gap, cell.height - gap)
    for (pad in 0 until PADS_PER_SIDE * PADS_PER_SIDE) {
        val column = pad % PADS_PER_SIDE
        val rowFromTop = PADS_PER_SIDE - 1 - pad / PADS_PER_SIDE
        drawRect(
            color = if (litPads and (1 shl pad) != 0) LIT_COLOR else UNLIT_COLOR,
            topLeft = Offset(column * cell.width + gap / 2, rowFromTop * cell.height + gap / 2),
            size = padSize,
        )
    }
}
