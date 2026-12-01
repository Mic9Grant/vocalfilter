// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — engine: runs the 15-module chain (pure C++, no JUCE dependency)
#pragma once
#include "../FxCatalog.h"
#include "ModPitch.h"
#include "ModFilter.h"
#include "ModDynamics.h"
#include "ModReverb.h"
#include "ModDelay.h"
#include "ModModulation.h"
#include "ModSaturation.h"
#include "ModStereo.h"
#include "ModDouble.h"
#include "ModSynth.h"
#include "ModGlitch.h"
#include "ModSpectral.h"
#include "ModRestore.h"
#include "ModEnhance.h"
#include "ModPhysical.h"
#include <atomic>
#include <memory>
#include <array>

namespace vf
{
inline bool isSteppedUnit (const char* u)
{
    static const char* steps[] = { "#", "sw", "div", "vow", "lcr", "lr", "mains", "car", "ins", "note", "con", "ips", "pvm", "chd", "rch", "mtg", "bars" };
    for (auto* s : steps) if (std::strcmp (u, s) == 0) return true;
    return false;
}
inline float knobToReal (const cat::Knob& k, float n)
{
    n = clampf (n, 0.0f, 1.0f);
    float v = k.log ? k.lo * std::pow (k.hi / k.lo, n) : k.lo + (k.hi - k.lo) * n;
    if (isSteppedUnit (k.unit)) v = std::round (v);
    return v;
}
inline float realToKnob (const cat::Knob& k, float v)
{
    v = clampf (v, std::min (k.lo, k.hi), std::max (k.lo, k.hi));
    if (k.log) return std::log (v / k.lo) / std::log (k.hi / k.lo);
    return std::fabs (k.hi - k.lo) > 1e-9f ? (v - k.lo) / (k.hi - k.lo) : 0.0f;
}

struct ModuleParams { bool on = false; int type = 0; float knob[3] { 0.5f, 0.5f, 0.5f }; float mix = 1.0f; };
struct GlobalParams { float inDb = 0, outDb = 0, globalMix = 1.0f; int key = 0, scale = 1; uint64_t seed = 1; bool spaceFirst = false; bool limiter = false; };
struct Transport { double bpm = 120.0, ppq = 0.0; bool playing = false; };
struct MidiInEvent { int offset; uint8_t status, data1, data2; };

class Engine
{
public:
    static constexpr int kChunk = 64;
    static constexpr int kStdOrder[15] = { 12, 1, 2, 0, 9, 8, 6, 13, 14, 5, 11, 10, 4, 3, 7 };
    static constexpr int kSpaceOrder[15] = { 12, 1, 0, 9, 8, 5, 11, 10, 4, 3, 2, 6, 13, 14, 7 };

    Engine()
    {
        mods[0] = std::make_unique<ModPitch>();      mods[1] = std::make_unique<ModFilter>();
        mods[2] = std::make_unique<ModDynamics>();   mods[3] = std::make_unique<ModReverb>();
        mods[4] = std::make_unique<ModDelay>();      mods[5] = std::make_unique<ModModulation>();
        mods[6] = std::make_unique<ModSaturation>(); mods[7] = std::make_unique<ModStereo>();
        mods[8] = std::make_unique<ModDouble>();     mods[9] = std::make_unique<ModSynth>();
        mods[10] = std::make_unique<ModGlitch>();    mods[11] = std::make_unique<ModSpectral>();
        mods[12] = std::make_unique<ModRestore>();   mods[13] = std::make_unique<ModEnhance>();
        mods[14] = std::make_unique<ModPhysical>();
    }
    ModReverb& reverb() { return *static_cast<ModReverb*> (mods[3].get()); }

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate; (void) maxBlock;
        for (auto& m : mods) { m->sr = sr; m->prepare (sr, kChunk); }
        tracker.prepare (sr);
        for (auto& d : dryL) d.assign (kChunk, 0.0f);
        for (auto& d : dryR) d.assign (kChunk, 0.0f);
        scratch.assign (kChunk * 8, 0.0f);
        reset();
    }
    void reset()
    {
        for (int i = 0; i < 15; ++i)
        {
            mods[(size_t) i]->reset();
            mods[(size_t) i]->rng.seed (globals.seed * 0x9E3779B97F4A7C15ull + (uint64_t) i * 7919u + 1u);
            st[i] = {};
        }
        tracker.reset();
        samples = 0; numNotes = 0; limGain = 1.0f; inGain = outGain = gMix = -1.0f;
        pitchHz = 0; voiced = false;
    }

    GlobalParams globals;
    ModuleParams params[15];
    std::atomic<float> meterIn { 0 }, meterOut { 0 }, meterPitch { 0 };

    void process (float* L, float* R, int n, const float* scL, const float* scR, const Transport& tr,
                  const MidiInEvent* midi, int numMidi, MidiOutQueue* midiOut)
    {
        // chain needs pitch?
        bool needPitch = false;
        for (int i = 0; i < 15; ++i) if (params[i].on && mods[(size_t) i]->needsPitch (params[i].type)) needPitch = true;
        const int* order = globals.spaceFirst ? kSpaceOrder : kStdOrder;
        const float tgIn = dbToGain (globals.inDb), tgOut = dbToGain (globals.outDb);
        if (inGain < 0) { inGain = tgIn; outGain = tgOut; gMix = globals.globalMix; }
        float pkIn = 0, pkOut = 0;
        int mi = 0;
        for (int off = 0; off < n; off += kChunk)
        {
            const int cn = std::min (kChunk, n - off);
            float* l = L + off; float* r = R + off;
            // MIDI note state up to this chunk's end
            while (mi < numMidi && midi[mi].offset < off + cn) { applyMidi (midi[mi]); ++mi; }
            Ctx c;
            c.sr = sr; c.bpm = tr.bpm > 1 ? tr.bpm : 120.0; c.playing = tr.playing;
            c.ppqPerSample = c.bpm / 60.0 / sr;
            c.ppq = tr.ppq + off * c.ppqPerSample;
            c.key = globals.key; c.scale = globals.scale; c.seed = globals.seed;
            c.scL = scL != nullptr ? scL + off : nullptr; c.scR = scR != nullptr ? scR + off : nullptr;
            for (int i = 0; i < numNotes; ++i) { c.midiNotes[i] = notes[i]; c.midiVel[i] = vels[i]; }
            c.numNotes = numNotes;
            c.midiOut = midiOut; c.chunkOffset = off;
            c.samplesSinceStart = (double) samples;
            c.scratch = scratch.data();
            // input gain + global dry copy
            const float ig0 = inGain; inGain = tgIn + 0.9f * (inGain - tgIn);
            for (int i = 0; i < cn; ++i)
            {
                const float g = lerp (ig0, inGain, (float) i / cn);
                l[i] *= g; r[i] *= g;
                if (! std::isfinite (l[i])) l[i] = 0;
                if (! std::isfinite (r[i])) r[i] = 0;
                pkIn = std::max (pkIn, std::max (std::fabs (l[i]), std::fabs (r[i])));
                gdL[(size_t) i] = l[i]; gdR[(size_t) i] = r[i];
                if (needPitch) tracker.push (0.5f * (l[i] + r[i]));
            }
            if (needPitch) { voiced = tracker.voiced; if (voiced) pitchHz = tracker.hz; }
            else voiced = false;
            c.pitchHz = pitchHz; c.voiced = voiced;

            for (int oi = 0; oi < 15; ++oi)
            {
                const int m = order[oi];
                runModule (m, l, r, cn, c);
            }
            // global mix, output gain, safety limiter
            const float gm0 = gMix; gMix = globals.globalMix + 0.9f * (gMix - globals.globalMix);
            const float og0 = outGain; outGain = tgOut + 0.9f * (outGain - tgOut);
            for (int i = 0; i < cn; ++i)
            {
                const float t = (float) i / cn;
                const float wm = lerp (gm0, gMix, t), g = lerp (og0, outGain, t);
                float a = lerp (gdL[(size_t) i], l[i], wm) * g, b = lerp (gdR[(size_t) i], r[i], wm) * g;
                if (! std::isfinite (a)) a = 0;
                if (! std::isfinite (b)) b = 0;
                if (globals.limiter)
                {
                    const float pk = std::max (std::fabs (a), std::fabs (b)), ceil = 0.891f;
                    const float tg = pk > ceil ? ceil / pk : 1.0f;
                    limGain = tg < limGain ? tg : tg + 0.9995f * (limGain - tg);
                    a = clampf (a * limGain, -ceil, ceil); b = clampf (b * limGain, -ceil, ceil);
                }
                else { a = clampf (a, -4.0f, 4.0f); b = clampf (b, -4.0f, 4.0f); }
                l[i] = a; r[i] = b;
                pkOut = std::max (pkOut, std::max (std::fabs (a), std::fabs (b)));
            }
            samples += (uint64_t) cn;
        }
        while (mi < numMidi) applyMidi (midi[mi++]);
        meterIn.store (std::max (pkIn, meterIn.load() * 0.85f));
        meterOut.store (std::max (pkOut, meterOut.load() * 0.85f));
        meterPitch.store (voiced ? pitchHz : 0.0f);
    }

    // knob values in real units (used by tests and the UI)
    void realKnobs (int m, float* out) const
    {
        const auto& ty = cat::kModules[m].types[std::min (params[m].type, cat::kModules[m].numTypes - 1)];
        for (int k = 0; k < 3; ++k) out[k] = knobToReal (ty.k[k], st[m].knob[k] < 0 ? params[m].knob[k] : st[m].knob[k]);
    }

private:
    struct State { bool active = false; int type = -1; float mix = 0; float knob[3] { -1, -1, -1 }; bool fadingForType = false; };
    double sr = 48000.0;
    std::array<std::unique_ptr<Module>, 15> mods;
    State st[15];
    PitchTracker tracker;
    std::vector<float> dryL[1], dryR[1], scratch;
    std::array<float, kChunk> gdL {}, gdR {};
    uint64_t samples = 0;
    int notes[8] {}; float vels[8] {}; int numNotes = 0;
    float limGain = 1, inGain = -1, outGain = -1, gMix = -1;
    float pitchHz = 0; bool voiced = false;

    void applyMidi (const MidiInEvent& e)
    {
        const int type = e.status & 0xF0;
        if (type == 0x90 && e.data2 > 0)
        {
            for (int i = 0; i < numNotes; ++i) if (notes[i] == e.data1) return;
            if (numNotes < 8) { notes[numNotes] = e.data1; vels[numNotes] = e.data2 / 127.0f; ++numNotes; }
        }
        else if (type == 0x80 || (type == 0x90 && e.data2 == 0))
        {
            for (int i = 0; i < numNotes; ++i)
                if (notes[i] == e.data1) { for (int j = i; j < numNotes - 1; ++j) { notes[j] = notes[j + 1]; vels[j] = vels[j + 1]; } --numNotes; break; }
        }
        else if (type == 0xB0 && (e.data1 == 123 || e.data1 == 120)) numNotes = 0;
    }

    void runModule (int m, float* l, float* r, int n, Ctx& c)
    {
        State& s = st[m];
        const ModuleParams& p = params[m];
        const int nt = cat::kModules[m].numTypes;
        const int wantType = std::min (std::max (p.type, 0), nt - 1);
        const bool typeChange = s.active && s.type != wantType;
        float target = (p.on && ! typeChange) ? p.mix : 0.0f;
        if (! s.active)
        {
            if (! p.on) return;
            s.active = true; s.type = wantType; s.mix = 0;
            mods[(size_t) m]->reset();
            for (int k = 0; k < 3; ++k) s.knob[k] = p.knob[k];
        }
        if (s.active && s.mix <= 0.001f && target <= 0.0f)
        {
            if (typeChange) { s.type = wantType; mods[(size_t) m]->reset(); for (int k = 0; k < 3; ++k) s.knob[k] = p.knob[k]; target = p.on ? p.mix : 0.0f; }
            if (! p.on) { s.active = false; s.mix = 0; return; }
        }
        // smooth knobs (normalized) per chunk, ~20 ms
        const float a = std::exp (-(float) n / (float) (sr * 0.02));
        const auto& ty = cat::kModules[m].types[s.type];
        float kr[3];
        for (int k = 0; k < 3; ++k)
        {
            s.knob[k] = p.knob[k] + a * (s.knob[k] - p.knob[k]);
            kr[k] = knobToReal (ty.k[k], s.knob[k]);
        }
        const float m0 = s.mix;
        const float fade = std::exp (-(float) n / (float) (sr * 0.008));
        s.mix = target + fade * (s.mix - target);
        if (std::fabs (s.mix - target) < 0.0005f) s.mix = target;
        float* dl = scratch.data(); float* dr = scratch.data() + kChunk;
        std::memcpy (dl, l, sizeof (float) * (size_t) n); std::memcpy (dr, r, sizeof (float) * (size_t) n);
        mods[(size_t) m]->process (l, r, n, s.type, kr, c);
        for (int i = 0; i < n; ++i)
        {
            const float w = lerp (m0, s.mix, (float) (i + 1) / n);
            float a2 = l[i], b2 = r[i];
            if (! std::isfinite (a2)) a2 = 0;
            if (! std::isfinite (b2)) b2 = 0;
            l[i] = lerp (dl[i], a2, w); r[i] = lerp (dr[i], b2, w);
        }
    }
};
} // namespace vf
