// SPDX-License-Identifier: GPL-3.0-or-later
package com.example.padsketch

import org.junit.Assert.assertEquals
import org.junit.Test

class PadCountersTest {
    private val counters = PadCounters()

    @Test
    fun everythingStartsAtZero() {
        assertEquals(
            """
            pad touches: 0
            pad refused: 0
            touch delay ms: last 0, max 0
            touch delays: under 4: 0, 4 to 7: 0, 8 to 15: 0, 16 up: 0
            grid compositions: 0

            """.trimIndent(),
            counters.describe(),
        )
    }

    @Test
    fun touchesAreCountedByResultAndDelay() {
        for (delayMs in longArrayOf(0, 3, 4, 7, 8, 9, 15, 16, 40, 2)) {
            counters.countTouch(delayMs, accepted = delayMs != 9L)
        }
        counters.countComposition()
        assertEquals(
            """
            pad touches: 10
            pad refused: 1
            touch delay ms: last 2, max 40
            touch delays: under 4: 3, 4 to 7: 2, 8 to 15: 3, 16 up: 2
            grid compositions: 1

            """.trimIndent(),
            counters.describe(),
        )
    }
}
