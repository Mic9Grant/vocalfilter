// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 10: Vocal Synthesis, Resynthesis & "AI-style" FX (DSP approximations)
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModSynth : Module
{
    Vocoder voc;
    PolyOsc osc;
    Lpc lpc;
    PvShifter pv;
    Stft stM, stS;
    GrainShifter gs;
    DelayLine cap;
    std::vector<float> table, frozen, sMag, pad, phs;
    Biquad2 tone, b1, b2, b3;
    OnePole pink;
    Env env, hfE;
    Biquad hfB;
    double ph = 0, ph2 = 0, slavePh = 0, carrier = 0;
    float holdHz = 110, excPh = 0, frySkip = 0, jitter = 1, stepHold = 0, stepCount = 0, crushHoldL = 0, crushCount = 0, glitchG = 1, glitchT = 0;
    int midiNote = -1, tableLen = 0;
    bool captured = false;
    struct Grain { float pos, len, t, rate, pan; bool on; } grains[12] {};
    float gTimer = 0;
    int lastType = -1;

    void prepare (double s, int) override
    {
        sr = s;
        voc.prepare (sr); lpc.prepare (sr); pv.prepare (sr > 60000 ? 4096 : 2048);
        stM.prepare (2048); stS.prepare (2048); gs.prepare (sr);
        cap.prepare ((int) (sr * 2.2));
        table.assign (4096, 0.0f); frozen.assign ((size_t) stM.bins(), 0.0f); sMag.assign ((size_t) stM.bins(), 0.0f);
        pad.assign ((size_t) stM.bins(), 0.0f); phs.assign ((size_t) stM.bins(), 0.0f);
        env.set (sr, 5, 80); hfE.set (sr, 5, 80);
        reset();
    }
    void reset() override
    {
        voc.reset(); osc.reset(); lpc.reset(); pv.reset(); stM.reset(); stS.reset(); gs.reset(); cap.reset();
        tone.reset(); b1.reset(); b2.reset(); b3.reset(); pink.reset(); env.reset(); hfE.reset(); hfB.reset();
        std::fill (frozen.begin(), frozen.end(), 0.0f); std::fill (sMag.begin(), sMag.end(), 0.0f);
        ph = ph2 = slavePh = carrier = 0; holdHz = 110; excPh = 0; frySkip = 0; jitter = 1; stepHold = 0; stepCount = 0;
        crushHoldL = 0; crushCount = 0; glitchG = 1; glitchT = 0; captured = false; tableLen = 0;
        for (auto& g : grains) g.on = false;
    }
    bool needsPitch (int) const override { return true; }

    int notes (const Ctx& c, float* hz, float fallbackHz)
    {
        if (c.numNotes > 0) { for (int i = 0; i < c.numNotes && i < 8; ++i) hz[i] = midiToHz ((float) c.midiNotes[i]); return std::min (c.numNotes, 8); }
        if (c.voiced && c.pitchHz > 0) holdHz = c.pitchHz;
        hz[0] = fallbackHz > 0 ? fallbackHz : holdHz;
        return 1;
    }
    float carrierSample (int type, const float* hz, int nn, const Ctx& c, int i)
    {
        if (type == 2) return rng.bi() * 0.6f;
        if (type == 3 && c.scL != nullptr) return 0.5f * (c.scL[i] + c.scR[i]) * 2.0f;
        return osc.tick (hz, nn, sr, type == 1 ? 1 : 0, 0.3f);
    }
    inline float pulse (float hz, float sharp)
    {
        excPh += hz / (float) sr;
        if (excPh >= 1.0f) { excPh -= 1.0f; return 1.0f; }
        return sharp < 1.0f ? (excPh < 0.02f + (1 - sharp) * 0.1f ? 0.3f * (1 - sharp) : 0.0f) : 0.0f;
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        if (t != lastType) { lastType = t; reset(); }
        float hz[8];
        switch (t)
        {
            case 0: case 1: case 4: case 18: case 19: case 23:
            {
                int bands = (int) std::lround (k[0]);
                int ctype = (t == 0 || t == 1) ? (int) std::lround (k[1]) : 0;
                float shift = t == 0 ? k[2] : 0.0f, rel = 25.0f;
                if (t == 1) rel = k[2];
                if (t == 4 || t == 18 || t == 19) rel = k[2];
                if (t == 18) ctype = 2;
                if (t == 19) ctype = 3;
                if (t == 23) bands = (int) std::lround (k[2]);
                voc.configure (bands, shift, rel);
                int nn = notes (c, hz, 0);
                if (t == 4 && c.numNotes == 0)
                {   // no MIDI: play a scale triad on the sung note
                    const int nt = Scales::nearest (hzToMidi (holdHz), c.key, c.scale);
                    hz[0] = midiToHz ((float) nt); hz[1] = midiToHz ((float) Scales::degreeStep (nt, 2, c.key, c.scale)); hz[2] = midiToHz ((float) Scales::degreeStep (nt, 4, c.key, c.scale)); nn = 3;
                }
                if (t == 23) { hz[0] = midiToHz (std::round (hzToMidi (hz[0]))); nn = 1; }
                if (t == 4) tone.set ([&] (Biquad& b) { b.lowPass (sr, 1500.0 + k[1] * 150.0, 0.707); });
                if (t == 18) pink.setLP (sr, 20000.0 * std::pow (0.05, k[1] * 0.01));
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    float car = carrierSample (ctype, hz, nn, c, i);
                    if (t == 18) car = pink.lp (car) * (1.0f + k[1] * 0.03f);
                    if (t == 19 && c.scL == nullptr) car = osc.tick (hz, nn, sr) * 0.5f + rng.bi() * 0.3f;
                    float y = voc.process (m, car) * (t == 19 ? (0.5f + k[1] * 0.02f) : 1.0f);
                    if (t == 23)
                    {
                        if (glitchT <= 0 && rng.uni() < k[0] * 0.00004f) glitchT = (float) (sr * (0.01 + rng.uni() * 0.05));
                        glitchG = glitchT > 0 ? 0.0f : 1.0f; glitchT -= 1;
                        const float q = std::pow (2.0f, 12.0f - k[1] * 0.09f);
                        y = std::round (y * q) / q * glitchG;
                    }
                    float a = y, b = y;
                    if (t == 4) tone.process (a, b);
                    L[i] = a; R[i] = b;
                }
                break;
            }
            case 2: case 8: case 21:
            {
                const float amt = t == 2 ? k[1] * 0.01f : 1.0f;
                const int mode = (int) std::lround (k[0]);
                const float rat = stToRatio (t == 2 ? k[2] : (t == 8 ? k[2] : 0.0f));
                const int partials = (int) std::lround (k[0]);
                const bool freeze = t == 21 && k[0] > 0.5f;
                const int chord = (int) std::lround (k[1]);
                const float sm = t == 8 ? k[1] * 0.0095f : 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    float y;
                    if (t == 2 && mode == 3) y = pv.process (m, rat, rat, 0.0f);
                    else y = stM.process (m, [&] (std::complex<float>* s, int B)
                    {
                        if (t == 2)
                        {
                            for (int kk = 0; kk < B; ++kk)
                            {
                                const float mg = std::abs (s[kk]);
                                if (mode == 0) s[kk] = { mg, 0.0f };
                                else if (mode == 1) s[kk] = std::polar (mg, rng.uni() * kTwoPi);
                                else s[kk] = std::polar (mg, std::arg (s[kk]) * 2.0f);
                            }
                        }
                        else if (t == 8)
                        {
                            for (int kk = 0; kk < B; ++kk) sMag[(size_t) kk] = std::abs (s[kk]);
                            // keep the strongest local maxima
                            float thr = 0;
                            {
                                float tops[64] {}; int nt = 0;
                                for (int kk = 1; kk < B - 1; ++kk)
                                    if (sMag[(size_t) kk] > sMag[(size_t) kk - 1] && sMag[(size_t) kk] >= sMag[(size_t) kk + 1])
                                    {
                                        const float v = sMag[(size_t) kk];
                                        if (nt < partials) { tops[nt++] = v; std::sort (tops, tops + nt); }
                                        else if (v > tops[0]) { tops[0] = v; std::sort (tops, tops + nt); }
                                    }
                                thr = nt > 0 ? tops[0] : 0;
                            }
                            for (int kk = 0; kk < B; ++kk) { pad[(size_t) kk] = 0; }
                            for (int kk = 1; kk < B - 1; ++kk)
                            {
                                const bool peak = sMag[(size_t) kk] >= thr && sMag[(size_t) kk] > sMag[(size_t) kk - 1] && sMag[(size_t) kk] >= sMag[(size_t) kk + 1];
                                if (! peak) continue;
                                const int nk = std::min (B - 1, (int) std::lround (kk * rat));
                                frozen[(size_t) nk] = lerp (sMag[(size_t) kk], frozen[(size_t) nk], sm);
                                pad[(size_t) nk] = frozen[(size_t) nk];
                            }
                            for (int kk = 0; kk < B; ++kk)
                            {
                                phs[(size_t) kk] += kTwoPi * (float) kk * 0.25f;
                                s[kk] = std::polar (pad[(size_t) kk], phs[(size_t) kk] + (float) kk * 1.7f);
                            }
                        }
                        else
                        {
                            if (! freeze || ! captured)
                            {
                                for (int kk = 0; kk < B; ++kk) frozen[(size_t) kk] = std::abs (s[kk]);
                                captured = freeze;
                            }
                            static const float ch[4][3] = { { 1, 1, 1 }, { 1, 1.2599f, 1.4983f }, { 1, 1.1892f, 1.4983f }, { 0.5f, 1, 1.4983f } };
                            std::fill (pad.begin(), pad.end(), 0.0f);
                            for (int v = 0; v < 3; ++v)
                                for (int kk = 1; kk < B; ++kk)
                                {
                                    const int nk = (int) std::lround (kk * ch[std::min (chord, 3)][v]);
                                    if (nk < B) pad[(size_t) nk] += frozen[(size_t) kk] * 0.5f * (1.0f + (k[2] * 0.01f - 0.5f) * (float) kk / B * 2.0f);
                                }
                            for (int kk = 0; kk < B; ++kk) s[kk] = std::polar (pad[(size_t) kk], rng.uni() * kTwoPi);
                        }
                    });
                    const float o = lerp (m, y, amt);
                    L[i] = o; R[i] = o;
                }
                break;
            }
            case 3: case 5: case 6: case 7: case 17: case 24:
            {
                const int nn = notes (c, hz, 0);
                const int qb = t == 5 ? (int) (8 - k[1] * 0.05f) : (t == 7 ? 6 : 0);
                const float tracked = c.voiced ? c.pitchHz : holdHz;
                b1.set ([&] (Biquad& b) { b.peak (sr, 1000, 2.0, t == 6 ? k[1] * 0.08 : 0.0); });
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    lpc.pushInput (m, qb);
                    float exc = 0;
                    switch (t)
                    {
                        case 3: { const float note[1] = { c.numNotes > 0 ? hz[0] : midiToHz (k[0]) }; exc = softClip (osc.tick (c.numNotes > 0 ? hz : note, c.numNotes > 0 ? nn : 1, sr) * (1 + k[2] * 0.05f)) * 0.6f; break; }
                        case 5: exc = pulse (k[2] > 0.5f ? tracked : midiToHz (k[0]), 1.0f) * 2.5f; break;
                        case 6: exc = pulse (tracked, k[2] * 0.01f) * 2.0f * (1 - k[0] * 0.006f) + rng.bi() * k[0] * 0.004f; break;
                        case 7:
                        {
                            if ((stepCount -= 1) <= 0)
                            {
                                stepCount = (float) sr / k[1];
                                const float steps = std::max (1.0f, std::round (k[0]));
                                stepHold = midiToHz (std::round (hzToMidi (tracked) * steps / 12.0f) * 12.0f / steps);
                            }
                            exc = pulse (stepHold, 1.0f) * 2.5f; break;
                        }
                        case 17:
                        {
                            float f = tracked;
                            if (k[0] > 0) { if (rng.uni() < 0.002f) jitter = 1.0f - rng.uni() * k[0] * 0.006f; f *= jitter * (1.0f - k[0] * 0.004f); }
                            float p = pulse (f, 1.0f);
                            if (p > 0 && k[0] > 30 && (frySkip += 1) > 1 && rng.uni() < k[0] * 0.005f) { p = 0; frySkip = 0; }
                            exc = softClip (p * 2.5f * (1 + k[2] * 0.05f)) + rng.bi() * k[1] * 0.004f;
                            break;
                        }
                        case 24:
                        {
                            const float vib = 1.0f + 0.01f * k[2] * 0.01f * std::sin (kTwoPi * (float) (ph += 5.5 / sr));
                            float vh[8]; for (int v = 0; v < nn; ++v) vh[v] = hz[v] * vib;
                            exc = osc.tick (vh, nn, sr) * 0.6f; break;
                        }
                        default: break;
                    }
                    float y = lpc.synth (exc, t == 3 ? 0.99f - k[1] * 0.0008f : 0.995f);
                    if (t == 24)
                    {   // blend between the live vocal's vowel and a fixed "ah"
                        float ah = b2.l.process (exc); ah = b3.l.process (ah);
                        y = lerp (ah * 0.6f, y, k[0] * 0.01f);
                    }
                    if (t == 6) y = b1.l.process (y);
                    if (t == 5 || t == 7)
                    {   // 8 kHz-ish sample-and-hold + crush
                        const int hold = std::max (1, (int) (sr / 8000.0));
                        if ((crushCount -= 1) <= 0) { crushCount = (float) hold; const float q = std::pow (2.0f, 12.0f - (t == 5 ? k[1] : k[2]) * 0.07f); crushHoldL = std::round (y * q) / q; }
                        y = crushHoldL;
                    }
                    L[i] = y; R[i] = y;
                }
                if (t == 24) { b2.l.bandPass (sr, 730, 4); b3.l.peak (sr, 1090, 3, 9); }
                break;
            }
            case 9:
            {
                const int nn = notes (c, hz, 0);
                const float rate = c.numNotes > 0 && c.voiced ? clampf (hz[0] / c.pitchHz, 0.25f, 4.0f) : 1.0f;
                const float glen = k[0] * 0.001f * (float) sr;
                for (int i = 0; i < n; ++i)
                {
                    cap.push (0.5f * (L[i] + R[i]));
                    gTimer += (0.002f + k[1] * 0.0006f) * 1000.0f / (float) sr * 40.0f;
                    if (gTimer >= 1) { gTimer -= 1; for (auto& g : grains) if (! g.on) { g = { glen * 2.0f + rng.uni() * (float) sr * 0.4f * k[2] * 0.01f, glen, 0, 1.0f - rate, rng.bi() * k[2] * 0.01f, true }; break; } }
                    float ol = 0, orr = 0;
                    for (auto& g : grains)
                    {
                        if (! g.on) continue;
                        const float w = std::sin (kPi * g.t / g.len);
                        const float s = cap.read (std::max (1.0f, g.pos + g.rate * g.t)) * w * w;
                        float pl, pr; panGains (g.pan, pl, pr);
                        ol += s * pl * 0.5f; orr += s * pr * 0.5f;
                        if ((g.t += 1) >= g.len) g.on = false;
                    }
                    L[i] = ol; R[i] = orr;
                }
                (void) nn;
                break;
            }
            case 10:
            {
                const int nn = notes (c, hz, 0);
                tone.set ([&] (Biquad& b) { b.lowPass (sr, 800.0 + k[2] * 180.0, 0.707); });
                for (int i = 0; i < n; ++i) cap.push (0.5f * (L[i] + R[i]));
                if ((k[0] < 0.5f || ! captured) && c.voiced && c.pitchHz > 60)
                {
                    tableLen = std::min (4000, (int) (sr / c.pitchHz * 4.0));
                    for (int j = 0; j < tableLen; ++j) table[(size_t) j] = cap.tap (tableLen - j);
                    float mx = 1e-4f; for (int j = 0; j < tableLen; ++j) mx = std::max (mx, std::fabs (table[(size_t) j]));
                    for (int j = 0; j < tableLen; ++j) table[(size_t) j] /= mx;
                    captured = k[0] > 0.5f;
                }
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    const float e = env.process (m);
                    float y = 0;
                    if (tableLen > 8)
                    {
                        const float cyc = (float) tableLen / 4.0f;
                        ph += hz[0] / sr; ph -= std::floor (ph);
                        const float pos = (float) ph * cyc + k[1] * 0.01f * cyc * 2.9f;
                        const int i0 = (int) pos % tableLen; const float fr = pos - std::floor (pos);
                        y = lerp (table[(size_t) i0], table[(size_t) ((i0 + 1) % tableLen)], fr) * e * 3.0f;
                    }
                    float a = y, b = y; tone.process (a, b);
                    L[i] = a; R[i] = b;
                }
                (void) nn;
                break;
            }
            case 11: case 12: case 13:
            {
                float r = 1, f = 1, breath = 0, jit = 0;
                if (t == 11) { r = stToRatio (k[0]); f = stToRatio (k[1]); breath = k[2] * 0.01f; }
                if (t == 12)
                {
                    const float a = k[0] * 0.01f;
                    r = stToRatio (a < 0 ? -a * 4.0f : -a * 2.0f); f = stToRatio (a < 0 ? -a * 4.5f : -a * 1.5f);
                    jit = a > 0 ? a * k[1] * 0.01f : 0.0f;
                }
                if (t == 13) { const float mo = k[0] * 0.01f; r = stToRatio (k[2] * mo); f = stToRatio (k[1] * mo); }
                if (breath > 0) voc.configure (12, 0, 20);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    if (jit > 0 && rng.uni() < 0.003f) jitter = 1.0f + rng.bi() * jit * 0.03f;
                    float y = pv.process (m, r * (jit > 0 ? jitter : 1.0f), f, 1.0f);
                    if (jit > 0) y *= 1.0f + rng.bi() * jit * 0.15f;
                    if (breath > 0) y += voc.process (m, rng.bi()) * breath;
                    L[i] = y; R[i] = y;
                }
                break;
            }
            case 14:
            {
                tone.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                const float focus = 0.5f + k[0] * 0.03f;
                for (int i = 0; i < n; ++i)
                {
                    const float mid = 0.5f * (L[i] + R[i]), side = 0.5f * (L[i] - R[i]);
                    stS.process (side, [&] (std::complex<float>* s, int B) { for (int kk = 0; kk < B; ++kk) sMag[(size_t) kk] = std::norm (s[kk]); });
                    float y = stM.process (mid, [&] (std::complex<float>* s, int B)
                    {
                        for (int kk = 0; kk < B; ++kk)
                        {
                            const float pm = std::norm (s[kk]);
                            const float mask = std::pow (pm / (pm + sMag[(size_t) kk] + 1e-12f), focus);
                            s[kk] *= mask;
                        }
                    });
                    float a = y, b = y; tone.process (a, b);
                    L[i] = a; R[i] = b;
                }
                break;
            }
            case 15:
            {
                const float thr = dbToGain (k[0]);
                const int ch = std::max (1, std::min (16, (int) std::lround (k[1]))) - 1;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    const float e = env.process (m);
                    if (i == 0 && c.midiOut != nullptr)
                    {
                        const int want = (e > thr && c.voiced) ? (int) std::lround (hzToMidi (c.pitchHz)) : -1;
                        if (want != midiNote)
                        {
                            if (midiNote >= 0) c.midiOut->add (c.chunkOffset, (uint8_t) (0x80 | ch), (uint8_t) midiNote, 0);
                            if (want >= 0 && want < 128) c.midiOut->add (c.chunkOffset, (uint8_t) (0x90 | ch), (uint8_t) want, (uint8_t) clampf (e * 600.0f, 30, 127));
                            midiNote = want;
                        }
                    }
                    float y = 0;
                    if (midiNote >= 0) { carrier += midiToHz ((float) midiNote) / sr; carrier -= std::floor (carrier); y = std::sin (kTwoPi * (float) carrier) * e * 2.0f; }
                    const float o = lerp (m, y, k[2] * 0.01f);
                    L[i] = o; R[i] = o;
                }
                break;
            }
            case 16:
            {
                const int ins = (int) std::lround (k[0]);
                const float f0 = c.voiced ? c.pitchHz : holdHz;
                if (c.voiced) holdHz = c.pitchHz;
                if (ins == 0) { b1.set ([&] (Biquad& b) { b.peak (sr, 300, 1.5, 6); }); b2.set ([&] (Biquad& b) { b.peak (sr, 2500, 1.2, 4); }); }
                else if (ins == 1) { b1.set ([&] (Biquad& b) { b.lowPass (sr, 3000, 0.707); }); b2.set ([&] (Biquad& b) { b.peak (sr, 800, 1, 2); }); }
                else { b1.set ([&] (Biquad& b) { b.peak (sr, 1200, 1.2, 8); }); b2.set ([&] (Biquad& b) { b.peak (sr, 3000, 1.5, 5); }); }
                tone.set ([&] (Biquad& b) { b.lowPass (sr, 1500.0 + k[1] * 150.0, 0.707); });
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    const float e = env.process (m);
                    ph2 += 5.0 / sr; ph2 -= std::floor (ph2);
                    float f[1] = { f0 * (1.0f + 0.006f * k[2] * 0.01f * std::sin (kTwoPi * (float) ph2)) };
                    float y;
                    if (ins == 1) { carrier += f[0] / sr; carrier -= std::floor (carrier); y = std::sin (kTwoPi * (float) carrier) + rng.bi() * 0.08f; }
                    else y = osc.tick (f, 1, sr, ins == 2 ? 1 : 0, 0.15f);
                    if (ins == 2) y = softClip (y * 2.0f);
                    y *= e * 3.0f;
                    float a = y, b = y; b1.process (a, b); b2.process (a, b); tone.process (a, b);
                    L[i] = a; R[i] = b;
                }
                break;
            }
            case 20:
            {
                const float f0base = (c.voiced ? c.pitchHz : holdHz) * stToRatio (k[2]);
                if (c.voiced) holdHz = c.pitchHz;
                hfB.highPass (sr, 2500, 0.707);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    const float e = env.process (m), h = hfE.process (hfB.process (m));
                    const float bright = clampf (h / (e + 1e-5f), 0.0f, 1.0f);
                    const double inc = f0base / sr;
                    ph += inc;
                    const double sl = inc * (1.0 + k[0] * 0.01 * 8.0 * bright + 1.0);
                    slavePh += sl;
                    if (ph >= 1.0) { ph -= 1.0; slavePh = 0; }
                    slavePh -= std::floor (slavePh);
                    float y = (float) (2.0 * slavePh - 1.0) * e * 3.0f;
                    y = softClip (y * (1.0f + k[1] * 0.05f));
                    L[i] = y; R[i] = y;
                }
                break;
            }
            case 22:
            {
                const float target = midiToHz (k[0]);
                const float r = c.voiced && c.pitchHz > 0 ? clampf (target / c.pitchHz, 0.25f, 4.0f) : 1.0f;
                const float w = grainWinFor (c, sr);
                for (int i = 0; i < n; ++i)
                {
                    float y = gs.process (0.5f * (L[i] + R[i]), r, w);
                    carrier += k[1] / sr; carrier -= std::floor (carrier);
                    y = lerp (y, y * std::sin (kTwoPi * (float) carrier), k[2] * 0.01f);
                    L[i] = y; R[i] = y;
                }
                break;
            }
            default: break;
        }
    }
};
} // namespace vf
