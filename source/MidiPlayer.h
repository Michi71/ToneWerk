// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 jhordies
// MidiPlayer.h - demo MIDI file playback through the plugin's keyboard state (UI thread, no audio-thread allocations)
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>

// Plays the embedded demo MIDI file by driving keyboardState_ note-on/off events from the UI thread.
// Call tick() from the editor's timerCallback(); it advances the playback position and fires due events.
// No allocations or locks occur on the audio thread.
class MidiPlayer
{
public:
    enum class Song { ToneWerk, Blues };
    static constexpr int kNumSongs = 2;
    static const char* songName (Song s) { return s == Song::Blues ? "Blues" : "ToneWerk"; }

    explicit MidiPlayer (juce::MidiKeyboardState& keyboardState);
    ~MidiPlayer();

    void play();
    void stop();
    void togglePlayback();
    bool isPlaying() const { return playing_; }

    Song currentSong() const { return song_; }
    void selectSong (Song s); // stops playback, loads the new file, resets position

    // 0–1 position through the file; call from the UI thread
    float getProgress() const;

    // seek to a normalised position (0–1); call from the UI thread
    void seek (float position);

    // advance playback and fire due MIDI events; call from the editor's timerCallback()
    void tick();

private:
    void loadMidi (Song s);
    void allNotesOff();
    void fireEventsUpTo (double timeSeconds);

    juce::MidiKeyboardState& keyboardState_;
    juce::MidiMessageSequence sequence_; // all events, time in seconds
    double totalLengthSeconds_ = 0.0;
    double currentTimeSeconds_ = 0.0;
    int nextEventIndex_ = 0;
    bool playing_ = false;
    Song song_ = Song::ToneWerk;

    // wall-clock reference for tick()
    juce::int64 lastTickMs_ = 0;
};
