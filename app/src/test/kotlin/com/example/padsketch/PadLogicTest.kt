// SPDX-License-Identifier: GPL-3.0-or-later
package com.example.padsketch

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

// The expected values are written as plain numbers, not as the constants of the code, so that a
// changed constant fails a test.
class PadLogicTest {
    // Cells of 100 by 200 pixels. Different sides catch a mix-up of width and height.
    private val width = 400
    private val height = 800

    @Test
    fun cellCentresGiveThePadsFromTheBottomLeftToTheTopRight() {
        val rowsFromTheTop = listOf(
            listOf(12, 13, 14, 15),
            listOf(8, 9, 10, 11),
            listOf(4, 5, 6, 7),
            listOf(0, 1, 2, 3),
        )
        rowsFromTheTop.forEachIndexed { row, pads ->
            pads.forEachIndexed { column, pad ->
                assertEquals(pad, padAt(50f + 100f * column, 100f + 200f * row, width, height))
            }
        }
    }

    @Test
    fun cornersGiveTheCornerPads() {
        assertEquals(12, padAt(0f, 0f, width, height))
        assertEquals(15, padAt(400f, 0f, width, height))
        assertEquals(0, padAt(0f, 800f, width, height))
        assertEquals(3, padAt(400f, 800f, width, height))
    }

    @Test
    fun outerEdgesGiveTheNearestPads() {
        assertEquals(13, padAt(150f, 0f, width, height))
        assertEquals(1, padAt(150f, 800f, width, height))
        assertEquals(8, padAt(0f, 300f, width, height))
        assertEquals(11, padAt(400f, 300f, width, height))
    }

    @Test
    fun pointsOutsideTheGridGiveTheNearestPads() {
        assertEquals(12, padAt(-5f, -5f, width, height))
        assertEquals(3, padAt(405f, 805f, width, height))
    }

    @Test
    fun aCellBorderSeparatesTheNeighbouringPads() {
        // Left and right of the border between the first two columns, in the bottom row.
        assertEquals(0, padAt(99.5f, 700f, width, height))
        assertEquals(1, padAt(100.5f, 700f, width, height))
        // Above and below the border between the two lowest rows, in the left column.
        assertEquals(4, padAt(50f, 599.5f, width, height))
        assertEquals(0, padAt(50f, 600.5f, width, height))
    }

    @Test
    fun aGridWithoutAreaHasNoPad() {
        assertEquals(-1, padAt(0f, 0f, 0, height))
        assertEquals(-1, padAt(0f, 0f, width, 0))
        assertEquals(-1, padAt(0f, 0f, -1, height))
        assertEquals(-1, padAt(0f, 0f, width, -1))
    }

    @Test
    fun velocityIsFullAtTheTopOfACellAndHalfwayDownInItsMiddle() {
        for (row in 0..3) {
            val top = 200f * row
            assertEquals(1.0f, velocityAt(top, height, fixed = false), 0f)
            assertEquals(0.625f, velocityAt(top + 100f, height, fixed = false), 0f)
        }
    }

    @Test
    fun velocityFallsToTheFloorAtTheBottomOfACell() {
        for (row in 0..3) {
            val justAboveTheBottom = 200f * row + 199f
            // 199 of 200 pixels down: 1 - 0.75 * 0.995.
            assertEquals(0.25375f, velocityAt(justAboveTheBottom, height, fixed = false), 1e-5f)
        }
        assertEquals(0.25f, velocityAt(800f, height, fixed = false), 0f)
    }

    @Test
    fun velocityStaysInItsRange() {
        // 1007 does not divide by 4, so the cell borders are not whole pixels.
        for (gridHeight in listOf(800, 1007)) {
            for (step in -20..2 * gridHeight + 20) {
                val velocity = velocityAt(step / 2f, gridHeight, fixed = false)
                assertTrue("velocity $velocity at ${step / 2f}", velocity in 0.25f..1.0f)
            }
        }
    }

    @Test
    fun fixedVelocityIsAlwaysFull() {
        for (y in 0..800) {
            assertEquals(1.0f, velocityAt(y.toFloat(), height, fixed = true), 0f)
        }
    }
}
