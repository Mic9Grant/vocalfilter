// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — host test: runs the real processor + editor like a DAW would (fake FL playhead)
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

using namespace vf;
static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct FakePlayHead : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0; bool isPlaying = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (isPlaying);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

static void setParam (VocalFilterProcessor& p, const juce::String& id, float plain)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
}
static void setKnobReal (VocalFilterProcessor& p, int m, int k, float real)
{
    const char* n[3] = { "a", "b", "c" };
    const auto& kn = cat::kModules[m].types[p.moduleType (m)].k[k];
    setParam (p, VocalFilterProcessor::pid (m, n[k]), realToKnob (kn, real));
}
static void useType (VocalFilterProcessor& p, int m, int t)
{
    p.resetModuleToDefaults (m, t);
    setParam (p, VocalFilterProcessor::pid (m, "on"), 1.0f);
}

// render `seconds` of audio through the processor in host-sized blocks, returns stereo output
static juce::AudioBuffer<float> render (VocalFilterProcessor& p, FakePlayHead& ph, double seconds, int block,
                                        std::function<void (juce::AudioBuffer<float>&, int)> fill, juce::MidiBuffer* midiOutCollect = nullptr,
                                        int scChannels = 0)
{
    const double sr = 48000.0;
    const int n = (int) (sr * seconds);
    juce::AudioBuffer<float> out (2, n);
    juce::AudioBuffer<float> io (2 + scChannels, block);
    juce::MidiBuffer midi;
    ph.ppq = 0.0;
    for (int off = 0; off < n; off += block)
    {
        const int bn = std::min (block, n - off);
        io.setSize (2 + scChannels, bn, false, false, true);
        io.clear();
        fill (io, off);
        midi.clear();
        p.processBlock (io, midi);
        if (midiOutCollect) for (const auto m : midi) midiOutCollect->addEvent (m.getMessage(), off + m.samplePosition);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, off, io, c, 0, bn);
        ph.ppq += bn / sr * ph.bpm / 60.0;
    }
    return out;
}
static double rmsOf (const juce::AudioBuffer<float>& b, int from, int to)
{
    double s = 0; for (int c = 0; c < 2; ++c) for (int i = from; i < to; ++i) s += b.getSample (c, i) * b.getSample (c, i);
    return std::sqrt (s / (2.0 * std::max (1, to - from)));
}
static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}
static void voice (juce::AudioBuffer<float>& io, int off)
{
    for (int i = 0; i < io.getNumSamples(); ++i)
    {
        const double t = (off + i) / 48000.0;
        // 220 Hz (A4 in FL naming) with 5.5 Hz vibrato; phase is integrated so the pitch stays put
        const double w = 2 * 3.14159265 * 5.5;
        const double phase = 2 * 3.14159265 * 220.0 * t - 2 * 3.14159265 * 220.0 * 0.004 * std::cos (w * t) / w;
        float s = 0; for (int h = 1; h < 12; ++h) s += (float) (std::sin (phase * h) / h);
        const float env = std::fmod (t, 0.5) < 0.4 ? 0.25f : 0.0f;
        io.setSample (0, i, s * env); io.setSample (1, i, s * env);
    }
}

static int runTests()
{
    const double sr = 48000.0;
    // ---------------------------------------------------------------- timing: trance gate edges land on exact samples
    {
        VocalFilterProcessor p; FakePlayHead ph; p.setPlayHead (&ph);
        p.prepareToPlay (sr, 480);
        useType (p, 10, 5); setKnobReal (p, 10, 0, 4); setKnobReal (p, 10, 1, 0); setKnobReal (p, 10, 2, 0);
        auto out = render (p, ph, 1.0, 480, [] (juce::AudioBuffer<float>& io, int) { for (int c = 0; c < 2; ++c) for (int i = 0; i < io.getNumSamples(); ++i) io.setSample (c, i, 0.5f); });
        const int edge = (int) std::ceil (0.125 * sr - 1e-4);   // 1/16 at 120 BPM = 0.125 s = 6000 samples
        // engine fades the module in over ~8 ms at start, so check the 3rd and 4th steps (edges at 12000 and 18000)
        const float before = std::fabs (out.getSample (0, 3 * edge - 2)), after = std::fabs (out.getSample (0, 3 * edge + 96));
        const float open = std::fabs (out.getSample (0, 2 * edge + edge / 2)), closed = std::fabs (out.getSample (0, 3 * edge + edge / 2));
        CHECK (open > 0.45f && closed < 0.01f, "gate pattern (open %.3f closed %.3f)", open, closed);
        CHECK (before > 0.45f && after < 0.05f, "gate edge not at sample %d (%.3f -> %.3f)", 3 * edge, before, after);
        std::printf ("timing: 1/16 gate edge at sample %d (%.3f s): %.3f -> %.3f\n", 3 * edge, 3 * edge / sr, before, after);
    }
    // ---------------------------------------------------------------- tempo sync follows host BPM
    {
        VocalFilterProcessor p; FakePlayHead ph; ph.bpm = 90.0; p.setPlayHead (&ph);
        p.prepareToPlay (sr, 512);
        useType (p, 10, 5); setKnobReal (p, 10, 0, 3); setKnobReal (p, 10, 1, 0); setKnobReal (p, 10, 2, 0);
        auto out = render (p, ph, 2.0, 512, [] (juce::AudioBuffer<float>& io, int) { for (int c = 0; c < 2; ++c) for (int i = 0; i < io.getNumSamples(); ++i) io.setSample (c, i, 0.5f); });
        const int step = (int) std::ceil (0.5 * 60.0 / 90.0 * sr - 1e-4);   // 1/8 at 90 BPM = 0.3333 s = 16000 samples
        const float before = std::fabs (out.getSample (0, 3 * step - 2)), after = std::fabs (out.getSample (0, 3 * step + 96));
        CHECK (before > 0.45f && after < 0.05f, "90 BPM 1/8 edge wrong (%.3f -> %.3f)", before, after);
        std::printf ("tempo: 90 BPM 1/8 edge at sample %d: %.3f -> %.3f\n", 3 * step, before, after);
    }
    // ---------------------------------------------------------------- every preset through the real processor
    {
        int quiet = 0;
        for (int pr = 0; pr < cat::kNumPresets; ++pr)
        {
            VocalFilterProcessor p; FakePlayHead ph; p.setPlayHead (&ph);
            p.prepareToPlay (sr, 512);
            p.applyPreset (pr);
            auto out = render (p, ph, 1.5, 512, voice);
            CHECK (finite (out), "preset %s produced NaN/Inf", cat::kPresets[pr].name);
            if (rmsOf (out, (int) sr / 2, out.getNumSamples()) < 0.002) { ++quiet; std::printf ("  quiet preset: %s\n", cat::kPresets[pr].name); }
        }
        std::printf ("presets: %d run, %d quiet\n", cat::kNumPresets, quiet);
    }
    // ---------------------------------------------------------------- key behaviours
    {   // hard tune snaps an off-pitch sine to the scale
        VocalFilterProcessor p; FakePlayHead ph; p.setPlayHead (&ph);
        p.prepareToPlay (sr, 512);
        useType (p, 0, 10); setKnobReal (p, 0, 0, 0);
        auto out = render (p, ph, 2.0, 512, [] (juce::AudioBuffer<float>& io, int off) {
            for (int i = 0; i < io.getNumSamples(); ++i) { const float s = 0.3f * (float) std::sin (2 * 3.14159265 * 452.0 * (off + i) / 48000.0); io.setSample (0, i, s); io.setSample (1, i, s); } });
        PitchTracker pt; pt.prepare (sr); float sum = 0; int cnt = 0;
        for (int i = 0; i < out.getNumSamples(); ++i) { pt.push (out.getSample (0, i)); if (i > (int) sr && pt.voiced && i % 512 == 0) { sum += pt.hz; ++cnt; } }
        const float hz = cnt ? sum / cnt : 0;
        CHECK (std::fabs (hz - 440.0f) < 4.0f, "hard tune -> %.1f Hz", hz);
        std::printf ("hard tune: 452 Hz in -> %.1f Hz out\n", hz);
    }
    {   // convolution reverb with the synthetic IR is audible after the dry signal stops
        VocalFilterProcessor p; FakePlayHead ph; p.setPlayHead (&ph);
        p.prepareToPlay (sr, 512);
        useType (p, 3, 8); setParam (p, VocalFilterProcessor::pid (3, "mix"), 1.0f);
        p.rebuildIrNow();
        auto out = render (p, ph, 2.0, 512, [] (juce::AudioBuffer<float>& io, int off) {
            for (int i = 0; i < io.getNumSamples(); ++i) { const float s = (off + i) < 4800 ? 0.4f * (float) std::sin ((off + i) * 0.05) : 0.0f; io.setSample (0, i, s); io.setSample (1, i, s); } });
        const double tail = rmsOf (out, 9600, 48000);
        CHECK (tail > 0.002 && finite (out), "convolution tail missing (%.5f)", tail);
        std::printf ("convolution: tail rms %.4f (IR: %s)\n", tail, p.impulseResponseName().toRawUTF8());
    }
    {   // sidechain ducking: kick on the sidechain pulls the vocal down
        VocalFilterProcessor p; FakePlayHead ph; p.setPlayHead (&ph);
        auto layout = p.getBusesLayout(); layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
        CHECK (p.setBusesLayout (layout), "could not enable sidechain bus");
        p.prepareToPlay (sr, 512);
        useType (p, 2, 21); setKnobReal (p, 2, 0, 24);
        auto fill = [] (juce::AudioBuffer<float>& io, int off) {
            for (int i = 0; i < io.getNumSamples(); ++i)
            {
                const double t = (off + i) / 48000.0;
                io.setSample (0, i, 0.3f); io.setSample (1, i, 0.3f);
                const float kick = std::fmod (t, 0.5) < 0.08 ? 0.9f : 0.0f;
                io.setSample (2, i, kick); io.setSample (3, i, kick);
            }
        };
        auto out = render (p, ph, 2.0, 512, fill, nullptr, 2);
        const float during = std::fabs (out.getSample (0, (int) (1.0 * sr) + 1500)), between = std::fabs (out.getSample (0, (int) (1.4 * sr)));
        CHECK (p.hasSidechain(), "sidechain bus not active");
        CHECK (during < between * 0.3f, "sidechain did not duck (%.3f vs %.3f)", during, between);
        std::printf ("sidechain duck: %.3f during kick vs %.3f between\n", during, between);
    }
    {   // voice-to-MIDI sends notes out
        VocalFilterProcessor p; FakePlayHead ph; p.setPlayHead (&ph);
        p.prepareToPlay (sr, 512);
        useType (p, 9, 15);
        juce::MidiBuffer collected;
        render (p, ph, 1.0, 512, [] (juce::AudioBuffer<float>& io, int off) {
            for (int i = 0; i < io.getNumSamples(); ++i) { const float s = 0.3f * (float) std::sin (2 * 3.14159265 * 261.63 * (off + i) / 48000.0); io.setSample (0, i, s); io.setSample (1, i, s); } }, &collected);
        int noteOn = -1;
        for (const auto m : collected) if (m.getMessage().isNoteOn()) { noteOn = m.getMessage().getNoteNumber(); break; }
        CHECK (noteOn == 60, "voice-to-MIDI note %d (expected 60 = C5 in FL)", noteOn);
        std::printf ("voice-to-MIDI: 261.6 Hz -> note %d\n", noteOn);
    }
    // ---------------------------------------------------------------- determinism
    {
        juce::AudioBuffer<float> a, b;
        for (int pass = 0; pass < 2; ++pass)
        {
            VocalFilterProcessor p; FakePlayHead ph; p.setPlayHead (&ph);
            setParam (p, "seed", 77);
            p.prepareToPlay (sr, 512);
            useType (p, 10, 14); setKnobReal (p, 10, 0, 100);
            useType (p, 8, 4);
            (pass == 0 ? a : b) = render (p, ph, 2.0, 512, voice);
        }
        bool same = true;
        for (int i = 0; i < a.getNumSamples() && same; ++i) if (std::fabs (a.getSample (0, i) - b.getSample (0, i)) > 0.0f) same = false;
        CHECK (same, "same seed must render identically");
        std::printf ("determinism: same seed identical = %d\n", same);
    }
    // ---------------------------------------------------------------- state save / restore
    {
        juce::MemoryBlock blob;
        {
            VocalFilterProcessor p;
            p.applyPreset (1);
            setParam (p, "key", 7); setParam (p, "seed", 1234);
            useType (p, 6, 13); setKnobReal (p, 6, 0, 77);
            p.getStateInformation (blob);
        }
        VocalFilterProcessor q;
        q.setStateInformation (blob.getData(), (int) blob.getSize());
        const auto& kn = cat::kModules[6].types[13].k[0];
        const float crackle = knobToReal (kn, q.apvts.getRawParameterValue (VocalFilterProcessor::pid (6, "a"))->load());
        CHECK (q.moduleType (6) == 13, "type not restored");
        CHECK (std::fabs (crackle - 77.0f) < 0.6f, "knob not restored (%.2f)", crackle);
        CHECK ((int) q.apvts.getRawParameterValue ("seed")->load() == 1234, "seed not restored");
        CHECK ((int) q.apvts.getRawParameterValue ("key")->load() == 7, "key not restored");
        CHECK (q.currentPresetName() == juce::String (juce::CharPointer_UTF8 (cat::kPresets[1].name)), "preset name not restored");
        std::printf ("state: restored type %d, crackle %.1f%%, seed %d, preset '%s'\n", q.moduleType (6), crackle,
                     (int) q.apvts.getRawParameterValue ("seed")->load(), q.currentPresetName().toRawUTF8());
    }
    // ---------------------------------------------------------------- mono layout works
    {
        VocalFilterProcessor p; FakePlayHead ph; p.setPlayHead (&ph);
        juce::AudioProcessor::BusesLayout lay; lay.inputBuses.add (juce::AudioChannelSet::mono()); lay.inputBuses.add (juce::AudioChannelSet::disabled());
        lay.outputBuses.add (juce::AudioChannelSet::mono());
        CHECK (p.setBusesLayout (lay), "mono layout rejected");
        p.prepareToPlay (sr, 256);
        useType (p, 3, 5);
        juce::AudioBuffer<float> io (1, 256); juce::MidiBuffer mb;
        for (int b = 0; b < 50; ++b) { for (int i = 0; i < 256; ++i) io.setSample (0, i, 0.2f * (float) std::sin ((b * 256 + i) * 0.03)); p.processBlock (io, mb); }
        CHECK (finite (io), "mono produced NaN");
        std::printf ("mono layout: ok\n");
    }
    std::printf (failures == 0 ? "ALL HOST TESTS PASSED\n" : "%d HOST FAILURE(S)\n", failures);
    return failures;
}

static int snapshot (const juce::String& path, int module, int preset)
{
    VocalFilterProcessor p; FakePlayHead ph; p.setPlayHead (&ph);
    p.prepareToPlay (48000.0, 512);
    if (preset >= 0) p.applyPreset (preset);
    // feed some audio so the meters and pitch readout show values
    render (p, ph, 0.6, 512, voice);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto* e = dynamic_cast<VocalFilterEditor*> (ed.get());
    if (e != nullptr && module >= 0) e->selectModule (module);
    if (e != nullptr) e->resized();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File f (path); f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat png;
    const bool ok = os.openedOk() && png.writeImageToStream (img, os);
    std::printf ("snapshot %s: %s (%dx%d)\n", path.toRawUTF8(), ok ? "ok" : "FAILED", img.getWidth(), img.getHeight());
    return ok ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc >= 3 && juce::String (argv[1]) == "--snapshot")
        return snapshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]).getFullPathName(),
                         argc >= 4 ? juce::String (argv[3]).getIntValue() : 0, argc >= 5 ? juce::String (argv[4]).getIntValue() : 1);
    return runTests() == 0 ? 0 : 1;
}
