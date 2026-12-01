// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 9: Vocal Doubling, Layering & Choir
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModDouble : Module
{
    static constexpr int kV = MultiShifter::kMax;
    MultiShifter ms;
    Vocoder voc;
    PvShifter pv;
    DelayLine longD;
    GrainShifter ans;
    DiffuserAP df[4];
    Biquad vf[8];
    Biquad2 hp, lp, hf;
    Env hfEnv, allEnv;
    Corrector cor;
    float ratio[kV] {}, dly[kV] {}, pan[kV] {}, gain[kV] {}, walkP[kV] {}, walkT[kV] {}, rnd[kV] {};
    double ph = 0;
    float duckG = 1;
    int lastType = -1;

    void prepare (double s, int) override
    {
        sr = s;
        ms.prepare (sr); voc.prepare (sr); pv.prepare (sr > 60000 ? 4096 : 2048);
        longD.prepare ((int) (sr * 4.5)); ans.prepare (sr);
        const float t[4] = { 5.3f, 7.9f, 11.1f, 14.3f };
        for (int i = 0; i < 4; ++i) { df[i].prepare ((int) (sr * 0.02)); df[i].len = (int) (sr * t[i] * 0.001); df[i].g = 0.6f; }
        hfEnv.set (sr, 2, 60); allEnv.set (sr, 2, 60);
        reset();
    }
    void reset() override
    {
        ms.reset(); voc.reset(); pv.reset(); longD.reset(); ans.reset();
        for (auto& d : df) d.reset();
        for (auto& b : vf) b.reset();
        hp.reset(); lp.reset(); hf.reset(); hfEnv.reset(); allEnv.reset();
        rng.seed (0xC0FFEEull);
        for (int v = 0; v < kV; ++v) { rnd[v] = rng.bi(); walkP[v] = walkT[v] = 0; }
        cor.ratio = 1; ph = 0; duckG = 1;
    }
    bool needsPitch (int t) const override { return t == 10 || t == 12 || t == 13 || t == 14 || t == 20; }

    void walk (int nv, float amt)
    {
        for (int v = 0; v < nv; ++v)
        {
            walkT[v] = clampf (walkT[v] + rng.bi() * 0.08f, -1.0f, 1.0f);
            walkP[v] = clampf (walkP[v] + rng.bi() * 0.08f, -1.0f, 1.0f);
        }
        (void) amt;
    }
    // render voices from the mono buffer; dry kept at dryG
    void render (float* L, float* R, int n, int nv, float dryG, float win, bool diffuse = false, float diffAmt = 0.0f)
    {
        float pl[kV], pr[kV];
        for (int v = 0; v < nv; ++v) panGains (pan[v], pl[v], pr[v]);
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (L[i] + R[i]);
            ms.push (m);
            float ol = 0, orr = 0;
            for (int v = 0; v < nv; ++v)
            {
                const float s = ms.voice (v, ratio[v], win, dly[v]) * gain[v];
                ol += s * pl[v]; orr += s * pr[v];
            }
            if (diffuse)
            {
                float x = 0.5f * (ol + orr);
                for (auto& d : df) { d.g = 0.4f + diffAmt * 0.3f; x = d.process (x); }
                ol = lerp (ol, x, diffAmt); orr = lerp (orr, -x * 0.5f + orr * 0.5f, diffAmt);
            }
            L[i] = L[i] * dryG + ol; R[i] = R[i] * dryG + orr;
        }
    }
    float degRatio (const Ctx& c, int steps) const
    {
        const float det = c.pitchHz > 0 ? hzToMidi (c.pitchHz) : 60.0f;
        const int nn = Scales::nearest (det, c.key, c.scale);
        return stToRatio ((float) (Scales::degreeStep (nn, steps, c.key, c.scale) - nn));
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        if (t != lastType) { lastType = t; reset(); }
        const float ms1 = 0.001f * (float) sr, win = (float) (sr * 0.035);
        switch (t)
        {
            case 0:
            {
                walk (1, 0);
                ratio[0] = stToRatio (k[1] * 0.01f * walkP[0]); dly[0] = (k[0] + 2.0f * walkT[0]) * ms1; pan[0] = k[2] * 0.01f; gain[0] = 0.8f;
                render (L, R, n, 1, 1.0f, win); break;
            }
            case 1: case 2:
            {
                const int nv = t == 1 ? 2 : 4;
                const float fr[4] = { 0.7f, 1.0f, 0.45f, 0.85f }, dt[4] = { 1, -1, 0.6f, -0.6f }, pn[4] = { -1, 1, -0.5f, 0.5f };
                walk (nv, 0);
                for (int v = 0; v < nv; ++v)
                {
                    ratio[v] = stToRatio (k[1] * 0.01f * (dt[v] + 0.3f * walkP[v])); dly[v] = k[0] * ms1 * fr[v] + walkT[v] * 2 * ms1;
                    pan[v] = pn[v] * k[2] * 0.01f; gain[v] = 0.85f / std::sqrt ((float) nv) * 1.3f;
                }
                render (L, R, n, nv, 0.85f, win); break;
            }
            case 3:
            {
                const int nv = std::max (1, std::min (4, (int) std::lround (k[2])));
                walk (nv, 0);
                for (int v = 0; v < nv; ++v)
                {
                    ratio[v] = stToRatio (k[1] * 0.01f * walkP[v]); dly[v] = (k[0] * (0.5f + 0.5f * walkT[v])) * ms1 + 3 * ms1;
                    pan[v] = nv == 1 ? 0.3f : (2.0f * v / (nv - 1) - 1.0f) * 0.8f; gain[v] = 0.9f / std::sqrt ((float) nv);
                }
                render (L, R, n, nv, 0.9f, win); break;
            }
            case 4: case 5: case 6:
            {
                const int nv = t == 6 ? 32 : std::max (2, std::min (32, (int) std::lround (k[0])));
                walk (nv, 0);
                const float spread = t == 4 ? k[1] : (t == 5 ? 30.0f * k[1] * 0.01f : 25.0f);
                const float maxD = t == 4 ? 35.0f : (t == 5 ? 10.0f + k[1] * 0.5f : 20.0f + k[0] * 1.0f);
                const float width = t == 4 ? k[2] : (t == 5 ? 90.0f : k[2]);
                for (int v = 0; v < nv; ++v)
                {
                    ratio[v] = stToRatio (spread * 0.01f * (rnd[v] * 0.7f + walkP[v] * 0.3f));
                    dly[v] = (5.0f + maxD * (0.5f + 0.5f * rnd[(v + 7) % kV]) + walkT[v] * 1.5f) * ms1;
                    pan[v] = (2.0f * v / (nv - 1) - 1.0f) * width * 0.01f * (v & 1 ? 1 : -1);
                    gain[v] = 1.4f / std::sqrt ((float) nv);
                }
                const bool diff = t != 4;
                const float da = t == 5 ? k[2] * 0.01f : (t == 6 ? k[1] * 0.01f : 0.0f);
                if (t == 6)
                {
                    hp.set ([&] (Biquad& b) { b.highPass (sr, 250, 0.707); }); lp.set ([&] (Biquad& b) { b.lowPass (sr, 5000, 0.707); });
                    render (L, R, n, nv, 0.3f, win, diff, da);
                    for (int i = 0; i < n; ++i) { hp.process (L[i], R[i]); lp.process (L[i], R[i]); }
                }
                else render (L, R, n, nv, t == 4 ? 0.6f : 0.8f, win, diff, da);
                break;
            }
            case 7:
            {
                voc.configure (16, 0, 25);
                hp.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                const float g = dbToGain (k[0]), w = k[2] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    float a = voc.process (m, rng.bi()) * 1.5f, b = a;
                    hp.process (a, b);
                    const float nzv = rng.bi() * 0.0f;
                    L[i] += (a * (1 - w * 0.5f) + nzv) * g; R[i] += (b * (1 - w * 0.5f) - a * w * 0.3f) * g;
                }
                break;
            }
            case 8: case 9: case 23:
            {
                const float r = t == 8 ? 2.0f : (t == 9 ? 0.5f : stToRatio (k[0]));
                const float g = dbToGain (t == 23 ? k[1] : k[0]), w = (t == 9 ? 0.0f : k[2]) * 0.01f;
                ratio[0] = r; ratio[1] = r * 1.003f; dly[0] = 6 * ms1; dly[1] = 11 * ms1;
                pan[0] = -w; pan[1] = w; gain[0] = gain[1] = g * 0.7f;
                if (t == 8) hf.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                if (t == 9) hf.set ([&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); });
                // render voices into scratch so the filter only touches the layer
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    ms.push (m);
                    float a = ms.voice (0, ratio[0], win, dly[0]) * gain[0], b = ms.voice (1, ratio[1], win, dly[1]) * gain[1];
                    float pl, pr, ql, qr; panGains (pan[0], pl, pr); panGains (pan[1], ql, qr);
                    float ol = a * pl + b * ql, orr = a * pr + b * qr;
                    if (t != 23) hf.process (ol, orr);
                    L[i] += ol; R[i] += orr;
                }
                break;
            }
            case 10:
            {
                const float det = c.pitchHz > 0 ? hzToMidi (c.pitchHz) : 60.0f;
                const float tr = cor.target (c, (float) Scales::nearest (det, c.key, c.scale));
                cor.step (tr, coefFromMs (sr, std::max (0.5f, k[1])) );
                const int nv = std::max (2, std::min (8, (int) std::lround (k[0])));
                walk (nv, 0);
                for (int v = 0; v < nv; ++v)
                {
                    ratio[v] = cor.ratio * stToRatio (0.06f * rnd[v]); dly[v] = (v == 0 ? 0.0f : (8.0f + 20.0f * (0.5f + 0.5f * rnd[v]))) * ms1;
                    pan[v] = v == 0 ? 0.0f : (2.0f * v / (nv - 1) - 1.0f) * k[2] * 0.01f; gain[v] = v == 0 ? 1.0f : 0.8f / std::sqrt ((float) nv);
                }
                render (L, R, n, nv, 0.0f, grainWinFor (c, sr)); break;
            }
            case 11:
            {
                const int nv = std::max (2, std::min (8, (int) std::lround (k[0])));
                for (int v = 0; v < nv; ++v) vf[v].peak (sr, 900.0 + 2200.0 * (0.5 + 0.5 * rnd[v]), 1.2, rnd[v + 8] * 9.0 * k[1] * 0.01);
                walk (nv, 0);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    ms.push (m);
                    float ol = 0, orr = 0;
                    for (int v = 0; v < nv; ++v)
                    {
                        const float s = vf[v].process (ms.voice (v, stToRatio (0.1f * rnd[v + 3]), win, (6.0f + 18.0f * (0.5f + 0.5f * rnd[v + 5])) * ms1)) * 1.1f / std::sqrt ((float) nv);
                        float pl, pr; panGains ((2.0f * v / (nv - 1) - 1.0f) * k[2] * 0.01f, pl, pr);
                        ol += s * pl; orr += s * pr;
                    }
                    L[i] = L[i] * 0.7f + ol; R[i] = R[i] * 0.7f + orr;
                }
                break;
            }
            case 12: case 13: case 20:
            {
                int steps[4] = { 2, 4, 6, 0 }; int nv = k[2] > 0.5f ? 3 : 2;
                if (t == 13) { steps[0] = 2; steps[1] = 4; steps[2] = -7; steps[3] = 7; nv = k[2] > 0.5f ? 4 : 2; }
                if (t == 20) { steps[0] = 4; steps[1] = 2; steps[2] = -7; nv = 3; }
                const float g = dbToGain (k[0]);
                const float width = t == 12 ? k[1] : k[1];
                for (int v = 0; v < nv; ++v)
                {
                    const float target = c.voiced ? degRatio (c, steps[v]) : ratio[v];
                    ratio[v] = target * (t == 20 ? stToRatio (k[2] * 0.01f * rnd[v]) : 1.0f);
                    dly[v] = (3.0f + 4.0f * v) * ms1;
                    pan[v] = (nv == 1 ? 0.0f : (2.0f * v / (nv - 1) - 1.0f)) * width * 0.01f;
                    gain[v] = g * 0.9f;
                }
                render (L, R, n, nv, 1.0f, win); break;
            }
            case 14:
            {
                const float tonic = midiToHz (48.0f + (float) c.key);
                const float drone = c.voiced && c.pitchHz > 0 ? clampf (tonic / c.pitchHz, 0.25f, 4.0f) : (ratio[0] > 0 ? ratio[0] : 1.0f);
                ratio[0] = drone; ratio[1] = stToRatio (-7); ratio[2] = 0.5f;
                gain[0] = dbToGain (k[0]); gain[1] = dbToGain (k[1]); gain[2] = dbToGain (k[2]);
                dly[0] = 5 * ms1; dly[1] = 9 * ms1; dly[2] = 13 * ms1; pan[0] = 0; pan[1] = -0.3f; pan[2] = 0.3f;
                render (L, R, n, 3, 1.0f, win); break;
            }
            case 15:
            {
                const double beats = divBeats ((int) std::lround (k[0]));
                const double pos = c.playing ? c.ppq : c.samplesSinceStart * c.bpm / 60.0 / sr;
                const int slot = (int) std::floor (pos / beats);
                ratio[0] = 1.0f; dly[0] = k[2] * ms1 + 1; pan[0] = (slot & 1 ? 1.0f : -1.0f) * k[1] * 0.01f; gain[0] = 0.8f;
                render (L, R, n, 1, 1.0f, win); break;
            }
            case 16: case 17:
            {
                const float tight = t == 16 ? k[0] * 0.01f : 1.0f;
                walk (2, 0);
                for (int v = 0; v < 2; ++v)
                {
                    ratio[v] = t == 17 ? 1.0f : stToRatio ((1 - tight) * 0.1f * walkP[v]);
                    dly[v] = t == 17 ? k[1] * ms1 * (v ? 1.0f : 0.8f) : (1.0f + (1 - tight) * 30.0f * (0.5f + 0.5f * walkT[v])) * ms1;
                    pan[v] = (v ? 1.0f : -1.0f) * k[2] * 0.01f; gain[v] = dbToGain (t == 16 ? k[1] : k[0]) * 0.7f;
                }
                render (L, R, n, 2, 1.0f, win); break;
            }
            case 18:
            {
                const float d = (float) (divBeats ((int) std::lround (k[1])) * 60.0 / c.bpm * sr);
                const float r = stToRatio (k[0]); float pl, pr; panGains (k[2] * 0.01f, pl, pr);
                for (int i = 0; i < n; ++i)
                {
                    longD.push (0.5f * (L[i] + R[i]));
                    const float a = ans.process (longD.read (std::min (d, (float) (sr * 4.2))), r, win) * 0.8f;
                    L[i] += a * pl; R[i] += a * pr;
                }
                break;
            }
            case 19:
            {
                const float r = stToRatio (k[0]), f = stToRatio (k[1] - k[0]);
                float pl, pr, ql, qr; panGains (-k[2] * 0.005f, pl, pr); panGains (k[2] * 0.01f, ql, qr);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    const float d = pv.process (m, r, std::max (0.25f, r * f), 1.0f);
                    L[i] = m * pl + d * ql; R[i] = m * pr + d * qr;
                }
                break;
            }
            case 21:
            {
                const int nv = std::max (2, std::min (16, (int) std::lround (k[0])));
                for (int v = 0; v < nv; ++v)
                {
                    const float p = 2.0f * v / (nv - 1) - 1.0f;
                    ratio[v] = stToRatio (k[1] * 0.01f * p); dly[v] = (0.5f + 2.5f * (0.5f + 0.5f * rnd[v])) * ms1;
                    pan[v] = p * (v & 1 ? 1.0f : -1.0f) * k[2] * 0.01f; gain[v] = 1.3f / std::sqrt ((float) nv);
                }
                render (L, R, n, nv, 0.5f, win); break;
            }
            case 22:
            {
                ratio[0] = stToRatio (0.04f); dly[0] = k[2] * ms1; pan[0] = 0.2f; gain[0] = dbToGain (k[0]) * 2.0f;
                render (L, R, n, 1, 1.0f, win, true, k[1] * 0.01f); break;
            }
            case 24:
            {
                hf.set ([&] (Biquad& b) { b.highPass (sr, 5000, 0.707); });
                float pl, pr; panGains (k[2] * 0.01f, pl, pr);
                const float g = dbToGain (k[1]);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    float h = m, z = m; hf.process (h, z);
                    const float ratioHf = hfEnv.process (h) / (allEnv.process (m) + 1e-5f);
                    const float tg = ratioHf > 0.35f ? 1.0f - k[0] * 0.01f : 1.0f;
                    duckG = tg + 0.99f * (duckG - tg);
                    ms.push (m);
                    const float s = ms.voice (0, 1.002f, win, 12 * ms1) * duckG * g;
                    L[i] += s * pl; R[i] += s * pr;
                }
                break;
            }
            default: break;
        }
    }
};
} // namespace vf
