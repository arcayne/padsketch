// SPDX-License-Identifier: GPL-3.0-or-later
//
// Implements the external functions of com.example.padsketch.EngineBridge. Kotlin calls them on
// the main thread only, because AudioOutput is not thread-safe.
#include <jni.h>

#include "audio_output.h"
#include "padsketch/engine.h"

namespace {

// Created on first use and never deleted, so that no destructor runs while the process exits
// and audio may still be running.
padsketch::app::AudioOutput& audioOutput() {
    static auto* const output = new padsketch::app::AudioOutput();
    return *output;
}

}  // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_example_padsketch_EngineBridge_engineVersion(JNIEnv* env, jobject /* bridge */) {
    // The version is plain ASCII, so it is valid modified UTF-8.
    return env->NewStringUTF(padsketch::version());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_example_padsketch_EngineBridge_startAudio(JNIEnv* /* env */, jobject /* bridge */) {
    return audioOutput().start() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_padsketch_EngineBridge_stopAudio(JNIEnv* /* env */, jobject /* bridge */) {
    audioOutput().stop();
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_padsketch_EngineBridge_setToneEnabled(JNIEnv* /* env */, jobject /* bridge */,
                                                       jboolean enabled) {
    audioOutput().setToneEnabled(enabled != JNI_FALSE);
}

// Called from the touch handler, so it must not wait: it makes no JNI call and takes no lock.
extern "C" JNIEXPORT jboolean JNICALL
Java_com_example_padsketch_EngineBridge_triggerPad(JNIEnv* /* env */, jobject /* bridge */,
                                                   jint pad, jfloat velocity) {
    return audioOutput().triggerPad(pad, velocity) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_example_padsketch_EngineBridge_streamInfo(JNIEnv* env, jobject /* bridge */) {
    // describe() returns plain ASCII, so it is valid modified UTF-8.
    return env->NewStringUTF(audioOutput().describe().c_str());
}
