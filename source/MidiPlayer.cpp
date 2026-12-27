// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 jhordies
#include "MidiPlayer.h"

#include <BinaryData.h>

MidiPlayer::MidiPlayer()
{
    loadMidi (Song::ToneWerk);
}

void MidiPlayer::loadMidi (Song s)
{
    const void* data = nullptr;
    int size = 0;
    if (s == Song::Blues)
    {
        data = BinaryData::ToneWerkBlues_mid;
        size = BinaryData::ToneWerkBlues_midSize;
    }
    else
    {
        data = BinaryData::ToneWerkDemo_mid;
        size = BinaryData::ToneWerkDemo_midSize;
    }

    sequence_.clear();
    totalLengthSeconds_ = 0.0;
    currentTimeSeconds_ = 0.0;
    nextEventIndex_ = 0;

    juce::MemoryInputStream stream (data, size_t (size), false);
    juce::MidiFile file;
    if (! file.readFrom (stream))
        return;

    file.convertTimestampTicksToSeconds();

    for (int t = 0; t < file.getNumTracks(); ++t)
        if (const auto* track = file.getTrack (t))
            for (int i = 0; i < track->getNumEvents(); ++i)
                sequence_.addEvent (track->getEventPointer (i)->message);

    sequence_.sort();
    sequence_.updateMatchedPairs();

    for (int i = 0; i < sequence_.getNumEvents(); ++i)
    {
        const auto& msg = sequence_.getEventPointer (i)->message;
        if (msg.isNoteOnOrOff())
            totalLengthSeconds_ = juce::jmax (totalLengthSeconds_, msg.getTimeStamp());
    }
    totalLengthSeconds_ += 2.0; // tail so the last note rings out before looping
    song_ = s;
    progress_.store (0.0f, std::memory_order_relaxed);
}

void MidiPlayer::selectSong (Song s)
{
    if (s == song_ && !songDirty_.load (std::memory_order_relaxed))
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
    // request a seek to current position to trigger allNotesOff on the audio thread
    seekPos_.store (float (currentTimeSeconds_ / juce::jmax (totalLengthSeconds_, 1e-9)), std::memory_order_relaxed);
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
    // handle a song change requested from the message thread
    if (songDirty_.exchange (false, std::memory_order_relaxed))
    {
        allNotesOff (midi, 0);
        loadMidi (pendingSong_);
        return;
    }

    // handle a pending seek
    const float pendingSeek = seekPos_.exchange (-1.0f, std::memory_order_relaxed);
    if (pendingSeek >= 0.0f)
    {
        allNotesOff (midi, 0);
        currentTimeSeconds_ = double (pendingSeek) * totalLengthSeconds_;
        nextEventIndex_ = 0;
        for (int i = 0; i < sequence_.getNumEvents(); ++i)
        {
            if (sequence_.getEventPointer (i)->message.getTimeStamp() >= currentTimeSeconds_)
                break;
            nextEventIndex_ = i + 1;
        }
        progress_.store (pendingSeek, std::memory_order_relaxed);
    }

    if (! playing_.load (std::memory_order_relaxed))
        return;

    if (totalLengthSeconds_ <= 0.0 || sampleRate <= 0.0)
        return;

    const double secondsPerSample = 1.0 / sampleRate;

    // inject events sample-accurately across the block
    for (int s = 0; s < numSamples; ++s)
    {
        const double t = currentTimeSeconds_ + s * secondsPerSample;

        if (t >= totalLengthSeconds_)
        {
            // loop: inject remaining events, then restart from the top
            while (nextEventIndex_ < sequence_.getNumEvents())
            {
                const auto& msg = sequence_.getEventPointer (nextEventIndex_)->message;
                injectEvent (midi, msg, s);
                ++nextEventIndex_;
            }
            allNotesOff (midi, s);
            currentTimeSeconds_ = -(s + 1) * secondsPerSample; // will be advanced to 0 at end
            nextEventIndex_ = 0;
        }

        while (nextEventIndex_ < sequence_.getNumEvents())
        {
            const auto& msg = sequence_.getEventPointer (nextEventIndex_)->message;
            if (msg.getTimeStamp() > t)
                break;
            injectEvent (midi, msg, s);
            ++nextEventIndex_;
        }
    }

    currentTimeSeconds_ += numSamples * secondsPerSample;
    progress_.store (float (currentTimeSeconds_ / totalLengthSeconds_), std::memory_order_relaxed);
}

void MidiPlayer::injectEvent (juce::MidiBuffer& midi, const juce::MidiMessage& msg, int samplePos)
{
    // forward note-on/off, program changes, and pedal CCs (sustain 64, sostenuto 66, soft 67)
    if (msg.isNoteOnOrOff() || msg.isProgramChange()
        || (msg.isController() && (msg.getControllerNumber() == 64
                                   || msg.getControllerNumber() == 66
                                   || msg.getControllerNumber() == 67)))
    {
        midi.addEvent (msg, samplePos);
    }
}

void MidiPlayer::allNotesOff (juce::MidiBuffer& midi, int samplePos)
{
    for (int ch = 1; ch <= 16; ++ch)
        midi.addEvent (juce::MidiMessage::allNotesOff (ch), samplePos);
}
