// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 jhordies
// MidiPlayer.h - demo MIDI file playback injected into processBlock for sample-accurate timing
//
// All songs are loaded once in the constructor (message thread). The editor controls playback
// (play/stop/seek/song) via atomics. The processor calls fillMidiBuffer() once per processBlock
// to inject due events — note-on/off, program changes, pedal — at their exact sample positions.
// No allocation or locking occurs on the audio thread.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>

class MidiPlayer
{
public:
    enum class Song { ToneWerk, Blues };
    static constexpr int kNumSongs = 2;
    static const char* songName (Song s) { return s == Song::Blues ? "Blues" : "Demo"; }

    MidiPlayer();

    // --- message/editor thread ---

    void play();
    void stop();
    void togglePlayback();
    bool isPlaying() const { return playing_.load (std::memory_order_relaxed); }

    Song currentSong() const { return song_; }
    void selectSong (Song s); // stops, switches to new song, resets position

    // 0–1 progress, updated by the audio thread each block
    float getProgress() const { return progress_.load (std::memory_order_relaxed); }

    // seek to normalised position; safe to call from the message thread
    void seek (float position);

    // --- audio thread ---

    // inject due MIDI events into midi for the current block; advances playback position.
    // sampleRate must match the host rate. Call before keyboardState_.processNextMidiBuffer().
    void fillMidiBuffer (juce::MidiBuffer& midi, int numSamples, double sampleRate);

private:
    struct SongData
    {
        juce::MidiMessageSequence sequence;
        double totalLengthSeconds = 0.0;
    };

    static SongData loadSong (Song s);
    void switchToSong (Song s);  // audio thread only — no allocation
    void injectEvent (juce::MidiBuffer& midi, const juce::MidiMessage& msg, int samplePos);
    void allNotesOff (juce::MidiBuffer& midi, int samplePos);
    void chase (juce::MidiBuffer& midi); // the program and the pedals as they are at the current position

    std::array<SongData, kNumSongs> songs_; // loaded once in constructor, read-only on audio thread
    Song song_ = Song::ToneWerk;

    // shared atomics: written by message thread, read by audio thread
    std::atomic<bool>  playing_       { false };
    std::atomic<float> seekPos_       { -1.0f }; // -1 = no pending seek
    std::atomic<bool>  songDirty_     { false };  // selectSong triggered a switch
    std::atomic<bool>  stopRequested_ { false };  // stop() without touching audio-thread state

    // audio-thread state (not shared)
    double currentTimeSeconds_ = 0.0;
    int    nextEventIndex_      = 0;
    bool   chase_               = false; // playback starts again somewhere in the song: chase() first

    // message thread: pending song for switch
    Song pendingSong_ = Song::ToneWerk;

    // written by audio thread, read by message thread (UI update)
    std::atomic<float> progress_ { 0.0f };
};
