// SPDX-License-Identifier: GPL-3.0-or-later
package com.example.padsketch

import org.junit.Assert.assertEquals
import org.junit.Test

class LitPadTrackerTest {
    private val tracker = LitPadTracker()

    private fun litPads(vararg pressedIds: Long) = tracker.update(pressedIds, pressedIds.size)

    @Test
    fun onePointerLightsOnePad() {
        tracker.pointerDown(7L, 5)
        assertEquals(0b10_0000, litPads(7L))
        assertEquals(0, litPads())
    }

    @Test
    fun everyPadHasItsOwnBit() {
        for (pad in 0..15) {
            tracker.pointerDown(pad.toLong(), pad)
            assertEquals(1 shl pad, litPads(pad.toLong()))
        }
    }

    @Test
    fun twoPointersKeepAPadLitUntilBothAreGone() {
        tracker.pointerDown(1L, 3)
        tracker.pointerDown(2L, 3)
        assertEquals(0b1000, litPads(1L, 2L))
        assertEquals(0b1000, litPads(2L))
        assertEquals(0, litPads())
    }

    @Test
    fun aPointerThatStaysDownKeepsItsFirstPad() {
        // A slide is an event in which the pointer is still pressed, with no new pointerDown().
        tracker.pointerDown(1L, 0)
        repeat(3) { assertEquals(0b1, litPads(1L)) }
    }

    @Test
    fun anEmptyListClearsTheMask() {
        tracker.pointerDown(1L, 0)
        tracker.pointerDown(2L, 15)
        assertEquals(0b1000_0000_0000_0001, litPads(1L, 2L))
        assertEquals(0, litPads())
        // The pointers are forgotten, not only hidden.
        assertEquals(0, litPads(1L, 2L))
    }

    @Test
    fun anIdThatIsUsedAgainLightsItsNewPad() {
        tracker.pointerDown(1L, 2)
        assertEquals(0b100, litPads(1L))
        assertEquals(0, litPads())
        tracker.pointerDown(1L, 9)
        assertEquals(0b10_0000_0000, litPads(1L))
    }

    @Test
    fun aPointerThatNeverWentDownOnAPadLightsNothing() {
        assertEquals(0, litPads(1L))
    }

    @Test
    fun sixteenPointersAreTrackedAtOnce() {
        val ids = LongArray(16) { 100L + it }
        ids.forEachIndexed { pad, id -> tracker.pointerDown(id, pad) }
        assertEquals(0xFFFF, tracker.update(ids, 16))
        assertEquals(0xFF00, tracker.update(ids.copyOfRange(8, 16), 8))
    }

    @Test
    fun onlyTheFirstEntriesOfTheListCount() {
        tracker.pointerDown(1L, 0)
        tracker.pointerDown(2L, 1)
        assertEquals(0b1, tracker.update(longArrayOf(1L, 2L), 1))
    }
}
