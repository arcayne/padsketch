// SPDX-License-Identifier: GPL-3.0-or-later
package com.example.padsketch

/** Kotlin side of the JNI bridge. The native side is in src/main/cpp/engine_bridge.cpp. */
object EngineBridge {
    init {
        System.loadLibrary("padsketch_jni")
    }

    external fun engineVersion(): String
}
