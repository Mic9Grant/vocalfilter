// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 7: Saturation, Distortion & Lo-Fi
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModSaturation : Module
{
    Biquad2 tone, pre, dc, shelf, split, splitH;
    OnePole nzL, nzR;
    DelayLine wL, wR;
    Env env;
    Stft stL, stR;
    double ph = 0, ph2 = 0, carrier = 0;
    float holdL = 0, holdR = 0, shPh = 0, dropG = 1, dropT = 0, popL = 0, popR = 0, rattle = 0;

    void prepare (double s, int) override
    {
        sr = s;
        wL.prepare ((int) (sr * 0.05)); wR.prepare ((int) (sr * 0.05));
        stL.prepare (1024); stR.prepare (1024);
        env.set (sr, 5, 100);
        reset();
    }
    void reset() override
    {
        tone.reset(); pre.reset(); dc.reset(); shelf.reset(); split.reset(); splitH.reset(); nzL.reset(); nzR.reset();
        wL.reset(); wR.reset(); env.reset(); stL.reset(); stR.reset();
        ph = ph2 = carrier = 0; holdL = holdR = 0; shPh = 0; dropG = 1; dropT = 0; popL = popR = 0; rattle = 0;
    }
    template <typename F> void shape (float* L, float* R, int n, F&& f, float toneHz, float outDb = 0.0f)
    {
        tone.set ([&] (Biquad& b) { b.lowPass (sr, toneHz, 0.707); });
        dc.set ([&] (Biquad& b) { b.highPass (sr, 15, 0.707); });
        const float og = dbToGain (outDb);
        for (int i = 0; i < n; ++i)
        {
            float a = f (L[i]), b = f (R[i]);
            dc.process (a, b); tone.process (a, b);
            L[i] = a * og; R[i] = b * og;
        }
    }
    void mp3Frame (std::complex<float>* s, int B, float quality, float bwHz, float warble)
    {
        float mx = 0;
        for (int k = 0; k < B; ++k) mx = std::max (mx, std::abs (s[k]));
        const float thr = mx * dbToGain (-(20.0f + quality * 0.5f));
        const int cut = (int) (bwHz / (float) sr * 2.0f * (float) (B - 1));
        const float step = mx * (0.12f - quality * 0.001f);
        for (int k = 0; k < B; ++k)
        {
            float m = std::abs (s[k]);
            if (k > cut || m < thr || rng.uni() < warble * 0.004f * (float) k / B) { s[k] = 0; continue; }
            m = std::round (m / std::max (step, 1e-9f)) * step;
            s[k] = std::polar (m, std::arg (s[k]));
        }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx&) override
    {
        const float g = dbToGain (k[0]);
        const float comp = 1.0f / std::sqrt (g);
        switch (t)
        {
            case 0: { const float b = k[2] * 0.01f; shape (L, R, n, [&] (float x) { return (fastTanh (x * g + b) - fastTanh (b)) * comp * 1.3f; }, k[1]); break; }
            case 1: { const float b = k[2] * 0.004f; shape (L, R, n, [&] (float x) { const float y = x * g + b; return (y > 0 ? fastTanh (y) : fastTanh (1.5f * y) / 1.5f) * comp * 1.3f; }, k[1]); break; }
            case 2:
            {
                const int sp = (int) std::lround (k[1]);
                const float lpf[3] = { 10000, 16000, 20000 }, bump[3] = { 100, 60, 45 };
                shelf.set ([&] (Biquad& b) { b.peak (sr, bump[sp], 1.0, k[2]); });
                for (int i = 0; i < n; ++i) shelf.process (L[i], R[i]);
                shape (L, R, n, [&] (float x) { return fastTanh (x * g * 0.8f) * comp * 1.25f; }, lpf[sp]);
                break;
            }
            case 3:
            {
                shelf.set ([&] (Biquad& b) { b.lowShelf (sr, 120, k[1]); });
                split.set ([&] (Biquad& b) { b.lowPass (sr, 250, 0.707); });
                for (int i = 0; i < n; ++i)
                {
                    shelf.process (L[i], R[i]);
                    float lo = L[i], lr = R[i]; split.process (lo, lr);
                    L[i] = L[i] - lo + fastTanh (lo * g) * comp; R[i] = R[i] - lr + fastTanh (lr * g) * comp;
                }
                shape (L, R, n, [&] (float x) { return x; }, k[2]);
                break;
            }
            case 4:
            {
                const int m = (int) std::lround (k[1]);
                if (m == 0) shelf.set ([&] (Biquad& b) { b.lowShelf (sr, 150, 2.0); });
                else if (m == 1) shelf.set ([&] (Biquad& b) { b.peak (sr, 1200, 0.8, 2.5); });
                else shelf.set ([&] (Biquad& b) { b.highShelf (sr, 8000, 2.0); });
                for (int i = 0; i < n; ++i) shelf.process (L[i], R[i]);
                const float ev = m == 0 ? 0.12f : 0.02f;
                shape (L, R, n, [&] (float x) { return (fastTanh (x * g + ev) - fastTanh (ev)) * comp * 1.2f; }, k[2]);
                break;
            }
            case 5:
                pre.set ([&] (Biquad& b) { b.highPass (sr, 200, 0.707); });
                for (int i = 0; i < n; ++i) pre.process (L[i], R[i]);
                shape (L, R, n, [&] (float x) { const float y = x * g; return y > 0 ? fastTanh (y) : fastTanh (y * 0.7f) / 0.7f * 0.9f; }, k[1], k[2]);
                break;
            case 6: shape (L, R, n, [&] (float x) { return hardClip (fastTanh (x * g * 3.0f) * 1.3f); }, k[1], k[2]); break;
            case 7: { const float o = k[1] * 0.01f; shape (L, R, n, [&] (float x) { return hardClip (fastTanh (lerp (x, std::fabs (x) * 1.5f, o) * g * 2.0f) * 1.2f) * 0.6f; }, k[2]); break; }
            case 8: shape (L, R, n, [&] (float x) { const float y = x * g; return (y > 0 ? 1.0f : -1.0f) * (1.0f - std::exp (-std::fabs (y))); }, k[1], k[2]); break;
            case 9: { const float sym = k[1] * 0.01f; shape (L, R, n, [&] (float x) { return std::sin (kPi * 0.5f * (x * g + sym * 0.5f)) * 0.7f; }, k[2]); break; }
            case 10:
            {
                const float a = k[0] * 0.01f, cv = k[1] * 0.01f * 4.0f;
                shape (L, R, n, [&] (float x) {
                    const float s = cv >= 0 ? (1 + cv) * x / (1 + cv * std::fabs (x)) : x + cv * 0.15f * (4 * x * x * x - 3 * x);
                    return lerp (x, s, a);
                }, k[2]);
                break;
            }
            case 11:
            {
                const float q = std::pow (2.0f, std::round (k[0]) - 1.0f), dth = k[1] * 0.01f / q;
                shape (L, R, n, [&] (float x) { return std::round ((x + rng.bi() * dth) * q) / q; }, k[2]);
                break;
            }
            case 12:
            {
                if (k[2] > 0.5f) { pre.set ([&] (Biquad& b) { b.lowPass (sr, k[0] * 0.45, 0.707); }); for (int i = 0; i < n; ++i) pre.process (L[i], R[i]); }
                for (int i = 0; i < n; ++i)
                {
                    shPh += k[0] / (float) sr * (1.0f + rng.bi() * k[1] * 0.005f);
                    if (shPh >= 1) { shPh -= 1; holdL = L[i]; holdR = R[i]; }
                    L[i] = holdL; R[i] = holdR;
                }
                break;
            }
            case 13:
            {
                pre.set ([&] (Biquad& b) { b.highPass (sr, 40, 0.707); });
                tone.set ([&] (Biquad& b) { b.lowPass (sr, k[2], 0.707); });
                nzL.setLP (sr, 4000); nzR.a = nzL.a;
                for (int i = 0; i < n; ++i)
                {
                    float cl = 0, cr = 0;
                    if (rng.uni() < k[0] * 0.00002f) cl = rng.bi() * 0.08f;
                    if (rng.uni() < k[0] * 0.00002f) cr = rng.bi() * 0.08f;
                    if (rng.uni() < k[1] * 0.0000015f) { popL = rng.bi() * 0.5f; popR = popL * 0.8f; }
                    popL *= 0.995f; popR *= 0.995f;
                    float a = L[i] + cl + popL + nzL.lp (rng.bi()) * 0.002f * k[0] * 0.01f;
                    float b = R[i] + cr + popR + nzR.lp (rng.bi()) * 0.002f * k[0] * 0.01f;
                    pre.process (a, b); tone.process (a, b);
                    L[i] = a; R[i] = b;
                }
                break;
            }
            case 14: case 15:
            {
                tone.set ([&] (Biquad& b) { b.lowPass (sr, t == 14 ? k[2] : 8000.0 - k[0] * 50.0, 0.707); });
                pre.set ([&] (Biquad& b) { b.highPass (sr, 60, 0.707); });
                const float wow = (t == 14 ? k[0] : k[0] * 0.4f) * 0.01f;
                const float hiss = (t == 14 ? k[1] : k[2]) * 0.01f * 0.004f;
                for (int i = 0; i < n; ++i)
                {
                    ph += 0.6 / sr; ph -= std::floor (ph); ph2 += 7.0 / sr; ph2 -= std::floor (ph2);
                    const float d = (2.0f + wow * (1.5f * std::sin (kTwoPi * (float) ph) + 0.3f * std::sin (kTwoPi * (float) ph2))) * 0.001f * (float) sr;
                    wL.push (L[i]); wR.push (R[i]);
                    float a = wL.read (d) + rng.bi() * hiss, b = wR.read (d) + rng.bi() * hiss;
                    if (t == 15)
                    {
                        if (dropT <= 0 && rng.uni() < k[1] * 0.000004f) dropT = (float) (sr * (0.01 + rng.uni() * 0.06));
                        const float tg = dropT > 0 ? 0.1f : 1.0f; dropT -= 1;
                        dropG = tg + 0.995f * (dropG - tg);
                        a = (a + wL.read (d + 0.0009f * (float) sr) * 0.3f) * dropG; b = (b + wR.read (d + 0.0011f * (float) sr) * 0.3f) * dropG;
                    }
                    pre.process (a, b); tone.process (a, b);
                    L[i] = fastTanh (a * 1.2f) / 1.1f; R[i] = fastTanh (b * 1.2f) / 1.1f;
                }
                break;
            }
            case 16:
            {
                const float q = k[0], bw = k[1], wb = k[2];
                for (int i = 0; i < n; ++i)
                {
                    L[i] = stL.process (L[i], [&] (std::complex<float>* s, int B) { mp3Frame (s, B, q, bw, wb); });
                    R[i] = stR.process (R[i], [&] (std::complex<float>* s, int B) { mp3Frame (s, B, q, bw, wb); });
                }
                break;
            }
            case 17:
            {
                split.set ([&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); });
                splitH.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                const float h = k[2] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    float lL = L[i], lR = R[i], hL = L[i], hR = R[i];
                    split.process (lL, lR); splitH.process (hL, hR);
                    L[i] = lL + lerp (hL, fastTanh (hL * g) * comp * 1.4f, 0.5f + h * 0.5f);
                    R[i] = lR + lerp (hR, fastTanh (hR * g) * comp * 1.4f, 0.5f + h * 0.5f);
                }
                break;
            }
            case 18:
            {
                tone.set ([&] (Biquad& b) { b.lowPass (sr, k[2], 0.707); });
                const float bl = k[1] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    float a = hardClip (fastTanh (L[i] * g) * 1.2f), b = hardClip (fastTanh (R[i] * g) * 1.2f);
                    tone.process (a, b);
                    L[i] += a * bl * 0.5f; R[i] += b * bl * 0.5f;
                }
                break;
            }
            case 19: { const float as = k[1] * 0.01f; shape (L, R, n, [&] (float x) { const float y = x * g; return (y > 0 ? fastTanh (y) : fastTanh (y * (1 + as * 2)) / (1 + as * 2)) * comp * 1.3f; }, k[2]); break; }
            case 20:
            {
                nzL.setLP (sr, k[1]); nzR.a = nzL.a;
                const float lvl = dbToGain (k[0]) * 3.0f, fol = k[2] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    const float e = clampf (env.process (0.5f * (L[i] + R[i])) * 8.0f, 0.0f, 1.0f);
                    const float a = lerp (1.0f, e, fol) * lvl;
                    L[i] += nzL.lp (rng.bi()) * a; R[i] += nzR.lp (rng.bi()) * a;
                }
                break;
            }
            case 21:
            {
                tone.set ([&] (Biquad& b) { b.lowPass (sr, k[2], 0.707); });
                for (int i = 0; i < n; ++i)
                {
                    carrier += k[0] / sr; carrier -= std::floor (carrier);
                    const float tri = 4.0f * std::fabs ((float) carrier - 0.5f) - 1.0f;
                    const float e = env.process (0.5f * (L[i] + R[i]));
                    float a = (L[i] * 4.0f > tri * e * 2.0f ? e : -e), b = (R[i] * 4.0f > tri * e * 2.0f ? e : -e);
                    tone.process (a, b);
                    L[i] = lerp (L[i], a * 1.5f, k[1] * 0.01f); R[i] = lerp (R[i], b * 1.5f, k[1] * 0.01f);
                }
                break;
            }
            case 22: { const bool full = k[0] > 0.5f; const float gg = dbToGain (k[1]); shape (L, R, n, [&] (float x) { const float y = x * gg; return full ? std::fabs (y) * 1.4f : std::max (y, 0.0f) * 1.8f; }, k[2]); break; }
            case 23:
            {
                const float thr = 0.6f - k[0] * 0.005f;
                tone.set ([&] (Biquad& b) { b.lowPass (sr, k[2], 0.707); });
                for (int i = 0; i < n; ++i)
                {
                    float a = L[i] * 2.0f, b = R[i] * 2.0f;
                    if (std::max (std::fabs (a), std::fabs (b)) > thr) rattle = 1.0f;
                    rattle *= 0.997f;
                    const float rz = rng.bi() * rattle * k[1] * 0.002f;
                    a = (a > 0 ? std::min (a, thr) : std::max (a, -thr * 1.3f)) + rz;
                    b = (b > 0 ? std::min (b, thr) : std::max (b, -thr * 1.3f)) + rz;
                    tone.process (a, b);
                    L[i] = a; R[i] = b;
                }
                break;
            }
            case 24:
            {
                pre.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                const float d = dbToGain (k[2]), a = k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    float h = L[i], hr = R[i]; pre.process (h, hr);
                    L[i] += fastTanh (h * d) * a * 0.6f; R[i] += fastTanh (hr * d) * a * 0.6f;
                }
                break;
            }
            default: break;
        }
    }
};
} // namespace vf
