// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 jhordies
#include "MidiPlayer.h"

#include <BinaryData.h>

MidiPlayer::MidiPlayer (juce::MidiKeyboardState& keyboardState)
    : keyboardState_ (keyboardState)
{
    loadMidi (Song::ToneWerk);
}

MidiPlayer::~MidiPlayer()
{
    stop();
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

    // merge all tracks into one flat sequence sorted by time
    for (int t = 0; t < file.getNumTracks(); ++t)
        if (const auto* track = file.getTrack (t))
            for (int i = 0; i < track->getNumEvents(); ++i)
                sequence_.addEvent (track->getEventPointer (i)->message);

    sequence_.sort();
    sequence_.updateMatchedPairs();

    // find the last note-off or note-on to determine total length
    for (int i = 0; i < sequence_.getNumEvents(); ++i)
    {
        const auto& msg = sequence_.getEventPointer (i)->message;
        if (msg.isNoteOnOrOff())
            totalLengthSeconds_ = juce::jmax (totalLengthSeconds_, msg.getTimeStamp());
    }
    // add a small tail so the last note can ring out before looping
    totalLengthSeconds_ += 2.0;
    song_ = s;
}

void MidiPlayer::selectSong (Song s)
{
    if (s == song_)
        return;
    const bool wasPlaying = playing_;
    stop();
    loadMidi (s);
    if (wasPlaying)
        play();
}

void MidiPlayer::play()
{
    if (playing_)
        return;
    playing_ = true;
    lastTickMs_ = juce::Time::currentTimeMillis();
}

void MidiPlayer::stop()
{
    if (! playing_)
        return;
    playing_ = false;
    allNotesOff();
}

void MidiPlayer::togglePlayback()
{
    if (playing_)
        stop();
    else
        play();
}

float MidiPlayer::getProgress() const
{
    if (totalLengthSeconds_ <= 0.0)
        return 0.0f;
    return float (currentTimeSeconds_ / totalLengthSeconds_);
}

void MidiPlayer::seek (float position)
{
    const bool wasPlaying = playing_;
    if (wasPlaying)
    {
        playing_ = false;
        allNotesOff();
    }

    currentTimeSeconds_ = double (juce::jlimit (0.0f, 1.0f, position)) * totalLengthSeconds_;

    // find the first event at or after the new position
    nextEventIndex_ = 0;
    for (int i = 0; i < sequence_.getNumEvents(); ++i)
    {
        if (sequence_.getEventPointer (i)->message.getTimeStamp() >= currentTimeSeconds_)
            break;
        nextEventIndex_ = i + 1;
    }

    if (wasPlaying)
    {
        playing_ = true;
        lastTickMs_ = juce::Time::currentTimeMillis();
    }
}

void MidiPlayer::tick()
{
    if (! playing_)
        return;

    const juce::int64 nowMs = juce::Time::currentTimeMillis();
    const double elapsed = double (nowMs - lastTickMs_) / 1000.0;
    lastTickMs_ = nowMs;

    currentTimeSeconds_ += elapsed;

    if (currentTimeSeconds_ >= totalLengthSeconds_)
    {
        // loop: fire remaining events, then restart
        fireEventsUpTo (totalLengthSeconds_);
        allNotesOff();
        currentTimeSeconds_ = 0.0;
        nextEventIndex_ = 0;
        lastTickMs_ = juce::Time::currentTimeMillis();
    }

    fireEventsUpTo (currentTimeSeconds_);
}

void MidiPlayer::fireEventsUpTo (double timeSeconds)
{
    while (nextEventIndex_ < sequence_.getNumEvents())
    {
        const auto& msg = sequence_.getEventPointer (nextEventIndex_)->message;
        if (msg.getTimeStamp() > timeSeconds)
            break;

        if (msg.isNoteOn())
            keyboardState_.noteOn (msg.getChannel(), msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff())
            keyboardState_.noteOff (msg.getChannel(), msg.getNoteNumber(), msg.getFloatVelocity());

        ++nextEventIndex_;
    }
}

void MidiPlayer::allNotesOff()
{
    for (int ch = 1; ch <= 16; ++ch)
        keyboardState_.allNotesOff (ch);
}
