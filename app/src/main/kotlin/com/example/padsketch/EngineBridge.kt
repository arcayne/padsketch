// SPDX-License-Identifier: GPL-3.0-or-later
package com.example.padsketch

/**
 * Kotlin side of the JNI bridge. The native side is in src/main/cpp/engine_bridge.cpp.
 *
 * Call every function on the main thread only. The native audio output is not thread-safe.
 */
object EngineBridge {
    init {
        System.loadLibrary("padsketch_jni")
    }

    external fun engineVersion(): String

    /**
     * Makes sure that audio is running, and returns true if it is. Does nothing while a healthy
     * stream is open, and replaces a stream that has reported an error.
     */
    external fun startAudio(): Boolean

    /** Stops and closes the output stream, if there is one. */
    external fun stopAudio()

    external fun setToneEnabled(enabled: Boolean)

    /**
     * Queues a note on a pad (0 to 15) with a velocity from 0 to 1, without waiting for the audio
     * thread. Returns true if the note was queued. Returns false if no healthy stream is open, the
     * queue is full, the pad does not exist or the velocity is not finite. Main thread only.
     */
    external fun triggerPad(pad: Int, velocity: Float): Boolean

    /**
     * The state of the stream, the counters of the engine and the properties of the stream, with
     * one "key: value" per line.
     */
    external fun streamInfo(): String
}
