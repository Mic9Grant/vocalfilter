// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 14: Psychoacoustic & Harmonic Enhancement
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModEnhance : Module
{
    Biquad2 f1, f2, f3, f4, kw1, kw2;
    Biquad fb, fbSc;
    Env fast, slow, scE, bandE;
    DelayLine dR;
    double shep = 0;
    double phs[8] {};
    float pw = 0;
    float g = 1, flipL = 1, prevL = 0, lvlDb = 0, gainDb = 0;
    Comp comp;

    void prepare (double s, int) override
    {
        sr = s; dR.prepare ((int) (sr * 0.005)); comp.prepare (sr);
        reset();
    }
    void reset() override
    {
        f1.reset(); f2.reset(); f3.reset(); f4.reset(); kw1.reset(); kw2.reset(); fb.reset(); fbSc.reset();
        fast.reset(); slow.reset(); scE.reset(); bandE.reset(); dR.reset(); comp.reset();
        shep = 0; for (auto& p : phs) p = 0; pw = 0; g = 1; flipL = 1; prevL = 0; lvlDb = -30; gainDb = 0;
    }
    bool needsPitch (int t) const override { return t == 22; }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        switch (t)
        {
            case 0: case 3: case 16:
            {
                f1.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                f2.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                const float a = k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    float hl = L[i], hr = R[i]; f1.process (hl, hr);
                    float el = fastTanh (hl * 4.0f + std::fabs (hl) * 2.0f), er = fastTanh (hr * 4.0f + std::fabs (hr) * 2.0f);
                    f2.process (el, er);
                    if (t == 16) { const float e = 0.5f * (el + er) * a * 0.5f; L[i] += e; R[i] -= e; }
                    else { L[i] += el * a * (t == 3 ? 0.35f : 0.25f); R[i] += er * a * (t == 3 ? 0.35f : 0.25f); }
                }
                break;
            }
            case 1:
            {
                f1.set ([&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); }); f2.set ([&] (Biquad& b) { b.lowPass (sr, 120, 0.707); });
                fast.set (sr, 5, 60);
                const float lv = dbToGain (k[0]);
                for (int i = 0; i < n; ++i)
                {
                    float lo = 0.5f * (L[i] + R[i]), z = lo; f1.process (lo, z);
                    if (prevL <= 0 && lo > 0) flipL = -flipL;
                    prevL = lo;
                    const float e = fast.process (lo);
                    float s = flipL * e * 2.0f, s2 = s; f2.process (s, s2);
                    L[i] += s * lv; R[i] += s * lv;
                }
                break;
            }
            case 2:
            {
                f1.set ([&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); });
                f2.set ([&] (Biquad& b) { b.bandPass (sr, k[1] * 3.0, 0.8); });
                const float a = k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    float lo = L[i], lr = R[i]; f1.process (lo, lr);
                    float hl = fastTanh (std::fabs (lo) * 6.0f), hr = fastTanh (std::fabs (lr) * 6.0f);
                    f2.process (hl, hr);
                    L[i] += hl * a * 0.5f - lo * a * 0.3f; R[i] += hr * a * 0.5f - lr * a * 0.3f;
                }
                break;
            }
            case 4: case 19: case 23:
            {
                const double fc = t == 4 ? 2800.0 : (t == 19 ? 3500.0 : 6000.0);
                fb.bandPass (sr, fc, 1.0);
                fast.set (sr, 1, t == 4 ? k[1] : 60.0f); slow.set (sr, 5, 120);
                float ratioDb = 0;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    const float b = fast.process (fb.process (m)), a = slow.process (m);
                    ratioDb = gainToDb (b + 1e-6f) - gainToDb (a + 1e-6f);
                    lvlDb = gainToDb (b + 1e-6f);
                }
                float gainT;
                if (t == 4) gainT = clampf (-12.0f - ratioDb, 0.0f, 9.0f) * k[0] * 0.01f;
                else if (t == 19) gainT = -clampf ((ratioDb + 8.0f) * 1.2f, 0.0f, k[0]);
                else gainT = -clampf ((lvlDb - k[1]) * 0.8f, 0.0f, k[0]);
                g = gainT + 0.6f * (g - gainT);
                if (t == 23) f1.set ([&] (Biquad& b) { b.highShelf (sr, 4000, g); });
                else f1.set ([&] (Biquad& b) { b.peak (sr, fc, 1.0, g); });
                for (int i = 0; i < n; ++i) f1.process (L[i], R[i]);
                break;
            }
            case 5: case 8: case 15:
            {
                const double lo = t == 8 ? 150.0 : (t == 15 ? 2000.0 : 500.0), hi = t == 8 ? 300.0 : (t == 15 ? 16000.0 : 3000.0);
                f1.set ([&] (Biquad& b) { b.highPass (sr, lo, 0.707); }); f2.set ([&] (Biquad& b) { b.lowPass (sr, hi, 0.707); });
                const float a = k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    float bl = L[i], br = R[i]; f1.process (bl, br); f2.process (bl, br);
                    const float d = t == 15 ? 3.0f : 2.0f;
                    const float sl = (t == 8 ? fastTanh (bl * d + 0.3f) - fastTanh (0.3f) : fastTanh (bl * d)) / d;
                    const float sr2 = (t == 8 ? fastTanh (br * d + 0.3f) - fastTanh (0.3f) : fastTanh (br * d)) / d;
                    L[i] += (sl - bl) * a * 2.0f; R[i] += (sr2 - br) * a * 2.0f;
                    if (t == 8) { L[i] += bl * a * 0.3f; R[i] += br * a * 0.3f; }
                }
                break;
            }
            case 6:
            {
                const float d = std::max (0.0f, 85.0f - k[0]);
                f1.set ([&] (Biquad& b) { b.lowShelf (sr, 100, d * 0.25, 0.7); }); f2.set ([&] (Biquad& b) { b.highShelf (sr, 8000, d * 0.1, 0.7); });
                for (int i = 0; i < n; ++i) { f1.process (L[i], R[i]); f2.process (L[i], R[i]); }
                break;
            }
            case 7: case 12:
            {
                f1.set ([&] (Biquad& b) { b.highPass (sr, t == 7 ? k[1] : 20.0, 0.707); });
                fast.set (sr, 0.3f, 15); slow.set (sr, 10, 150);
                for (int i = 0; i < n; ++i)
                {
                    float hl = L[i], hr = R[i]; f1.process (hl, hr);
                    const float x = std::max (std::fabs (hl), std::fabs (hr));
                    const float ratio = fast.process (x) / (slow.process (x) + 1e-6f);
                    if (t == 7) { const float gg = dbToGain (clampf ((ratio - 1.1f) * 6.0f, 0.0f, k[0])); L[i] += hl * (gg - 1); R[i] += hr * (gg - 1); }
                    else { const float gg = std::pow (clampf (ratio, 0.5f, 3.0f), k[0] * 0.01f * 0.7f); L[i] *= gg; R[i] *= gg; }
                }
                break;
            }
            case 9: case 24:
            {
                const float a = t == 9 ? k[0] * 0.01f : k[0] * 0.01f;
                if (t == 24 || a >= 0)
                {
                    f1.set ([&] (Biquad& b) { b.lowShelf (sr, 160, 4.0 * a, 0.7); }); f2.set ([&] (Biquad& b) { b.peak (sr, 4000, 0.9, 3.0 * a); });
                    f3.set ([&] (Biquad& b) { b.highShelf (sr, 12000, (t == 24 ? 2.0 : 1.0) * a, 0.7); });
                }
                else
                {
                    f1.set ([&] (Biquad& b) { b.lowShelf (sr, 200, 4.0 * a, 0.7); }); f2.set ([&] (Biquad& b) { b.peak (sr, 3000, 0.9, 3.0 * a); });
                    f3.set ([&] (Biquad& b) { b.lowPass (sr, 20000.0 * std::pow (0.3, -a), 0.707); });
                }
                if (t == 24) comp.setTimes (5, 120);
                for (int i = 0; i < n; ++i)
                {
                    f1.process (L[i], R[i]); f2.process (L[i], R[i]); f3.process (L[i], R[i]);
                    if (t == 24)
                    {
                        const float lv = gainToDb (std::max (std::fabs (L[i]), std::fabs (R[i])));
                        const float gg = dbToGain (comp.smooth (Comp::computer (lv, -24, 2.0f, 6)) * a);
                        L[i] *= gg; R[i] *= gg;
                    }
                }
                break;
            }
            case 10:
            {
                fbSc.bandPass (sr, k[1], 1.0);
                scE.set (sr, 5, 150);
                float e = 0;
                for (int i = 0; i < n; ++i) e = scE.process (c.scL != nullptr ? fbSc.process (0.5f * (c.scL[i] + c.scR[i])) : 0.0f);
                const float boost = c.scL != nullptr ? clampf ((gainToDb (e + 1e-6f) + 40.0f) / 30.0f, 0.0f, 1.0f) * k[0] : k[0] * 0.3f;
                g = boost + 0.7f * (g - boost);
                f1.set ([&] (Biquad& b) { b.peak (sr, k[1], 1.0, g); });
                for (int i = 0; i < n; ++i) f1.process (L[i], R[i]);
                break;
            }
            case 11:
            {
                fast.set (sr, 5, 80);
                float e = 0;
                for (int i = 0; i < n; ++i) e = fast.process (0.5f * (L[i] + R[i]));
                const float tg = clampf ((gainToDb (e + 1e-6f) + 40.0f) / 20.0f, 0.0f, 1.0f) * k[0];
                g = tg + 0.7f * (g - tg);
                f1.set ([&] (Biquad& b) { b.peak (sr, k[1], 2.5, g); });
                for (int i = 0; i < n; ++i) f1.process (L[i], R[i]);
                break;
            }
            case 13:
            {
                kw1.set ([&] (Biquad& b) { b.highShelf (sr, 1500, 4.0, 1.0); }); kw2.set ([&] (Biquad& b) { b.highPass (sr, 38, 0.5); });
                const float a = std::exp (-1.0f / (float) (sr * 0.4)), sp = coefFromMs (sr, k[1]);
                for (int i = 0; i < n; ++i)
                {
                    float wl = L[i], wr = R[i]; kw1.process (wl, wr); kw2.process (wl, wr);
                    const float p = wl * wl + wr * wr;
                    pw = lerp (p, pw, a);
                    lvlDb = 10.0f * std::log10 (std::max (1e-10f, pw));
                    const float tgt = lvlDb < -60.0f ? gainDb : clampf (k[0] - (lvlDb - 0.691f), -18.0f, 18.0f);
                    gainDb = tgt + sp * (gainDb - tgt);
                    const float gg = dbToGain (gainDb); L[i] *= gg; R[i] *= gg;
                }
                break;
            }
            case 14:
            {
                const float lv = dbToGain (k[1]), dir = k[2] > 0.5f ? -1.0f : 1.0f;
                const float base = midiToHz (24.0f + (float) c.key);
                for (int i = 0; i < n; ++i)
                {
                    shep += dir * k[0] / sr;
                    if (shep >= 1.0) { shep -= 1.0; for (int o = 7; o > 0; --o) phs[o] = phs[o - 1]; phs[0] = 0; }
                    if (shep < 0.0) { shep += 1.0; for (int o = 0; o < 7; ++o) phs[o] = phs[o + 1]; phs[7] = 0; }
                    float s = 0;
                    for (int o = 0; o < 8; ++o)
                    {
                        const float oct = (float) o + (float) shep;
                        const float f = base * std::pow (2.0f, oct);
                        const float amp = std::exp (-std::pow ((oct - 4.0f) / 1.6f, 2.0f));
                        // phase accumulation by octave index keeps glides continuous
                        phs[o] += f / sr; phs[o] -= std::floor (phs[o]);
                        s += std::sin (kTwoPi * (float) phs[o]) * amp;
                    }
                    L[i] += s * lv * 0.25f; R[i] += s * lv * 0.25f;
                }
                break;
            }
            case 17:
            {
                f1.set ([&] (Biquad& b) { b.peak (sr, 3000, 0.8, 2.0 * k[0] * 0.01); });
                const float f = 1.0f - k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    float m = 0.5f * (L[i] + R[i]), z = m; const float s = 0.5f * (L[i] - R[i]) * f;
                    f1.process (m, z);
                    L[i] = m + s; R[i] = m - s;
                }
                break;
            }
            case 18:
            {
                f1.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                comp.setTimes (2, 80);
                const float a = k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    float hl = L[i], hr = R[i]; f1.process (hl, hr);
                    const float lv = gainToDb (std::max (std::fabs (hl), std::fabs (hr)));
                    const float up = lv < -30 && lv > -80 ? std::min (12.0f, (-30.0f - lv) * 0.5f) : 0.0f;
                    const float gg = dbToGain (up * a) * (1.0f + a * 0.8f) - 1.0f;
                    L[i] += hl * gg; R[i] += hr * gg;
                }
                break;
            }
            case 20:
            {
                f1.set ([&] (Biquad& b) { b.peak (sr, 3000, 1.2, 4.0 * k[0] * 0.01); });
                for (int i = 0; i < n; ++i)
                {
                    f1.process (L[i], R[i]);
                    dR.push (R[i]);
                    R[i] = lerp (R[i], dR.read (0.0003f * (float) sr), k[0] * 0.005f);
                }
                break;
            }
            case 21:
            {
                const float d = dbToGain (k[1]);
                fast.set (sr, 2, 100);
                for (int i = 0; i < n; ++i)
                {
                    const float e = gainToDb (fast.process (std::max (std::fabs (L[i]), std::fabs (R[i]))));
                    const float amt = clampf ((e - k[0]) / 12.0f, 0.0f, 1.0f);
                    L[i] = lerp (L[i], fastTanh (L[i] * d) / std::sqrt (d), amt); R[i] = lerp (R[i], fastTanh (R[i] * d) / std::sqrt (d), amt);
                }
                break;
            }
            case 22:
            {
                const float f0 = c.voiced ? c.pitchHz : 0.0f;
                if (f0 > 50) fb.bandPass (sr, f0, k[1]);
                const float gg = dbToGain (k[0]) - 1.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float b = f0 > 50 ? fb.process (0.5f * (L[i] + R[i])) : 0.0f;
                    L[i] += b * gg; R[i] += b * gg;
                }
                break;
            }
            default: break;
        }
    }
};
} // namespace vf
