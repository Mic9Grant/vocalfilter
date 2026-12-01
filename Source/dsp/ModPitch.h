// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 1: Pitch, Harmony & Tuning
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModPitch : Module
{
    GrainShifter gl, gr;
    MultiShifter ms;
    PvShifter pvl, pvr;
    Corrector cor;
    OnePole toneL, toneR;
    Env env;
    float hRatio[8] {}, drift[8] {}, hist[12] {};
    float bend = 0, diveT = 0; bool above = false, diving = false;
    int autoKey = 0;

    void prepare (double s, int) override
    {
        sr = s;
        gl.prepare (sr); gr.prepare (sr); ms.prepare (sr);
        pvl.prepare (sr > 60000 ? 4096 : 2048); pvr.prepare (sr > 60000 ? 4096 : 2048);
        env.set (sr, 5, 120);
        reset();
    }
    void reset() override
    {
        gl.reset(); gr.reset(); ms.reset(); pvl.reset(); pvr.reset(); toneL.reset(); toneR.reset(); env.reset();
        cor.ratio = 1; for (auto& h : hRatio) h = 1; for (auto& d : drift) d = 0; for (auto& h : hist) h = 0;
        bend = 0; diveT = 0; above = diving = false;
    }
    bool needsPitch (int t) const override { return t == 2 || t == 3 || t == 4 || t == 6 || t == 10 || t == 11 || t == 14; }

    // harmony voices helper: dry lead + voices (ratio list) spread across stereo
    void harmony (float* L, float* R, int n, const float* ratios, int nv, float levelDb, float spread, float glideMs)
    {
        const float g = dbToGain (levelDb), gc = coefFromMs (sr, glideMs);
        for (int v = 0; v < nv; ++v) hRatio[v] = ratios[v] + gc * (hRatio[v] - ratios[v]);
        const float win = (float) (sr * 0.035);
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (L[i] + R[i]);
            ms.push (m);
            float ol = 0, orr = 0;
            for (int v = 0; v < nv; ++v)
            {
                const float s = ms.voice (v, hRatio[v], win, 0) * g;
                const float pan = nv == 1 ? spread : spread * (2.0f * (float) v / (float) (nv - 1) - 1.0f);
                float pl, pr; panGains (pan, pl, pr);
                ol += s * pl; orr += s * pr;
            }
            L[i] += ol; R[i] += orr;
        }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        const float detMidi = c.pitchHz > 0 ? hzToMidi (c.pitchHz) : 60.0f;
        switch (t)
        {
            case 0: // octave down
            {
                toneL.setLP (sr, k[0]); toneR.setLP (sr, k[0]);
                const float w = k[1] * 0.001f * (float) sr, w2 = w * (1.0f + 0.4f * k[2] * 0.01f);
                for (int i = 0; i < n; ++i) { L[i] = toneL.lp (gl.process (L[i], 0.5f, w)); R[i] = toneR.lp (gr.process (R[i], 0.5f, w2)); }
                break;
            }
            case 1: // fifth
            {
                const float r = stToRatio (k[2] > 0.5f ? -7.0f : 7.0f);
                harmony (L, R, n, &r, 1, k[0], k[1] * 0.01f, 0);
                break;
            }
            case 2: // scale third
            {
                const int nn = Scales::nearest (detMidi, c.key, c.scale);
                const int tgt = Scales::degreeStep (nn, k[2] > 0.5f ? -2 : 2, c.key, c.scale);
                const float r = c.voiced ? stToRatio ((float) (tgt - nn)) : hRatio[0];
                harmony (L, R, n, &r, 1, k[0], k[1] * 0.01f, 25);
                break;
            }
            case 3: // MIDI harmonizer
            {
                float r[4]; int nv = 0;
                for (int v = 0; v < c.numNotes && nv < 4; ++v, ++nv)
                    r[nv] = c.voiced ? clampf (midiToHz ((float) c.midiNotes[v]) / c.pitchHz, 0.25f, 4.0f) : hRatio[nv];
                if (nv == 0) { // no MIDI held: fall back to a scale triad
                    const int nn = Scales::nearest (detMidi, c.key, c.scale);
                    r[0] = stToRatio ((float) (Scales::degreeStep (nn, 2, c.key, c.scale) - nn));
                    r[1] = stToRatio ((float) (Scales::degreeStep (nn, 4, c.key, c.scale) - nn));
                    nv = 2;
                }
                harmony (L, R, n, r, nv, k[0], k[1] * 0.01f, k[2]);
                break;
            }
            case 4: // intelligent scale harmonizer
            {
                const int nn = Scales::nearest (detMidi, c.key, c.scale);
                const int steps[3] = { 2, 4, -3 };
                float r[3];
                const int nv = (int) std::lround (k[0]);
                for (int v = 0; v < 3; ++v) r[v] = c.voiced ? stToRatio ((float) (Scales::degreeStep (nn, steps[v], c.key, c.scale) - nn)) : hRatio[v];
                harmony (L, R, n, r, std::max (1, std::min (3, nv)), k[2], k[1] * 0.01f, 25);
                break;
            }
            case 5: // micro pitch
            {
                const float rl = stToRatio (k[0] * 0.01f), rr = stToRatio (-k[0] * 0.01f);
                const float d = k[1] * 0.001f * (float) sr, w = k[2] * 0.01f, win = (float) (sr * 0.03);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    ms.push (m);
                    const float a = ms.voice (0, rl, win, d), b = ms.voice (1, rr, win, d * 0.7f);
                    L[i] += 0.7f * lerp ((a + b) * 0.5f, a, w);
                    R[i] += 0.7f * lerp ((a + b) * 0.5f, b, w);
                }
                break;
            }
            case 6: case 10: case 11: case 14: // tuners
            {
                float tgt = detMidi;
                if (t == 6) tgt = (float) Scales::nearest (detMidi, c.key, c.scale);
                if (t == 10) { const float off = 12.0f * std::log2 (k[2] / 440.0f); tgt = std::round (detMidi - off) + off; }
                if (t == 11)
                {
                    const float step = 12.0f / std::max (1.0f, std::round (k[0])), off = k[2] * 0.01f;
                    tgt = std::round ((detMidi - off) / step) * step + off;
                }
                if (t == 14)
                {
                    if (c.voiced)
                    {
                        const float dec = std::exp (-(float) n / (float) (sr * k[1]));
                        for (auto& h : hist) h *= dec;
                        hist[((int) std::lround (detMidi) % 12 + 12) % 12] += (float) n / (float) sr;
                        float best = -1;
                        for (int key = 0; key < 12; ++key)
                        {
                            float s = 0;
                            for (int p = 0; p < 12; ++p) if (Scales::inScale (p, key, c.scale == 0 ? 1 : c.scale)) s += hist[p];
                            if (s > best + 1e-6f) { best = s; autoKey = key; }
                        }
                    }
                    tgt = (float) Scales::nearest (detMidi, autoKey, c.scale == 0 ? 1 : c.scale);
                }
                float speed = t == 6 ? k[0] : (t == 11 ? k[1] : k[0]);
                if ((t == 6 || t == 10) && k[1] > 0) speed *= 1.0f + k[1] * 0.02f * (0.5f + 0.5f * std::sin ((float) c.samplesSinceStart * 1e-4f));
                float tr = cor.target (c, tgt);
                const float strength = (t == 6 || t == 14) ? k[2] * 0.01f : 1.0f;
                tr = std::pow (tr, strength);
                const float coef = coefFromMs (sr, std::max (0.5f, speed));
                const float win = grainWinFor (c, sr);
                for (int i = 0; i < n; ++i)
                {
                    const float r = cor.step (tr, coef);
                    L[i] = gl.process (L[i], r, win); R[i] = gr.process (R[i], r, win);
                }
                break;
            }
            case 7: // pitch dive at phrase ends
            {
                const float thr = dbToGain (k[2]), tSamp = k[1] * 0.001f * (float) sr, win = (float) (sr * 0.03);
                for (int i = 0; i < n; ++i)
                {
                    const float e = env.process (0.5f * (L[i] + R[i]));
                    if (e > thr * 1.5f) { above = true; diving = false; diveT = 0; }
                    else if (above && e < thr) { above = false; diving = true; diveT = 0; }
                    if (diving) diveT = std::min (diveT + 1.0f, tSamp);
                    bend = diving ? -k[0] * (diveT / tSamp) * (diveT / tSamp) : bend * 0.999f;
                    const float r = stToRatio (bend);
                    L[i] = gl.process (L[i], r, win); R[i] = gr.process (R[i], r, win);
                }
                break;
            }
            case 8: // riser synced to bars
            {
                const double lenBeats = std::max (1.0f, std::round (k[1])) * 4.0;
                const float win = (float) (sr * 0.03);
                for (int i = 0; i < n; ++i)
                {
                    const double beat = c.playing ? c.ppq + c.ppqPerSample * i : (c.samplesSinceStart + i) * c.bpm / 60.0 / sr;
                    double ph = std::fmod (beat, lenBeats) / lenBeats; if (ph < 0) ph += 1;
                    const float r = stToRatio (k[0] * std::pow ((float) ph, k[2]));
                    L[i] = gl.process (L[i], r, win); R[i] = gr.process (R[i], r, win);
                }
                break;
            }
            case 9: // detuned unison
            {
                const int nv = std::min (8, std::max (2, (int) std::lround (k[1])));
                const float win = (float) (sr * 0.03), g = 0.8f / std::sqrt ((float) nv);
                for (int v = 0; v < nv; ++v) drift[v] = clampf (drift[v] + rng.bi() * 0.05f, -1.0f, 1.0f);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    ms.push (m);
                    float ol = 0, orr = 0;
                    for (int v = 0; v < nv; ++v)
                    {
                        const float spreadPos = 2.0f * (float) v / (float) (nv - 1) - 1.0f;
                        const float s = ms.voice (v, stToRatio (k[0] * 0.01f * (spreadPos * 0.7f + drift[v] * 0.3f)), win, (float) (v * 0.0023 * sr)) * g;
                        float pl, pr; panGains (spreadPos * k[2] * 0.01f, pl, pr);
                        ol += s * pl; orr += s * pr;
                    }
                    L[i] = L[i] * 0.6f + ol; R[i] = R[i] * 0.6f + orr;
                }
                break;
            }
            case 12: // formant-preserving
            {
                const float r = stToRatio (k[0] + k[2] * 0.01f), f = stToRatio (k[1]);
                for (int i = 0; i < n; ++i) { L[i] = pvl.process (L[i], r, f, 1.0f); R[i] = pvr.process (R[i], r, f, 1.0f); }
                break;
            }
            case 13: // varispeed (formant-linked)
            {
                const float r = stToRatio (k[0] + k[1] * 0.01f), w = k[2] * 0.001f * (float) sr;
                for (int i = 0; i < n; ++i) { L[i] = gl.process (L[i], r, w); R[i] = gr.process (R[i], r, w); }
                break;
            }
            default: break;
        }
    }
};
} // namespace vf
