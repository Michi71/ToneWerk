// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71

// Native side of the Android settings-button overlay.
// Called from ToneWerkActivity via JNI; opens JUCE's built-in
// audio/MIDI settings dialog on the message thread.
//
// Including juce_StandaloneFilterWindow.h for declarations only —
// the definitions are in the unity build TU, not here.

#include <jni.h>
#include <juce_core/juce_core.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

extern "C" JNIEXPORT void JNICALL
Java_de_michi71_tonewerk_ToneWerkActivity_nativeShowAudioSettings (JNIEnv*, jobject)
{
    juce::MessageManager::callAsync ([]
    {
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            holder->showAudioSettingsDialog();
    });
}
