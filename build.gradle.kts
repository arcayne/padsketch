// SPDX-License-Identifier: GPL-3.0-or-later
// Update versions here and in THIRD_PARTY.md together.
plugins {
    id("com.android.application") version "9.5.3" apply false
    // The Android Gradle Plugin compiles Kotlin itself. Declaring this plugin here also
    // raises its built-in Kotlin compiler to the same version.
    id("org.jetbrains.kotlin.plugin.compose") version "2.5.0" apply false
}
