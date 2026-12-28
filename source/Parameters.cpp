// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// SPDX-FileCopyrightText: 2026 jhordies
#include "Parameters.h"

#include <cmath>

namespace tw
{
using engines::Family;

const std::vector<Instrument>& instruments()
{
    // the Rhodes, the reed pianos (both physical models), the hybrid voices. The physical models keep the levels their
    // engines calibrate (the median of C3-C5 at velocity 100 on one target); the trims bring the hybrid voices to
    // them: at C4 velocity 100 the RMS of the first 200 ms was -25.3 (clavinet), -19.2 (Splendid), -25.1 (Salamander),
    // -18.0 dB (upright) against -21.3 ... -22.7 dB of the Rhodes (tests "[.levels]"). The Salamander gets 1 dB, not 3: its
    // sharp attacks put loud chords into the soft clip at +3 (0.013 % of the samples of chord4 v100, "[levels]")
    // The MK8 chain's drive, compressor and Envelope are fitted to the level of the engine it comes from, the Rhodes V8 Pro's
    // level plus 25.9 dB. fxLevelDb is how far each instrument plays from that (with its trim): the mean over A3 and C4 at
    // velocities 36-127, rms 0.20-0.47 s before the chain, against the plugin's renders of the same notes, minus 25.9 dB
    // (2026-11-24). Without it the Mark 8's A3 swept 2.0 octaves at velocity 127 against the plugin's 5.9.
    static const std::vector<Instrument> all {
        { Family::Tines, "mark1", "Rhodes Mark I", 0.0f, -1.2f },
        { Family::Tines, "mark2", "Rhodes Mark II", 0.0f, -1.3f },
        { Family::Tines, "mark5", "Rhodes Mark V", 0.0f, -1.0f },
        { Family::Tines, "mark7", "Rhodes Mark 7", 0.0f, -0.8f },
        { Family::Tines, "mark8", "Rhodes Mark 8", 0.0f, -6.9f },
        { Family::Tines, "sparkletop", "Rhodes Sparkle Top", 0.0f, -1.7f },
        { Family::Reeds, "wurli", "Wurlitzer 200A", 0.0f, -1.3f },
        { Family::Reeds, "pianet", "Hohner Pianet T", 0.0f, -0.7f },
        { Family::Hybrid, "clavinet", "Hohner Clavinet D6", 3.0f, -3.4f },
        { Family::Hybrid, "splendid_hybrid", "Splendid Grand Piano", -3.0f, -3.7f },
        { Family::Hybrid, "salamander",      "Salamander Grand Piano", 1.0f, -8.2f },
        { Family::Hybrid, "upright",         "Upright Piano KW",    -4.0f, -4.2f },
        // The modal piano, with its key levels evened out (engine/modal/src/piano/KeyLevels.h): at +4.3 dB the median of C3-C5
        // at velocity 100 is -23.0 dB (RMS of the first 200 ms), the sampled grands and the upright are at -20.8 ... -21.8 dB.
        // Two presets are quieter by design. fxLevelDb as above, measured against the other instruments' values.
        { Family::Modal,  "concert-grand",  "Concert Grand",       4.3f,  -4.2f },
        { Family::Modal,  "soft-felt",      "Soft Felt Grand",     4.3f,  -4.1f },
        { Family::Modal,  "bright-hammers", "Bright Hammers",      4.3f,  -7.2f },
        { Family::Modal,  "gentle-touch",   "Gentle Touch Grand",  4.3f,  -7.2f },
        { Family::Modal,  "quick-dampers",  "Quick Dampers",       4.3f,  -4.2f },
        // The LA piano: at +9.3 dB C4 at velocity 100 is at -21.5 dB (RMS of the first 200 ms), between the sampled grands.
        // fxLevelDb as above, measured against the other instruments' values.
        { Family::LA,     "la_piano",       "LA Piano",            9.3f,  -0.2f },
    };
    return all;
}

const Instrument& instrument (int index)
{
    const auto& all = instruments();
    return all[size_t (juce::jlimit (0, int (all.size()) - 1, index))];
}

int instrumentIndex (const juce::String& preset)
{
    const auto& all = instruments();
    for (size_t i = 0; i < all.size(); ++i)
        if (preset == all[i].preset)
            return int (i);
    return -1;
}

juce::StringArray instrumentNames()
{
    juce::StringArray names;
    for (const auto& i : instruments())
        names.add (i.name);
    return names;
}

juce::String instrumentId (int index) { return instrument (index).preset; }

namespace
{
    constexpr int kPolyphony[] = { 0, 64, 48, 32, 24, 16, 12, 8 };
}

const juce::StringArray& polyphonyChoices()
{
    static const juce::StringArray choices { "All", "64", "48", "32", "24", "16", "12", "8" };
    return choices;
}

int polyphonyVoices (int choice)
{
    return kPolyphony[juce::jlimit (0, int (std::size (kPolyphony)) - 1, choice)];
}

const juce::StringArray& qualityChoices()
{
    // Indices are frozen (saved in projects): 0=Low, 1=Medium, 2=High, 3=Economy, 4=Custom.
    static const juce::StringArray choices { "Low", "Medium", "High", "Economy", "Custom" };
    return choices;
}

engines::Setup::Quality qualityValue (int choice)
{
    if (choice == 0) return engines::Setup::Quality::Low;
    if (choice == 2) return engines::Setup::Quality::High;
    if (choice == 3) return engines::Setup::Quality::VeryLow;
    if (choice == 4) return engines::Setup::Quality::Custom;
    return engines::Setup::Quality::Medium;
}

const juce::StringArray& voicingIds (Family family)
{
    static const juce::StringArray tines { ids::hardness, ids::hammerMass, ids::strikePoint, ids::gauge, ids::pickupGap,
        ids::pickupOffset, ids::tonebarDetune, ids::damperRelease };
    static const juce::StringArray reeds { ids::hardness, ids::hammerMass, ids::strikePoint, ids::gauge, ids::pickupGap,
        ids::pickupOffset, ids::damperRelease };
    static const juce::StringArray hybrid { ids::hardness, ids::decay, ids::unison, ids::stretch };
    static const juce::StringArray modal  { ids::modalHammer, ids::modalDynamics, ids::modalDamper, ids::modalAge, ids::modalRoom, ids::modalAction };
    return family == Family::Tines ? tines : family == Family::Reeds ? reeds
         : family == Family::Modal  ? modal : hybrid;
}

const juce::StringArray& allVoicingIds()
{
    static const juce::StringArray all { ids::hardness, ids::decay, ids::unison, ids::stretch, ids::hammerMass, ids::strikePoint,
        ids::gauge, ids::pickupGap, ids::pickupOffset, ids::tonebarDetune, ids::damperRelease,
        ids::modalHammer, ids::modalDynamics, ids::modalDamper, ids::modalAge, ids::modalRoom,
        ids::modalAction  };
    return all;
}

juce::String voicingLabel (const juce::String& id, Family family)
{
    if (id == ids::hardness) return "Hardness";
    if (id == ids::decay) return "Decay";
    if (id == ids::unison) return "Unison";
    if (id == ids::stretch) return "Stretch";
    if (id == ids::hammerMass) return "Mass";
    if (id == ids::strikePoint) return "Strike Point";
    if (id == ids::gauge) return family == Family::Reeds ? "Reed Gauge" : "Tine Gauge";
    if (id == ids::pickupGap) return "Pickup Gap";
    if (id == ids::pickupOffset) return "Pickup Offset";
    if (id == ids::tonebarDetune) return "Tonebar";
    if (id == ids::damperRelease) return "Damper";
    if (id == ids::modalHammer)   return "Hammer";
    if (id == ids::modalDynamics) return "Dynamics";
    if (id == ids::modalDamper)   return "Damper";
    if (id == ids::modalAge)      return "Age";
    if (id == ids::modalRoom)     return "Room";
    if (id == ids::modalAction)   return "Action";
    return id;
}

juce::String parameterHelp (const juce::String& id, Family family)
{
    const bool tines = family == Family::Tines, hybrid = family == Family::Hybrid, la = family == Family::LA;
    struct Help
    {
        const char* id;
        const char* text;
    };
    const Help help[] = {
        { ids::instrument, "The instrument. A switch builds it in the background; the previous one fades out." },
        { ids::volume, "Output level after the effects. A limiter and a soft clip follow: watch the meter." },
        { ids::humanize, "Strike variation: every note-on's velocity scatters a little, so no two strikes are the same." },
        { ids::velocityCurve, "Bends the velocity: positive values make a light touch play louder, negative ones softer." },
        { ids::polyphony, "The most keys that sound at once, for slower computers. Over the limit the quietest voice fades out." },
        { ids::quality, "Physical accuracy of the modal piano: higher settings add more string modes and board coupling, at higher CPU cost." },
        { ids::customBoardFTop,    "Top frequency of the soundboard modes for the Custom quality profile (Hz)." },
        { ids::customStringFMax,   "Top frequency of the string partials for the Custom quality profile (Hz)." },
        { ids::customHorizontal,   "Enable horizontal string polarisation in the Custom quality profile." },
        { ids::customLongitudinal, "Enable longitudinal string modes in the Custom quality profile." },
        { ids::customDuplex,       "Enable duplex scaling (aliquot strings) in the Custom quality profile." },
        { ids::customOversampling, "String oversampling factor for the Custom quality profile (integer)." },
        { ids::customFarEnd,       "Far-end string coupling strength for the Custom quality profile (0 – 1)." },
        { ids::transpose, "Shifts the keys by semitones." },
        { ids::tune, "The pitch of the whole instrument in cents, to a band's or a recording's reference." },
        { ids::hardness, la ? "How far the filters open: +100 % is one octave brighter, attack and body alike."
                       : hybrid ? "Hammer hardness: the timbre of a harder or softer strike (32 velocity steps per 100 %)."
                                : "Hardness of the hammer tip or felt: +100 % halves the contact time, a brighter attack." },
        { ids::hammerMass, "Hammer weight (the Pianet: how firmly the pad sticks): heavier strikes longer and darker." },
        { ids::strikePoint, tines ? "Where the hammer meets the tine: changes which overtones the strike excites."
                                  : "Where the hammer or pad meets the reed: changes which overtones the strike excites." },
        { ids::gauge, tines ? "Tine diameter (the tine is re-tuned): thicker rings longer and purer."
                            : "Reed thickness (the reed is re-tuned): thicker rings longer and purer." },
        { ids::pickupGap, "Width of the pickup's field: narrower is brighter with more bite, wider is softer." },
        { ids::pickupOffset, "Moves the pickup off the rest position (the bark): more offset, more even overtones. CC1 moves it live." },
        { ids::tonebarDetune, "Tuning of the tonebar against the tine, in cents." },
        { ids::damperRelease, "How long a note rings on after the key is released." },
        { ids::modalHammer,   "Hammer hardness of the piano felt: brighter and harder above 0, softer below. Offsets the preset." },
        { ids::modalDynamics, "Velocity-to-speed curve: positive makes a light touch play softer, negative louder. Offsets the preset; result is clamped above zero." },
        { ids::modalDamper,   "How quickly released notes are damped: higher rises faster, lower hangs longer. Offsets the preset." },
        { ids::modalAge,      "Piano wear: 0 is a new instrument, 100 is old with drift, inharmonicity and mechanical noise." },
        { ids::modalRoom,     "Early reflections of the room around the piano (0 = dry, 100 = full room). Added on top of the preset." },
        { ids::modalAction,   "Offset from the preset's key, hammer and damper mechanical noises: 0 = preset default, −100 = silent, +100 = exaggerated. Physically modelled resonances, not noise." },
        { ids::decay, la ? "Decay time of the synthesised body: +100 % doubles it." : "Decay time of every mode: +100 % doubles it." },
        { ids::unison, la ? "Detuning of the two oscillators of the body: more beating and shimmer."
                         : "Spread of the strings of one note: more beating and shimmer." },
        { ids::stretch, "Stretch tuning about C4, in cents per octave." },
        { ids::fxOn, "The whole MK8 effect chain on or off (the reverb has its own switch)." },
        { ids::fxDrive, "Preamp drive: diode saturation, from clean to growl." },
        { ids::fxEnvelope, "Touch wah: the harder you play, the further up the mid band moves (no effect at Mid 0 dB)." },
        { ids::fxVolume, "Preamp level into the effects that follow." },
        { ids::fxBass, "Bass shelf, -15 to +15 dB." },
        { ids::fxMid, "Mid band, -15 to +15 dB, at the frequency of Mid Freq." },
        { ids::fxMidFreq, "Centre frequency of the mid band." },
        { ids::fxTreble, "Treble shelf, -15 to +15 dB." },
        { ids::panOn, "Vari-Pan on or off: moves the sound between left and right (a tremolo on a mono output)." },
        { ids::panWave, "Shape of the Vari-Pan's movement." },
        { ids::panRate, "Speed of the Vari-Pan." },
        { ids::panDepth, "How far the Vari-Pan moves the sound to the sides." },
        { ids::compOn, "Compressor on or off." },
        { ids::compAmount, "How strongly the compressor evens out loud and soft strikes." },
        { ids::compMakeup, "Gain after the compressor, to make up for the level it takes away." },
        { ids::chorusOn, "Chorus on or off." },
        { ids::chorusRate, "Speed of the chorus." },
        { ids::chorusDepth, "Depth of the chorus: how far its delay moves, in milliseconds." },
        { ids::phaserOn, "Phaser on or off." },
        { ids::phaserRate, "Speed of the phaser's sweep." },
        { ids::phaserDepth, "Depth of the phaser's sweep." },
        { ids::delayOn, "Delay on or off." },
        { ids::delayTime, "Time between the echoes." },
        { ids::delayFeedback, "How much of each echo feeds the next: more feedback, more repeats." },
        { ids::delayMix, "Level of the echoes against the direct sound." },
        { ids::delayPingPong, "The echoes alternate between left and right." },
        { ids::reverbOn, "Reverb on or off, independent of the FX switch." },
        { ids::reverbMix, "Level of the reverb against the direct sound." },
        { ids::reverbSize, "Size of the room." },
        { ids::reverbDecay, "Reverberation time (RT60), 0.3 to 10 s." },
        { ids::reverbDamping, "How fast the high frequencies die away in the room." },
        { ids::reverbPredelay, "Time before the reverb sets in: keeps the attack clear." },
        { ids::reverbWidth, "Stereo width of the reverb." },
    };
    for (const auto& h : help)
        if (id == h.id)
            return juce::String::fromUTF8 (h.text);
    return {};
}

namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
    using juce::AudioParameterBool;
    using juce::AudioParameterChoice;
    using juce::AudioParameterFloat;
    using juce::NormalisableRange;
    using juce::ParameterID;

    constexpr int kVersion = 1;

    std::unique_ptr<AudioParameterFloat> number (const char* id, const char* name, NormalisableRange<float> range,
        float def, const char* unit, int decimals = 1)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, kVersion }, name, range, def,
            juce::AudioParameterFloatAttributes()
                .withLabel (unit)
                .withStringFromValueFunction ([decimals, unit] (float v, int) {
                    if (std::abs (v) < 0.5f * std::pow (10.0f, float (-decimals)))
                        v = 0.0f; // no "-0.00" from the rounding of a range around zero
                    return juce::String (v, decimals) + (*unit ? juce::String (" ") + unit : juce::String());
                }));
    }

    NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }

    std::unique_ptr<AudioParameterBool> toggle (const char* id, const char* name, bool def)
    {
        return std::make_unique<AudioParameterBool> (ParameterID { id, kVersion }, name, def);
    }
} // namespace

Layout createParameterLayout()
{
    // the effect values the MK8 section of the earlier engine's presets carried (they stay the defaults of saved projects)
    struct
    {
        float fxVolume = 53, fxDrive = 25, fxEnvelope = 0, fxBass = 3, fxMid = -3, fxMidFreq = 500, fxTreble = 3;
        float fxPanOn = 1, fxPanWave = 3, fxPanRate = 1, fxPanDepth = 50;
        float fxCompOn = 1, fxCompAmount = 40, fxCompMakeup = 4;
        float fxChorusOn = 0, fxChorusRate = 2, fxChorusDepth = 1;
        float fxPhaserOn = 0, fxPhaserRate = 1, fxPhaserDepth = 40;
        float fxDelayOn = 1, fxDelayTime = 0.25f, fxDelayFeedback = 25, fxDelayMix = 25, fxDelayPingPong = 1;
    } const d;
    Layout layout;

    auto inst = std::make_unique<juce::AudioProcessorParameterGroup> ("inst", "Instrument", "|");
    inst->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::instrument, kVersion }, "Instrument",
        instrumentNames(), 0));
    inst->addChild (number (ids::volume, "Volume", { -48.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    inst->addChild (number (ids::hardness, "Hardness", { -200.0f, 200.0f, 1.0f }, 0.0f, "%", 0));
    inst->addChild (number (ids::decay, "Decay", { -90.0f, 300.0f, 1.0f }, 0.0f, "%", 0));
    inst->addChild (number (ids::unison, "Unison", { -100.0f, 200.0f, 1.0f }, 0.0f, "%", 0));
    inst->addChild (number (ids::stretch, "Stretch", { -20.0f, 20.0f, 0.1f }, 0.0f, "ct/oct"));
    inst->addChild (number (ids::humanize, "Humanize", { 0.0f, 100.0f, 1.0f }, 50.0f, "%", 0));
    layout.add (std::move (inst));

    auto fx = std::make_unique<juce::AudioProcessorParameterGroup> ("fx", "Effects", "|");
    fx->addChild (toggle (ids::fxOn, "FX On", false));
    fx->addChild (number (ids::fxVolume, "Preamp Level", { 0.0f, 100.0f, 0.1f }, d.fxVolume, "%", 0));
    fx->addChild (number (ids::fxDrive, "Drive", { 0.0f, 100.0f, 0.1f }, d.fxDrive, "%", 0));
    fx->addChild (number (ids::fxEnvelope, "Envelope", { 0.0f, 100.0f, 0.1f }, d.fxEnvelope, "%", 0));
    fx->addChild (number (ids::fxBass, "Bass", { -15.0f, 15.0f, 0.1f }, d.fxBass, "dB"));
    fx->addChild (number (ids::fxMid, "Mid", { -15.0f, 15.0f, 0.1f }, d.fxMid, "dB"));
    fx->addChild (number (ids::fxMidFreq, "Mid Freq", skewed (100.0f, 2000.0f, 450.0f), d.fxMidFreq, "Hz", 0));
    fx->addChild (number (ids::fxTreble, "Treble", { -15.0f, 15.0f, 0.1f }, d.fxTreble, "dB"));
    fx->addChild (toggle (ids::panOn, "Vari-Pan On", d.fxPanOn > 0.5f));
    fx->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::panWave, kVersion }, "Vari-Pan Wave",
        juce::StringArray { "Square", "Ramp", "Triangle", "Sine" }, juce::jlimit (0, 3, int (d.fxPanWave + 0.5f))));
    fx->addChild (number (ids::panRate, "Vari-Pan Rate", skewed (0.1f, 20.0f, 2.0f), d.fxPanRate, "Hz", 2));
    fx->addChild (number (ids::panDepth, "Vari-Pan Depth", { 0.0f, 100.0f, 0.1f }, d.fxPanDepth, "%", 0));
    fx->addChild (toggle (ids::compOn, "Compressor On", d.fxCompOn > 0.5f));
    fx->addChild (number (ids::compAmount, "Compressor Amount", { 0.0f, 100.0f, 0.1f }, d.fxCompAmount, "%", 0));
    fx->addChild (number (ids::compMakeup, "Compressor Makeup", { 0.0f, 20.0f, 0.1f }, d.fxCompMakeup, "dB"));
    fx->addChild (toggle (ids::chorusOn, "Chorus On", d.fxChorusOn > 0.5f));
    fx->addChild (number (ids::chorusRate, "Chorus Rate", skewed (0.2f, 20.0f, 2.0f), d.fxChorusRate, "Hz", 2));
    fx->addChild (number (ids::chorusDepth, "Chorus Depth", { 0.0f, 10.0f, 0.01f }, d.fxChorusDepth, "ms", 2));
    fx->addChild (toggle (ids::phaserOn, "Phaser On", d.fxPhaserOn > 0.5f));
    fx->addChild (number (ids::phaserRate, "Phaser Rate", skewed (0.1f, 10.0f, 1.0f), d.fxPhaserRate, "Hz", 2));
    fx->addChild (number (ids::phaserDepth, "Phaser Depth", { 0.0f, 100.0f, 0.1f }, d.fxPhaserDepth, "%", 0));
    fx->addChild (toggle (ids::delayOn, "Delay On", d.fxDelayOn > 0.5f));
    fx->addChild (number (ids::delayTime, "Delay Time", skewed (0.01f, 4.0f, 0.5f), juce::jmax (0.01f, d.fxDelayTime), "s", 2));
    fx->addChild (number (ids::delayFeedback, "Delay Feedback", { 0.0f, 100.0f, 0.1f }, d.fxDelayFeedback, "%", 0));
    fx->addChild (number (ids::delayMix, "Delay Mix", { 0.0f, 100.0f, 0.1f }, d.fxDelayMix, "%", 0));
    fx->addChild (toggle (ids::delayPingPong, "Delay Ping-Pong", d.fxDelayPingPong > 0.5f));
    layout.add (std::move (fx));

    auto reverb = std::make_unique<juce::AudioProcessorParameterGroup> ("reverb", "Reverb", "|");
    reverb->addChild (toggle (ids::reverbOn, "Reverb On", false));
    reverb->addChild (number (ids::reverbMix, "Reverb Mix", { 0.0f, 100.0f, 0.1f }, 25.0f, "%", 0));
    reverb->addChild (number (ids::reverbSize, "Reverb Size", { 0.0f, 100.0f, 0.1f }, 50.0f, "%", 0));
    reverb->addChild (number (ids::reverbDecay, "Reverb Decay", skewed (0.3f, 10.0f, 2.0f), 2.0f, "s", 2));
    reverb->addChild (number (ids::reverbDamping, "Reverb Damping", { 0.0f, 100.0f, 0.1f }, 50.0f, "%", 0));
    reverb->addChild (number (ids::reverbPredelay, "Reverb Pre-Delay", { 0.0f, 200.0f, 0.1f }, 20.0f, "ms", 0));
    reverb->addChild (number (ids::reverbWidth, "Reverb Width", { 0.0f, 100.0f, 0.1f }, 100.0f, "%", 0));
    layout.add (std::move (reverb));

    // the technician's controls of the physical models (Rhodes, reed pianos); last, so the earlier parameters keep their places.
    // A heavier hammer and a thinner tine or reed stop at +100 % and -30 %: further, with a hard hammer, the contact of the
    // models runs away (engine/adapters)
    auto model = std::make_unique<juce::AudioProcessorParameterGroup> ("model", "Voicing", "|");
    model->addChild (number (ids::hammerMass, "Hammer Mass", { -80.0f, 100.0f, 1.0f }, 0.0f, "%", 0));
    model->addChild (number (ids::strikePoint, "Strike Point", { -50.0f, 100.0f, 1.0f }, 0.0f, "%", 0));
    model->addChild (number (ids::gauge, "Tine/Reed Gauge", { -30.0f, 100.0f, 1.0f }, 0.0f, "%", 0));
    model->addChild (number (ids::pickupGap, "Pickup Gap", { -80.0f, 300.0f, 1.0f }, 0.0f, "%", 0));
    model->addChild (number (ids::pickupOffset, "Pickup Offset", { -1.0f, 1.0f, 0.01f }, 0.0f, "", 2));
    model->addChild (number (ids::tonebarDetune, "Tonebar Detune", { -50.0f, 50.0f, 0.1f }, 0.0f, "ct"));
    model->addChild (number (ids::damperRelease, "Damper Release", { -90.0f, 300.0f, 1.0f }, 0.0f, "%", 0));
    // Modal piano (OpenPiano) voicing — offsets from the preset; all 0 = preset as calibrated
    model->addChild (number (ids::modalHammer,   "Hammer",   { -100.0f, 200.0f, 1.0f },  0.0f, "%", 0));
    model->addChild (number (ids::modalDynamics, "Dynamics", { -100.0f, 100.0f, 1.0f },  0.0f, "%", 0));
    model->addChild (number (ids::modalDamper,   "Damper",   { -90.0f,  200.0f, 1.0f },  0.0f, "%", 0));
    model->addChild (number (ids::modalAge,      "Age",      {    0.0f, 100.0f,  1.0f },   0.0f, "", 0));
    model->addChild (number (ids::modalRoom,     "Room",     {    0.0f, 100.0f,  1.0f },   0.0f, "", 0));
    model->addChild (number (ids::modalAction,   "Action",   { -100.0f, 100.0f,  1.0f },   0.0f, "%", 0));
    layout.add (std::move (model));

    // the polyphony limit and quality (engine settings: a change rebuilds the instrument); last, after the voicing
    auto engine = std::make_unique<juce::AudioProcessorParameterGroup> ("engine", "Engine", "|");
    engine->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::polyphony, kVersion }, "Polyphony",
        polyphonyChoices(), 0));
    engine->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::quality, kVersion }, "Quality",
        qualityChoices(), 1)); // default: Medium
    // custom quality parameters — only used when quality == Custom; excluded from presets
    engine->addChild (number (ids::customBoardFTop,    "Board Ceiling",   { 500.0f,  5000.0f, 100.0f }, 3000.0f, " Hz", 0));
    engine->addChild (number (ids::customStringFMax,   "String Ceiling",  { 1000.0f, 16000.0f, 500.0f }, 8000.0f, " Hz", 0));
    engine->addChild (std::make_unique<AudioParameterBool> (ParameterID { ids::customHorizontal,   kVersion }, "Horizontal",   true));
    engine->addChild (std::make_unique<AudioParameterBool> (ParameterID { ids::customLongitudinal, kVersion }, "Longitudinal", true));
    engine->addChild (std::make_unique<AudioParameterBool> (ParameterID { ids::customDuplex,       kVersion }, "Duplex",       true));
    engine->addChild (number (ids::customOversampling, "Oversampling",    { 1.0f, 8.0f, 1.0f }, 8.0f, "×", 0));
    engine->addChild (number (ids::customFarEnd,       "Far End",         { 0.0f, 1.0f, 0.1f }, 1.0f, "", 1));
    layout.add (std::move (engine));

    // how the instrument answers the player: the velocity curve, transpose, tune (presets store them like every parameter)
    auto player = std::make_unique<juce::AudioProcessorParameterGroup> ("player", "Player", "|");
    player->addChild (number (ids::velocityCurve, "Velocity Curve", { -100.0f, 100.0f, 1.0f }, 0.0f, "%", 0));
    player->addChild (number (ids::transpose, "Transpose", { -12.0f, 12.0f, 1.0f }, 0.0f, "st", 0));
    player->addChild (number (ids::tune, "Tune", { -100.0f, 100.0f, 0.1f }, 0.0f, "ct", 1));
    layout.add (std::move (player));

    return layout;
}

const juce::StringArray& allParameterIds()
{
    static const juce::StringArray all {
        ids::instrument, ids::volume, ids::hardness, ids::decay, ids::unison, ids::stretch,
        ids::fxOn, ids::fxVolume, ids::fxDrive, ids::fxEnvelope, ids::fxBass, ids::fxMid, ids::fxMidFreq, ids::fxTreble,
        ids::panOn, ids::panWave, ids::panRate, ids::panDepth, ids::compOn, ids::compAmount, ids::compMakeup,
        ids::chorusOn, ids::chorusRate, ids::chorusDepth, ids::phaserOn, ids::phaserRate, ids::phaserDepth,
        ids::delayOn, ids::delayTime, ids::delayFeedback, ids::delayMix, ids::delayPingPong,
        ids::reverbOn, ids::reverbMix, ids::reverbSize, ids::reverbDecay, ids::reverbDamping, ids::reverbPredelay, ids::reverbWidth,
        ids::humanize,
        ids::hammerMass, ids::strikePoint, ids::gauge, ids::pickupGap, ids::pickupOffset, ids::tonebarDetune, ids::damperRelease,
        ids::polyphony,
        ids::velocityCurve, ids::transpose, ids::tune,
        // new parameters added by the modal piano — must stay at the end (saved in projects and presets)
        ids::quality,
        ids::customBoardFTop, ids::customStringFMax, ids::customHorizontal,
        ids::customLongitudinal, ids::customDuplex, ids::customOversampling, ids::customFarEnd,
        ids::modalHammer, ids::modalDynamics, ids::modalDamper, ids::modalAge, ids::modalRoom, ids::modalAction
    };
    return all;
}
} // namespace tw
