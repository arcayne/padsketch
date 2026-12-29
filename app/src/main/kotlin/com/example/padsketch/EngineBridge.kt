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

    /** Opens and starts the output stream. Returns true if audio is running afterwards. */
    external fun startAudio(): Boolean

    /** Stops and closes the output stream, if there is one. */
    external fun stopAudio()

    external fun setToneEnabled(enabled: Boolean)

    /** True when an error closed the stream. Call [stopAudio] and [startAudio] to recover. */
    external fun audioNeedsRestart(): Boolean

    /** The state and properties of the stream, with one "key: value" per line. */
    external fun streamInfo(): String
}
