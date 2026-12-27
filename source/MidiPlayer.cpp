// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 jhordies
#include "MidiPlayer.h"

#include <BinaryData.h>

#include <utility>

MidiPlayer::MidiPlayer()
{
    // Load all songs once on the message thread — no allocation on the audio thread.
    for (int i = 0; i < kNumSongs; ++i)
        songs_[size_t (i)] = loadSong (static_cast<Song> (i));
}

MidiPlayer::SongData MidiPlayer::loadSong (Song s)
{
    const void* data = nullptr;
    int size = 0;
    switch (s)
    {
        case Song::Blues:
            data = BinaryData::ToneWerkBlues_mid;
            size = BinaryData::ToneWerkBlues_midSize;
            break;
        case Song::ToneWerk:
            data = BinaryData::ToneWerkDemo_mid;
            size = BinaryData::ToneWerkDemo_midSize;
            break;
    }

    SongData result;
    juce::MemoryInputStream stream (data, size_t (size), false);
    juce::MidiFile file;
    if (! file.readFrom (stream))
        return result;

    file.convertTimestampTicksToSeconds();

    for (int t = 0; t < file.getNumTracks(); ++t)
        if (const auto* track = file.getTrack (t))
            for (int i = 0; i < track->getNumEvents(); ++i)
                result.sequence.addEvent (track->getEventPointer (i)->message);

    result.sequence.sort();
    result.sequence.updateMatchedPairs();

    for (int i = 0; i < result.sequence.getNumEvents(); ++i)
    {
        const auto& msg = result.sequence.getEventPointer (i)->message;
        if (msg.isNoteOnOrOff())
            result.totalLengthSeconds = juce::jmax (result.totalLengthSeconds, msg.getTimeStamp());
    }
    result.totalLengthSeconds += 2.0; // tail so the last note rings out before looping
    return result;
}

void MidiPlayer::switchToSong (Song s)
{
    currentTimeSeconds_ = 0.0;
    nextEventIndex_      = 0;
    song_                = s;
    progress_.store (0.0f, std::memory_order_relaxed);
}

void MidiPlayer::selectSong (Song s)
{
    if (s == song_ && ! songDirty_.load (std::memory_order_relaxed))
        return;
    playing_.store (false, std::memory_order_relaxed);
    pendingSong_ = s;
    songDirty_.store (true, std::memory_order_relaxed);
}

void MidiPlayer::play()
{
    playing_.store (true, std::memory_order_relaxed);
}

void MidiPlayer::stop()
{
    playing_.store (false, std::memory_order_relaxed);
    stopRequested_.store (true, std::memory_order_relaxed);
}

void MidiPlayer::togglePlayback()
{
    if (playing_.load (std::memory_order_relaxed))
        stop();
    else
        play();
}

void MidiPlayer::seek (float position)
{
    seekPos_.store (juce::jlimit (0.0f, 1.0f, position), std::memory_order_relaxed);
}

void MidiPlayer::fillMidiBuffer (juce::MidiBuffer& midi, int numSamples, double sampleRate)
{
    // handle a song switch requested from the message thread (no allocation)
    if (songDirty_.exchange (false, std::memory_order_relaxed))
    {
        allNotesOff (midi, 0);
        switchToSong (pendingSong_);
        return;
    }

    // handle a stop request (send pedal release without reading currentTimeSeconds_ on message thread)
    if (stopRequested_.exchange (false, std::memory_order_relaxed))
    {
        allNotesOff (midi, 0);
        chase_ = true;
    }

    // handle a pending seek
    const float pendingSeek = seekPos_.exchange (-1.0f, std::memory_order_relaxed);
    if (pendingSeek >= 0.0f)
    {
        allNotesOff (midi, 0);
        const double total = songs_[size_t (song_)].totalLengthSeconds;
        currentTimeSeconds_ = double (pendingSeek) * total;
        nextEventIndex_ = 0;
        const auto& seq = songs_[size_t (song_)].sequence;
        for (int i = 0; i < seq.getNumEvents(); ++i)
        {
            if (seq.getEventPointer (i)->message.getTimeStamp() >= currentTimeSeconds_)
                break;
            nextEventIndex_ = i + 1;
        }
        progress_.store (pendingSeek, std::memory_order_relaxed);
        chase_ = true;
    }

    if (! playing_.load (std::memory_order_relaxed))
        return;

    const auto& songData = songs_[size_t (song_)];
    if (songData.totalLengthSeconds <= 0.0 || sampleRate <= 0.0)
        return;

    // only while playing: a click on the bar of the stopped player must not change the preset
    if (std::exchange (chase_, false))
        chase (midi);

    const double secondsPerSample = 1.0 / sampleRate;
    const auto& seq = songData.sequence;

    for (int s = 0; s < numSamples; ++s)
    {
        const double t = currentTimeSeconds_ + s * secondsPerSample;

        if (t >= songData.totalLengthSeconds)
        {
            while (nextEventIndex_ < seq.getNumEvents())
            {
                injectEvent (midi, seq.getEventPointer (nextEventIndex_)->message, s);
                ++nextEventIndex_;
            }
            allNotesOff (midi, s);
            currentTimeSeconds_ = -(s + 1) * secondsPerSample;
            nextEventIndex_ = 0;
            continue; // t is still the end of the song: the next sample is its start
        }

        while (nextEventIndex_ < seq.getNumEvents())
        {
            const auto& msg = seq.getEventPointer (nextEventIndex_)->message;
            if (msg.getTimeStamp() > t)
                break;
            injectEvent (midi, msg, s);
            ++nextEventIndex_;
        }
    }

    currentTimeSeconds_ += numSamples * secondsPerSample;
    progress_.store (float (currentTimeSeconds_ / songData.totalLengthSeconds), std::memory_order_relaxed);
}

void MidiPlayer::injectEvent (juce::MidiBuffer& midi, const juce::MidiMessage& msg, int samplePos)
{
    if (msg.isNoteOnOrOff() || msg.isProgramChange()
        || (msg.isController() && (msg.getControllerNumber() == 64
                                   || msg.getControllerNumber() == 66
                                   || msg.getControllerNumber() == 67)))
    {
        midi.addEvent (msg, samplePos);
    }
}

void MidiPlayer::chase (juce::MidiBuffer& midi)
{
    const auto& seq = songs_[size_t (song_)].sequence;
    const juce::MidiMessage* program = nullptr;
    std::array<const juce::MidiMessage*, 3> pedals {}; // CC64, CC66, CC67
    for (int i = 0; i < nextEventIndex_; ++i)
    {
        const auto& msg = seq.getEventPointer (i)->message;
        if (msg.isProgramChange())
            program = &msg;
        else if (msg.isController())
            for (size_t k = 0; k < pedals.size(); ++k)
                if (msg.getControllerNumber() == std::array { 64, 66, 67 }[k])
                    pedals[k] = &msg;
    }
    if (program != nullptr)
        midi.addEvent (*program, 0);
    for (const auto* pedal : pedals)
        if (pedal != nullptr)
            midi.addEvent (*pedal, 0);
}

void MidiPlayer::allNotesOff (juce::MidiBuffer& midi, int samplePos)
{
    for (int ch = 1; ch <= 16; ++ch)
    {
        midi.addEvent (juce::MidiMessage::allNotesOff (ch), samplePos);
        midi.addEvent (juce::MidiMessage::controllerEvent (ch, 64, 0), samplePos); // sustain off
        midi.addEvent (juce::MidiMessage::controllerEvent (ch, 66, 0), samplePos); // sostenuto off
        midi.addEvent (juce::MidiMessage::controllerEvent (ch, 67, 0), samplePos); // soft pedal off
    }
}
