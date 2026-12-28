// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Per-instrument render and audio-analysis tests (hidden: ./Tests "[.analysis]").
//
// Renders a short note sequence through each instrument, computes acoustic metrics
// (RMS, peak, spectral centroid, partial ratios at C4 and A3), and checks that each
// instrument is within plausible bounds — detecting regressions in level, timbre, or
// silence.
//
// Also provides a baseline-comparison test (hidden: ./Tests "[.baseline]"):
//
//   TONEWERK_BASELINE_DIR=/path/to/baselines ./Builds/Tests "[.baseline]"
//
// On first run with an empty directory it writes one WAV per instrument and exits.
// On subsequent runs it loads those WAVs and checks RMS, peak and spectral centroid
// against the saved values within tolerances.
//
// WAV output (optional, for listening):
//   TONEWERK_ANALYSIS_WAV=/path/dir ./Builds/Tests "[.analysis]"

#include "helpers/test_helpers.h"

#include <Parameters.h>
#include <PluginProcessor.h>
#include <PresetManager.h>

#include <catch2/catch_test_macros.hpp>
#include <openpiano/PianoInstrument.h>
#include <openpiano/PianoControls.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
// ---------------------------------------------------------------------------
// Plugin helpers
// ---------------------------------------------------------------------------

void setParam (PluginProcessor& p, const char* id, float value)
{
    auto* param = dynamic_cast<juce::RangedAudioParameter*> (p.state().getParameter (id));
    REQUIRE (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

bool waitForInstrument (PluginProcessor& p, int blockSize, double seconds = 30.0)
{
    juce::AudioBuffer<float> buf (2, blockSize);
    juce::MidiBuffer none;
    const auto until = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    while (juce::Time::getMillisecondCounterHiRes() < until)
    {
        p.processBlock (buf, none);
        if (p.instrumentReady())
            return true;
        juce::Thread::sleep (5);
    }
    return false;
}

// ---------------------------------------------------------------------------
// Render helpers
// ---------------------------------------------------------------------------

// Renders `notes` simultaneously for `durationSeconds`, with note-off at noteOffSeconds.
// Returns the recorded stereo buffer (rate = 48000, block = 512).
juce::AudioBuffer<float> renderNotes (PluginProcessor& p,
                                      const std::vector<int>& notes,
                                      double durationSeconds,
                                      double noteOffSeconds,
                                      int velocity = 90)
{
    constexpr double rate = 48000.0;
    constexpr int block = 512;
    const int total = int (durationSeconds * rate);
    const int offAt = int (noteOffSeconds * rate);

    juce::AudioBuffer<float> out (2, total);
    out.clear();

    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        juce::MidiBuffer midi;
        if (pos == 0)
            for (const int note : notes)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) velocity), 0);
        if (pos <= offAt && pos + n > offAt)
            for (const int note : notes)
                midi.addEvent (juce::MidiMessage::noteOff (1, note), juce::jmax (0, offAt - pos));

        juce::AudioBuffer<float> chunk (out.getArrayOfWritePointers(), 2, pos, n);
        p.processBlock (chunk, midi);
    }
    return out;
}

// ---------------------------------------------------------------------------
// Acoustic metrics (pure arithmetic, no external libraries)
// ---------------------------------------------------------------------------

struct Metrics
{
    double rms  = 0.0; // overall RMS (both channels)
    double peak = 0.0; // overall peak
    double centroid = 0.0; // spectral centroid in Hz
    double decayPeak = 0.0; // peak in a 200 ms window 300 ms after note-off
};

// Magnitude spectrum via DFT on a Hann-windowed segment (nfft must be power-of-two for speed
// but we keep it simple with a direct O(N*K) pass over the frequency bins we care about).
// We only need magnitudes at a handful of spot frequencies, so we use Goertzel's algorithm.
static double goertzel (const float* data, int N, double freq, double sampleRate)
{
    const double omega = 2.0 * M_PI * freq / sampleRate;
    const double coeff = 2.0 * std::cos (omega);
    double s1 = 0.0, s2 = 0.0;
    // apply a Hann window
    for (int n = 0; n < N; ++n)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * M_PI * n / (N - 1));
        const double s0 = w * data[n] + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return std::sqrt (s1 * s1 + s2 * s2 - coeff * s1 * s2);
}

// Spectral centroid: weighted mean of frequency bins 20–8000 Hz using a DFT with
// a small number of log-spaced bins (sufficient for a coarse brightness measure).
static double spectralCentroid (const float* data, int N, double sampleRate)
{
    // 32 log-spaced bins from 50 to 8000 Hz
    constexpr int kBins = 32;
    double freqMin = 50.0, freqMax = 8000.0;
    double wSum = 0.0, fwSum = 0.0;
    for (int k = 0; k < kBins; ++k)
    {
        const double f = freqMin * std::pow (freqMax / freqMin, double (k) / (kBins - 1));
        const double mag = goertzel (data, N, f, sampleRate);
        wSum  += mag;
        fwSum += mag * f;
    }
    return wSum > 0.0 ? fwSum / wSum : 0.0;
}

Metrics computeMetrics (const juce::AudioBuffer<float>& buf, double sampleRate, double noteOffSeconds)
{
    const int total = buf.getNumSamples();
    Metrics m;

    // mix to mono for spectral work
    std::vector<float> mono (static_cast<size_t> (total));
    for (int i = 0; i < total; ++i)
        mono[static_cast<size_t> (i)] = 0.5f * (buf.getSample (0, i) + buf.getSample (1, i));

    // RMS and peak over full buffer
    double sumSq = 0.0;
    for (const float s : mono)
    {
        sumSq += double (s) * s;
        m.peak = std::max (m.peak, std::abs (double (s)));
    }
    m.rms = std::sqrt (sumSq / double (total));

    // spectral centroid over a 1-second window starting 100 ms after note-on
    const int centStart = int (0.1 * sampleRate);
    const int centLen   = std::min (int (sampleRate), total - centStart);
    if (centLen > 0)
        m.centroid = spectralCentroid (mono.data() + centStart, centLen, sampleRate);

    // decay peak: 200 ms window starting 300 ms after note-off
    const int decayStart = int ((noteOffSeconds + 0.3) * sampleRate);
    const int decayLen   = int (0.2 * sampleRate);
    if (decayStart + decayLen <= total)
    {
        for (int i = decayStart; i < decayStart + decayLen; ++i)
            m.decayPeak = std::max (m.decayPeak, std::abs (double (mono[static_cast<size_t> (i)])));
    }

    return m;
}

// ---------------------------------------------------------------------------
// WAV I/O for baseline comparison
// ---------------------------------------------------------------------------

static bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buf, double rate)
{
    file.deleteFile();
    auto stream = std::make_unique<juce::FileOutputStream> (file);
    if (!stream->openedOk())
        return false;
    juce::WavAudioFormat fmt;
    const auto opts = juce::AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (2).withBitsPerSample (24);
    std::unique_ptr<juce::OutputStream> base = std::move (stream);
    auto writer = fmt.createWriterFor (base, opts);
    if (!writer)
        return false;
    return writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
}

static juce::AudioBuffer<float> readWav (const juce::File& file)
{
    juce::WavAudioFormat fmt;
    std::unique_ptr<juce::AudioFormatReader> reader (fmt.createReaderFor (
        new juce::FileInputStream (file), true));
    if (!reader)
        return {};
    juce::AudioBuffer<float> buf (int (reader->numChannels), int (reader->lengthInSamples));
    reader->read (&buf, 0, buf.getNumSamples(), 0, true, true);
    return buf;
}

// ---------------------------------------------------------------------------
// Per-instrument tolerance table
// ---------------------------------------------------------------------------

struct Tolerance
{
    double rmsMin;      // must have at least this much energy
    double peakMax;     // must not clip / exceed this
    double centMin;     // spectral centroid lower bound (Hz)
    double centMax;     // spectral centroid upper bound (Hz)
    double decayMax;    // peak in the 200 ms window after the damper closes
};

// Returns plausible bounds for each instrument family.
// The centroid ranges are intentionally wide — they just detect total silence or pure DC.
static Tolerance toleranceFor (tw::engines::Family family, const juce::String& preset)
{
    using F = tw::engines::Family;
    if (family == F::Tines)
        return { 1e-3, 1.0, 100.0, 5000.0, 0.05 };
    if (family == F::Reeds)
        return { 1e-3, 1.0, 100.0, 5000.0, 0.05 };
    if (family == F::Hybrid)
    {
        // clavinet: very fast damper
        if (preset.containsIgnoreCase ("clavinet"))
            return { 1e-3, 1.0, 200.0, 8000.0, 0.02 };
        return { 1e-4, 1.0, 100.0, 5000.0, 0.10 };
    }
    // Modal, LA
    return { 1e-4, 1.0, 100.0, 5000.0, 0.10 };
}

} // namespace

// ---------------------------------------------------------------------------
// TEST: per-instrument acoustic bounds  [.analysis]
// ---------------------------------------------------------------------------

TEST_CASE ("Per-instrument acoustic bounds", "[.analysis]")
{
    constexpr double rate     = 48000.0;
    constexpr int    block    = 512;
    constexpr double duration = 4.5;  // total render length
    constexpr double noteOff  = 3.5;  // note-off timestamp

    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (rate, block);
    plugin.prepareToPlay (rate, block);
    setParam (plugin, tw::ids::humanize, 0.0f);
    setParam (plugin, tw::ids::reverbOn, 0.0f); // dry for analysis; reverb tested elsewhere

    const juce::String wavDir = juce::SystemStats::getEnvironmentVariable ("TONEWERK_ANALYSIS_WAV", {});

    const int count = int (tw::instruments().size());
    for (int i = 0; i < count; ++i)
    {
        const auto& inst = tw::instrument (i);
        DYNAMIC_SECTION (inst.preset)
        {
            setParam (plugin, tw::ids::instrument, float (i));
            REQUIRE (waitForInstrument (plugin, block));

            const auto buf = renderNotes (plugin, { 60 }, duration, noteOff);
            const auto m   = computeMetrics (buf, rate, noteOff);
            const auto tol = toleranceFor (inst.family, inst.preset);

            WARN (juce::String (inst.preset).paddedRight (' ', 20)
                  << "  rms=" << juce::String (m.rms, 5)
                  << "  peak=" << juce::String (m.peak, 4)
                  << "  centroid=" << juce::String (m.centroid, 0) << " Hz"
                  << "  decayPeak=" << juce::String (m.decayPeak, 5));

            CHECK (m.rms    >= tol.rmsMin);
            CHECK (m.peak   <= tol.peakMax);
            CHECK (std::isfinite (m.rms));
            CHECK (std::isfinite (m.peak));
            CHECK (m.centroid >= tol.centMin);
            CHECK (m.centroid <= tol.centMax);
            CHECK (m.decayPeak <= tol.decayMax);

            if (wavDir.isNotEmpty())
            {
                const auto dir  = juce::File::getCurrentWorkingDirectory().getChildFile (wavDir);
                dir.createDirectory();
                writeWav (dir.getChildFile (juce::String (inst.preset) + ".wav"), buf, rate);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// TEST: baseline regression comparison  [.baseline]
// ---------------------------------------------------------------------------

TEST_CASE ("Instrument render baseline comparison", "[.baseline]")
{
    const auto baselineDir = juce::SystemStats::getEnvironmentVariable ("TONEWERK_BASELINE_DIR", {});
    if (baselineDir.isEmpty())
        SKIP ("TONEWERK_BASELINE_DIR not set");

    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (baselineDir);
    dir.createDirectory();

    constexpr double rate     = 48000.0;
    constexpr int    block    = 512;
    constexpr double duration = 4.5;
    constexpr double noteOff  = 3.5;

    // Tolerances for regression: allow ±1.5 dB RMS shift, ±20% centroid shift.
    constexpr double kRmsToleranceDb   = 1.5;
    constexpr double kCentroidTolerance = 0.20; // fractional

    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (rate, block);
    plugin.prepareToPlay (rate, block);
    setParam (plugin, tw::ids::humanize, 0.0f);
    setParam (plugin, tw::ids::reverbOn, 0.0f);

    bool wroteAny = false;
    const int count = int (tw::instruments().size());
    for (int i = 0; i < count; ++i)
    {
        const auto& inst = tw::instrument (i);
        DYNAMIC_SECTION (inst.preset)
        {
            setParam (plugin, tw::ids::instrument, float (i));
            REQUIRE (waitForInstrument (plugin, block));

            const auto buf      = renderNotes (plugin, { 60 }, duration, noteOff);
            const auto current  = computeMetrics (buf, rate, noteOff);
            const juce::File wf = dir.getChildFile (juce::String (inst.preset) + ".wav");

            if (!wf.existsAsFile())
            {
                // first run: write baseline
                REQUIRE (writeWav (wf, buf, rate));
                WARN ("Wrote baseline: " << wf.getFullPathName());
                wroteAny = true;
                continue;
            }

            // compare against saved baseline
            const auto baseline = readWav (wf);
            REQUIRE (baseline.getNumSamples() > 0);
            const auto ref = computeMetrics (baseline, rate, noteOff);

            const double rmsDb = 20.0 * std::log10 (current.rms / std::max (ref.rms, 1e-12));
            const double centRatio = current.centroid / std::max (ref.centroid, 1.0);

            WARN (juce::String (inst.preset).paddedRight (' ', 20)
                  << "  ΔRMS=" << juce::String (rmsDb, 2) << " dB"
                  << "  centroid ratio=" << juce::String (centRatio, 3));

            CHECK (std::abs (rmsDb) <= kRmsToleranceDb);
            CHECK (centRatio >= 1.0 - kCentroidTolerance);
            CHECK (centRatio <= 1.0 + kCentroidTolerance);
            CHECK (std::isfinite (current.rms));
        }
    }

    if (wroteAny)
        WARN ("Baselines written to " << dir.getFullPathName() << " — re-run to compare.");
}

// ---------------------------------------------------------------------------
// OpenPiano adapter fidelity test (hidden: ./Tests "[.openpiano-compare]")
//
// Renders a single note through OpenPiano's PianoInstrument directly (the reference)
// and through ToneWerk's ModalEngine adapter, with identical controls and no MK8.
// Checks that the stereo output is sample-identical up to floating-point precision,
// confirming the adapter introduces no unintended processing.
//
// Run:  ./Builds/Tests "[.openpiano-compare]" -s
// ---------------------------------------------------------------------------
TEST_CASE ("OpenPiano adapter output matches direct PianoInstrument (stereo, dry)", "[.openpiano-compare]")
{
    constexpr double rate     = 48000.0;
    constexpr int    block    = 512;
    constexpr int    note     = 60;   // middle C
    constexpr int    velocity = 100;
    constexpr int    blocks   = 200;  // ~2.1 s

    // controls matching ToneWerk's concert-grand preset
    openpiano::PianoControls controls;
    controls.room          = 0.0f;
    controls.outputGain    = 1.0f;
    controls.dynamicsCurve = 0.8f;
    controls.hammerHardness = 1.0f;
    controls.damperStrength = 1.0f;
    controls.actionNoise   = 1.0f;
    controls.age           = 0.0f;

    // --- reference: direct PianoInstrument ---
    openpiano::PianoInstrument ref;
    ref.setControls (controls);
    ref.prepare (rate, block);
    ref.noteOn (note, velocity);

    // --- adapter: ModalEngine via createModalEngine ---
    tw::engines::Setup setup;
    setup.preset   = "concert-grand";
    setup.trimDb   = 0.0; // bypass trim so we compare raw engine output
    setup.quality  = tw::engines::Setup::Quality::High; // match OpenPiano's full settings
    std::string err;
    auto engine = tw::engines::createEngine (tw::engines::Family::Modal, setup, &err);
    REQUIRE (engine != nullptr);
    engine->prepare (rate);
    engine->noteOn (note, velocity);

    // buffers
    std::vector<float> refL (block), refR (block);
    std::vector<float> engL (block), engR (block);

    double maxDiff = 0.0, refPeak = 0.0;
    for (int b = 0; b < blocks; ++b)
    {
        // reference
        float* refCh[2] = { refL.data(), refR.data() };
        ref.process (refCh, 2, block);

        // adapter (stereo path)
        engine->processStereo (engL.data(), engR.data(), block);

        for (int i = 0; i < block; ++i)
        {
            maxDiff = std::max (maxDiff, std::abs (double (refL[i]) - double (engL[i])));
            maxDiff = std::max (maxDiff, std::abs (double (refR[i]) - double (engR[i])));
            refPeak = std::max (refPeak, std::abs (double (refL[i])));
            refPeak = std::max (refPeak, std::abs (double (refR[i])));
        }
    }

    const double diffDb = refPeak > 0.0 ? 20.0 * std::log10 (maxDiff / refPeak) : -120.0;
    WARN ("ref peak " << juce::String (20.0 * std::log10 (refPeak), 1) << " dBFS"
          << "  max diff " << juce::String (20.0 * std::log10 (std::max (maxDiff, 1e-12)), 1) << " dBFS"
          << "  diff/peak " << juce::String (diffDb, 1) << " dB");

    // sample-identical: diff should be below -120 dB relative to peak
    // (floating-point rounding only; any extra processing would show as audible diff)
    CHECK (diffDb < -120.0);
}
