// SPDX-License-Identifier: GPL-3.0-or-later
#include <jni.h>

#include "padsketch/engine.h"

// Implements com.example.padsketch.EngineBridge.engineVersion().
extern "C" JNIEXPORT jstring JNICALL
Java_com_example_padsketch_EngineBridge_engineVersion(JNIEnv* env, jobject /* bridge */) {
    // The version is plain ASCII, so it is valid modified UTF-8.
    return env->NewStringUTF(padsketch::version());
}
