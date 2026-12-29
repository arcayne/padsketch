// SPDX-License-Identifier: GPL-3.0-or-later
package com.example.padsketch

import kotlin.math.floor

// The logic of the pad grid without Compose or Android types, so that plain unit tests cover it.
// Pad 0 is at the bottom left, the pads run left to right, and pad 15 is at the top right.

const val PADS_PER_SIDE = 4

/** The velocity at the top edge of a pad in the position mode. */
const val TOP_VELOCITY = 1.0f

/** The velocity at the bottom edge of a pad in the position mode. */
const val FLOOR_VELOCITY = 0.25f

/** The velocity of every note in the fixed mode. */
const val FIXED_VELOCITY = 1.0f

/** What [padAt] returns if there is no pad. */
const val NO_PAD = -1

/** The most pointers that [LitPadTracker] follows at the same time. */
const val MAX_POINTERS = 32

/**
 * The pad at a point relative to the top left corner of the grid, in pixels. Every point belongs
 * to a pad, and a point outside the grid belongs to the nearest one. Returns [NO_PAD] if the grid
 * has no area.
 */
fun padAt(x: Float, y: Float, width: Int, height: Int): Int {
    if (width <= 0 || height <= 0) {
        return NO_PAD
    }
    val rowFromTop = cellAt(y, height)
    return (PADS_PER_SIDE - 1 - rowFromTop) * PADS_PER_SIDE + cellAt(x, width)
}

/**
 * The velocity of a touch at [y] pixels below the top edge of a grid. In the position mode it
 * falls evenly from [TOP_VELOCITY] at the top edge of a pad to [FLOOR_VELOCITY] at its bottom
 * edge. The height must be positive.
 */
fun velocityAt(y: Float, height: Int, fixed: Boolean): Float {
    if (fixed) {
        return FIXED_VELOCITY
    }
    val fractionFromTop = (PADS_PER_SIDE * y / height - cellAt(y, height)).coerceIn(0f, 1f)
    return TOP_VELOCITY - (TOP_VELOCITY - FLOOR_VELOCITY) * fractionFromTop
}

/** The column or the row from the top that holds a position along one side of the grid. */
private fun cellAt(position: Float, length: Int): Int =
    floor(PADS_PER_SIDE * position / length).toInt().coerceIn(0, PADS_PER_SIDE - 1)

/**
 * Remembers on which pad each pointer went down, and works out which pads are lit. Allocates only
 * when it is created.
 */
class LitPadTracker {
    // The first `count` entries are in use.
    private val pointerIds = LongArray(MAX_POINTERS)
    private val pads = IntArray(MAX_POINTERS)
    private var count = 0

    /** A pointer went down on a pad. If [MAX_POINTERS] are already down, it is ignored. */
    fun pointerDown(pointerId: Long, pad: Int) {
        if (count < MAX_POINTERS) {
            pointerIds[count] = pointerId
            pads[count] = pad
            ++count
        }
    }

    /**
     * Takes the pointers that are still pressed, as the first [pressedCount] entries of
     * [pressedIds], and forgets all others. Returns the lit pads: bit n is set if at least one
     * pressed pointer went down on pad n.
     */
    fun update(pressedIds: LongArray, pressedCount: Int): Int {
        var kept = 0
        var litPads = 0
        for (i in 0 until count) {
            if (contains(pressedIds, pressedCount, pointerIds[i])) {
                pointerIds[kept] = pointerIds[i]
                pads[kept] = pads[i]
                ++kept
                litPads = litPads or (1 shl pads[i])
            }
        }
        count = kept
        return litPads
    }

    private fun contains(ids: LongArray, idCount: Int, id: Long): Boolean {
        for (i in 0 until idCount) {
            if (ids[i] == id) {
                return true
            }
        }
        return false
    }
}

/**
 * Plain counts for the info text. They are not Compose state, so counting never causes a
 * recomposition. Main thread only.
 */
class PadCounters {
    private var touches = 0
    private var refused = 0
    private var lastDelayMs = 0L
    private var maxDelayMs = 0L
    private var delaysUnder4 = 0
    private var delays4To7 = 0
    private var delays8To15 = 0
    private var delays16Up = 0
    private var compositions = 0

    /** Counts one down event. [delayMs] is the time from the touch to the native call. */
    fun countTouch(delayMs: Long, accepted: Boolean) {
        ++touches
        if (!accepted) {
            ++refused
        }
        lastDelayMs = delayMs
        maxDelayMs = maxOf(maxDelayMs, delayMs)
        when {
            delayMs < 4 -> ++delaysUnder4
            delayMs < 8 -> ++delays4To7
            delayMs < 16 -> ++delays8To15
            else -> ++delays16Up
        }
    }

    /** Counts one composition of the grid. */
    fun countComposition() {
        ++compositions
    }

    /** The counts, with one "key: value" per line. */
    fun describe(): String =
        "pad touches: $touches\n" +
            "pad refused: $refused\n" +
            "touch delay ms: last $lastDelayMs, max $maxDelayMs\n" +
            "touch delays: under 4: $delaysUnder4, 4 to 7: $delays4To7, " +
            "8 to 15: $delays8To15, 16 up: $delays16Up\n" +
            "grid compositions: $compositions\n"
}
