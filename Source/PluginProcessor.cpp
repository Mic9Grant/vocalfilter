// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — audio processor implementation
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace vf;

static const char* kKeyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

juce::String VocalFilterProcessor::formatKnob (const cat::Knob& k, float v)
{
    const juce::String u (k.unit);
    auto pick = [v] (std::initializer_list<const char*> names) { const int i = juce::jlimit (0, (int) names.size() - 1, (int) std::lround (v)); return juce::String (*(names.begin() + i)); };
    if (u == "Hz")  return std::fabs (v) >= 1000.0f ? juce::String (v / 1000.0f, std::fabs (v) >= 10000.0f ? 1 : 2) + " kHz" : juce::String (v, std::fabs (v) < 10.0f ? 2 : 0) + " Hz";
    if (u == "ms")  return juce::String (v, std::fabs (v) < 10.0f ? 1 : 0) + " ms";
    if (u == "s")   return juce::String (v, 2) + " s";
    if (u == "%")   return juce::String (juce::roundToInt (v)) + "%";
    if (u == "dB")  return juce::String (v, 1) + " dB";
    if (u == "st")  return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " st";
    if (u == "ct")  return juce::String (juce::roundToInt (v)) + " ct";
    if (u == "x")   return juce::String (v, 2) + "x";
    if (u == "oct") return juce::String (v, 1) + " oct";
    if (u == "deg") return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0");
    if (u == "bars") return juce::String (juce::roundToInt (v)) + (juce::roundToInt (v) == 1 ? " bar" : " bars");
    if (u == "sw")  return v > 0.5f ? "On" : "Off";
    if (u == "lr")  return v > 0.5f ? "Right" : "Left";
    if (u == "div") return pick ({ "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" });
    if (u == "vow") return pick ({ "A", "E", "I", "O", "U" });
    if (u == "lcr") return pick ({ "Left", "Center", "Right" });
    if (u == "mains") return pick ({ "50 Hz", "60 Hz" });
    if (u == "car") return pick ({ "Saw", "Pulse", "Noise", "Sidechain" });
    if (u == "ins") return pick ({ "Cello", "Flute", "Trumpet" });
    if (u == "con") return pick ({ "Neve", "API", "SSL" });
    if (u == "ips") return pick ({ "7.5 ips", "15 ips", "30 ips" });
    if (u == "pvm") return pick ({ "Robot", "Whisper", "Alien", "Transpose" });
    if (u == "chd") return pick ({ "Unison", "Major", "Minor", "Fifths" });
    if (u == "rch") return pick ({ "Scale", "Triad", "Power", "Root" });
    if (u == "mtg") return pick ({ "Sidechain", "Noise", "Drone" });
    if (u == "note") { const int n = (int) std::lround (v); return juce::String (kKeyNames[(n % 12 + 12) % 12]) + juce::String (n / 12); } // FL: C5 = 60
    if (u == "#")   return juce::String (juce::roundToInt (v));
    return juce::String (v, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout VocalFilterProcessor::createLayout (VocalFilterProcessor* self)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    using namespace juce;
    auto dbAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; }).withLabel ("dB");
    auto pctAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; });
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Global Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f, pctAttr));
    StringArray keys; for (auto* k : kKeyNames) keys.add (k);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", keys, 0));
    StringArray scales; for (int i = 0; i < Scales::kNum; ++i) scales.add (Scales::name (i));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scales, 1));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "seed", 1 }, "Seed", 1, 9999, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "order", 1 }, "Chain Order", StringArray { "Standard", "Space First" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "limiter", 1 }, "Safety Limiter", false));

    for (int m = 0; m < cat::kNumModules; ++m)
    {
        const auto& mi = cat::kModules[m];
        const String title (CharPointer_UTF8 (mi.title));
        auto group = std::make_unique<AudioProcessorParameterGroup> ("m" + String (m), title, " | ");
        group->addChild (std::make_unique<AudioParameterBool> (ParameterID { pid (m, "on"), 1 }, String (mi.code) + " On", false));
        StringArray types; for (int t = 0; t < mi.numTypes; ++t) types.add (String (CharPointer_UTF8 (mi.types[t].name)));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { pid (m, "type"), 1 }, String (mi.code) + " Type", types, 0));
        const char* names[3] = { "a", "b", "c" };
        for (int k = 0; k < 3; ++k)
        {
            auto attr = AudioParameterFloatAttributes().withStringFromValueFunction ([self, m, k] (float v, int)
            {
                const int t = self != nullptr ? self->moduleType (m) : 0;
                const auto& kn = cat::kModules[m].types[t].k[k];
                if (! kn.used) return String ("-");
                return formatKnob (kn, knobToReal (kn, v));
            });
            const float def = realToKnob (mi.types[0].k[k], mi.types[0].k[k].def);
            group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (m, names[k]), 1 }, String (mi.code) + " Knob " + String::charToString ((juce_wchar) ('A' + k)),
                                                                     NormalisableRange<float> (0.0f, 1.0f), def, attr));
        }
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (m, "mix"), 1 }, String (mi.code) + " Mix", NormalisableRange<float> (0.0f, 1.0f), mi.defMix, pctAttr));
        layout.add (std::move (group));
    }
    return layout;
}

VocalFilterProcessor::VocalFilterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "VocalFilter", createLayout (this))
{
    for (int m = 0; m < 15; ++m)
    {
        onP[m] = apvts.getRawParameterValue (pid (m, "on"));
        typeP[m] = apvts.getRawParameterValue (pid (m, "type"));
        knobP[m][0] = apvts.getRawParameterValue (pid (m, "a"));
        knobP[m][1] = apvts.getRawParameterValue (pid (m, "b"));
        knobP[m][2] = apvts.getRawParameterValue (pid (m, "c"));
        mixP[m] = apvts.getRawParameterValue (pid (m, "mix"));
    }
    inP = apvts.getRawParameterValue ("input"); outP = apvts.getRawParameterValue ("output"); gmixP = apvts.getRawParameterValue ("mix");
    keyP = apvts.getRawParameterValue ("key"); scaleP = apvts.getRawParameterValue ("scale"); seedP = apvts.getRawParameterValue ("seed");
    orderP = apvts.getRawParameterValue ("order"); limP = apvts.getRawParameterValue ("limiter");
    midiIn.reserve (1024);
    startTimerHz (5);
}

VocalFilterProcessor::~VocalFilterProcessor() { stopTimer(); }

int VocalFilterProcessor::moduleType (int m) const
{
    if (m < 0 || m >= 15 || typeP[m] == nullptr) return 0;
    return juce::jlimit (0, cat::kModules[m].numTypes - 1, (int) std::lround (typeP[m]->load()));
}

bool VocalFilterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != out) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

bool VocalFilterProcessor::hasSidechain() const
{
    auto* b = getBus (true, 1);
    return b != nullptr && b->isEnabled() && b->getNumberOfChannels() > 0;
}

void VocalFilterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSr = sampleRate;
    readParams();
    engine.prepare (sampleRate, samplesPerBlock);
    monoScratch.setSize (2, std::max (samplesPerBlock, 16));
    midiScratch.ensureSize (8192);
    irBuiltSr = 0;                               // force an IR rebuild at the new rate
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr && juce::MessageManager::getInstance()->isThisTheMessageThread()) rebuildIrNow();
}

void VocalFilterProcessor::readParams()
{
    auto& g = engine.globals;
    g.inDb = inP->load(); g.outDb = outP->load(); g.globalMix = gmixP->load();
    g.key = (int) std::lround (keyP->load()); g.scale = (int) std::lround (scaleP->load());
    g.seed = (uint64_t) std::lround (seedP->load());
    g.spaceFirst = orderP->load() > 0.5f; g.limiter = limP->load() > 0.5f;
    for (int m = 0; m < 15; ++m)
    {
        auto& p = engine.params[m];
        p.on = onP[m]->load() > 0.5f; p.type = moduleType (m);
        for (int k = 0; k < 3; ++k) p.knob[k] = knobP[m][k]->load();
        p.mix = mixP[m]->load();
    }
}

void VocalFilterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    readParams();
    if (engine.globals.seed != lastSeed) { lastSeed = engine.globals.seed; }

    vf::Transport tr;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) tr.bpm = *b;
            if (auto p = pos->getPpqPosition()) tr.ppq = *p;
            tr.playing = pos->getIsPlaying();
        }
    bpmSeen.store (tr.bpm);

    midiIn.clear();
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (midiIn.size() < midiIn.capacity() && (msg.isNoteOnOrOff() || msg.isController()))
        {
            const auto* raw = msg.getRawData();
            midiIn.push_back ({ meta.samplePosition, raw[0], msg.getRawDataSize() > 1 ? raw[1] : (uint8_t) 0, msg.getRawDataSize() > 2 ? raw[2] : (uint8_t) 0 });
        }
    }
    midi.clear();
    midiOut.clear();

    auto main = getBusBuffer (buffer, false, 0);
    const int chans = main.getNumChannels();
    if (chans == 0 || n == 0) return;
    float* L = main.getWritePointer (0);
    float* R;
    if (chans > 1) R = main.getWritePointer (1);
    else
    {
        if (monoScratch.getNumSamples() < n) monoScratch.setSize (2, n, false, false, true);
        R = monoScratch.getWritePointer (0);
        std::memcpy (R, L, sizeof (float) * (size_t) n);
    }
    const float* scL = nullptr; const float* scR = nullptr;
    if (hasSidechain())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0) { scL = sc.getReadPointer (0); scR = sc.getReadPointer (juce::jmin (1, sc.getNumChannels() - 1)); }
    }
    engine.process (L, R, n, scL, scR, tr, midiIn.data(), (int) midiIn.size(), &midiOut);
    if (chans == 1) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i]);
    // build MIDI out in a pre-sized buffer, then swap it in (no allocation on the audio thread)
    midiScratch.clear();
    for (int i = 0; i < midiOut.count; ++i)
    {
        const auto& e = midiOut.ev[i];
        const uint8_t bytes[3] = { e.b0, e.b1, e.b2 };
        midiScratch.addEvent (bytes, 3, juce::jlimit (0, n - 1, e.offset));
    }
    midi.swapWith (midiScratch);
}

// ---------------------------------------------------------------- presets
void VocalFilterProcessor::resetModuleToDefaults (int m, int type)
{
    const auto& ty = cat::kModules[m].types[juce::jlimit (0, cat::kModules[m].numTypes - 1, type)];
    if (auto* p = apvts.getParameter (pid (m, "type"))) p->setValueNotifyingHost (p->convertTo0to1 ((float) type));
    const char* names[3] = { "a", "b", "c" };
    for (int k = 0; k < 3; ++k)
        if (auto* p = apvts.getParameter (pid (m, names[k]))) p->setValueNotifyingHost (realToKnob (ty.k[k], ty.k[k].def));
}

void VocalFilterProcessor::applyPreset (int index)
{
    auto set = [this] (const juce::String& id, float plain) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (plain)); };
    for (int m = 0; m < 15; ++m) set (pid (m, "on"), 0.0f);
    set ("order", 0.0f); set ("limiter", 0.0f);
    if (index < 0 || index >= cat::kNumPresets) { presetIndex = -1; presetName = "Init"; return; }
    const auto& pr = cat::kPresets[index];
    for (int s = 0; s < pr.numSlots; ++s)
    {
        const auto& sl = pr.slots[s];
        set (pid (sl.module, "type"), (float) sl.type);
        set (pid (sl.module, "a"), sl.a); set (pid (sl.module, "b"), sl.b); set (pid (sl.module, "c"), sl.c);
        set (pid (sl.module, "mix"), sl.mix);
        set (pid (sl.module, "on"), 1.0f);
    }
    set ("order", pr.spaceFirst ? 1.0f : 0.0f);
    set ("limiter", pr.limiter ? 1.0f : 0.0f);
    presetIndex = index;
    presetName = juce::String (juce::CharPointer_UTF8 (pr.name));
}

// ---------------------------------------------------------------- convolution impulse response
static void resampleLinear (const float* in, int inLen, double ratio, std::vector<float>& out)
{
    const int outLen = (int) (inLen * ratio);
    out.resize ((size_t) std::max (1, outLen));
    for (int i = 0; i < outLen; ++i)
    {
        const double p = i / ratio; const int a = (int) p; const float f = (float) (p - a);
        out[(size_t) i] = a + 1 < inLen ? in[a] + (in[a + 1] - in[a]) * f : (a < inLen ? in[a] : 0.0f);
    }
}

bool VocalFilterProcessor::loadImpulseResponse (const juce::File& f)
{
    if (! f.existsAsFile()) return false;
    irFile = f;
    irBuiltSr = 0;
    rebuildIrNow();
    return true;
}

void VocalFilterProcessor::rebuildIrNow()
{
    const double sr = currentSr > 0 ? currentSr : 44100.0;
    float len = 2.5f, tone = 9000.0f;
    {
        const auto& ty = cat::kModules[3].types[8];
        len = knobToReal (ty.k[0], knobP[3][0]->load());
        tone = knobToReal (ty.k[2], knobP[3][2]->load());
    }
    std::vector<float> l, r;
    bool fromFile = false;
    if (irFile.existsAsFile())
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (irFile));
        if (rd != nullptr && rd->lengthInSamples > 0)
        {
            const int inLen = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 8.0));
            juce::AudioBuffer<float> b ((int) std::max (1u, rd->numChannels), inLen);
            rd->read (&b, 0, inLen, 0, true, true);
            const double ratio = sr / rd->sampleRate;
            resampleLinear (b.getReadPointer (0), inLen, ratio, l);
            resampleLinear (b.getReadPointer (juce::jmin (1, b.getNumChannels() - 1)), inLen, ratio, r);
            fromFile = true;
        }
    }
    if (! fromFile)
    {   // synthetic room: early reflections + decorrelated, darkening exponential noise tail
        const int n = (int) (sr * len);
        l.assign ((size_t) n, 0.0f); r.assign ((size_t) n, 0.0f);
        Rng rng; rng.seed (0xA11CEull);
        OnePole lpL, lpR;
        const float k60 = 6.9078f / (len * (float) sr);
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) n;
            lpL.setLP (sr, tone * (1.0f - 0.7f * t) + 200.0f); lpR.a = lpL.a;
            const float env = std::exp (-k60 * (float) i) * std::min (1.0f, (float) i / (float) (sr * 0.004));
            l[(size_t) i] = lpL.lp (rng.bi()) * env; r[(size_t) i] = lpR.lp (rng.bi()) * env;
        }
        const float er[6] = { 7.3f, 11.9f, 17.1f, 23.3f, 29.8f, 37.1f };
        for (int e = 0; e < 6; ++e)
        {
            const int idx = (int) (er[e] * 0.001 * sr);
            if (idx < n) { l[(size_t) idx] += (e & 1 ? 0.25f : 0.45f) / (1 + e * 0.3f); r[(size_t) idx] += (e & 1 ? 0.45f : 0.25f) / (1 + e * 0.3f); }
        }
    }
    // normalise to unit energy so the wet level is predictable
    double e = 0; for (size_t i = 0; i < l.size(); ++i) e += l[i] * l[i] + r[i] * r[i];
    const float g = e > 0 ? (float) (1.0 / std::sqrt (e * 0.5)) * 0.7f : 1.0f;
    for (auto& x : l) x *= g;
    for (auto& x : r) x *= g;
    auto& conv = engine.reverb().conv;
    if (conv.fft.n == 0) return;  // not prepared yet
    conv.post (ConvEngine::build (l.data(), r.data(), (int) l.size(), conv.fft));
    irBuiltLen = len; irBuiltTone = tone; irBuiltSr = sr; irBuiltPath = irFile.getFullPathName();
}

void VocalFilterProcessor::timerCallback()
{
    engine.reverb().conv.collect();
    if (moduleType (3) != 8 || onP[3]->load() < 0.5f) return;
    const auto& ty = cat::kModules[3].types[8];
    const float len = knobToReal (ty.k[0], knobP[3][0]->load()), tone = knobToReal (ty.k[2], knobP[3][2]->load());
    const bool fileMode = irFile.existsAsFile();
    if (std::abs (irBuiltSr - currentSr) > 0.5 || irBuiltPath != irFile.getFullPathName()
        || (! fileMode && (std::fabs (len - irBuiltLen) > 0.01f || std::fabs (tone - irBuiltTone) > 1.0f)))
        rebuildIrNow();
}

// ---------------------------------------------------------------- state
void VocalFilterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    state.setProperty ("presetName", presetName, nullptr);
    state.setProperty ("presetIndex", presetIndex, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void VocalFilterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (vt);
            const auto path = vt.getProperty ("irPath", "").toString();
            irFile = juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
            presetName = vt.getProperty ("presetName", "Init").toString();
            presetIndex = (int) vt.getProperty ("presetIndex", -1);
            irBuiltSr = 0;
        }
}

juce::AudioProcessorEditor* VocalFilterProcessor::createEditor() { return new VocalFilterEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalFilterProcessor(); }
