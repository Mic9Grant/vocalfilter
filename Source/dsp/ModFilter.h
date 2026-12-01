// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 2: Equalization & Filtering
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModFilter : Module
{
    Biquad2 st[6];
    Biquad detL, detR;
    Env det, det2;
    Svf svL, svR, fL[3], fR[3];
    DelayLine combL, combR;
    OnePole dampL, dampR;
    double lfo = 0;
    float dynGain = 0;
    // linear-phase FIR
    static constexpr int kTaps = 255;
    std::vector<float> fir, hisL, hisR;
    int hpos = 0;
    float lastLin[3] = { 99, 99, 99 };
    Fft fft;
    std::vector<std::complex<float>> fbuf;

    void prepare (double s, int) override
    {
        sr = s;
        combL.prepare ((int) (sr / 40) + 8); combR.prepare ((int) (sr / 40) + 8);
        fir.assign (kTaps, 0); hisL.assign (kTaps, 0); hisR.assign (kTaps, 0);
        fft.prepare (512); fbuf.assign (512, {});
        det.set (sr, 5, 80); det2.set (sr, 5, 80);
        reset();
    }
    void reset() override
    {
        for (auto& b : st) b.reset();
        detL.reset(); detR.reset(); det.reset(); det2.reset(); svL.reset(); svR.reset();
        for (int i = 0; i < 3; ++i) { fL[i].reset(); fR[i].reset(); }
        combL.reset(); combR.reset(); dampL.reset(); dampR.reset();
        std::fill (hisL.begin(), hisL.end(), 0.0f); std::fill (hisR.begin(), hisR.end(), 0.0f);
        hpos = 0; lfo = 0; dynGain = 0; lastLin[0] = 99;
    }

    template <typename F> void S (int i, F&& f) { st[i].set (f); }
    int runStages (float* L, float* R, int n, int ns)
    {
        for (int i = 0; i < n; ++i) for (int s = 0; s < ns; ++s) st[s].process (L[i], R[i]);
        return ns;
    }
    static float magAt (const Biquad& b, double w)
    {
        const std::complex<double> z = std::polar (1.0, -w), z2 = z * z;
        const auto num = (double) b.b0 + (double) b.b1 * z + (double) b.b2 * z2;
        const auto den = 1.0 + (double) b.a1 * z + (double) b.a2 * z2;
        return (float) std::abs (num / den);
    }
    void designLinear (float lo, float mid, float hi)
    {
        Biquad a, b, c;
        a.lowShelf (sr, 200, lo); b.peak (sr, 1000, 0.7, mid); c.highShelf (sr, 5000, hi);
        const int M = 512;
        for (int k = 0; k <= M / 2; ++k)
        {
            const double w = 2.0 * 3.141592653589793 * k / M;
            const float m = magAt (a, w) * magAt (b, w) * magAt (c, w);
            // linear phase: delay of (kTaps-1)/2 samples
            fbuf[(size_t) k] = std::polar (m, (float) (-w * (kTaps - 1) * 0.5));
            if (k > 0 && k < M / 2) fbuf[(size_t) (M - k)] = std::conj (fbuf[(size_t) k]);
        }
        fft.transform (fbuf.data(), true);
        for (int i = 0; i < kTaps; ++i)
        {
            const float wdw = 0.5f - 0.5f * std::cos (kTwoPi * (float) (i + 1) / (float) (kTaps + 1));
            fir[(size_t) i] = fbuf[(size_t) i].real() * wdw;
        }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx&) override
    {
        switch (t)
        {
            case 0: case 1:
            {
                const int ns = std::max (1, std::min (4, (int) std::lround (k[1])));
                for (int s = 0; s < ns; ++s)
                {
                    const double q = s == ns - 1 ? 0.707 * (1.0 + k[2] * 0.04) : 0.707;
                    if (t == 0) S (s, [&] (Biquad& b) { b.highPass (sr, k[0], q); });
                    else S (s, [&] (Biquad& b) { b.lowPass (sr, k[0], q); });
                }
                runStages (L, R, n, ns);
                break;
            }
            case 2:
            {
                S (0, [&] (Biquad& b) { b.bandPass (sr, k[0], k[1]); });
                const float g = dbToGain (k[2]);
                for (int i = 0; i < n; ++i) { st[0].process (L[i], R[i]); L[i] *= g; R[i] *= g; }
                break;
            }
            case 3:
            {
                S (0, [&] (Biquad& b) { b.highPass (sr, k[0], 0.707); }); S (1, [&] (Biquad& b) { b.highPass (sr, k[0], 0.707); });
                S (2, [&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); }); S (3, [&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); });
                const float d = 1.0f + k[2] * 0.08f;
                for (int i = 0; i < n; ++i)
                {
                    for (int s = 0; s < 4; ++s) st[s].process (L[i], R[i]);
                    L[i] = softClip (L[i] * d) / std::sqrt (d) * 1.5f; R[i] = softClip (R[i] * d) / std::sqrt (d) * 1.5f;
                }
                break;
            }
            case 4:
            {
                S (0, [&] (Biquad& b) { b.highPass (sr, 500, 0.9); }); S (1, [&] (Biquad& b) { b.lowPass (sr, 4500, 0.9); });
                S (2, [&] (Biquad& b) { b.peak (sr, k[1], 1.5, k[2]); }); S (3, [&] (Biquad& b) { b.highPass (sr, 450, 0.707); });
                const float d = 1.0f + k[0] * 0.25f;
                for (int i = 0; i < n; ++i)
                {
                    for (int s = 0; s < 4; ++s) st[s].process (L[i], R[i]);
                    L[i] = hardClip (L[i] * d, 0.6f) * 1.2f; R[i] = hardClip (R[i] * d, 0.6f) * 1.2f;
                }
                break;
            }
            case 5:
            {
                S (0, [&] (Biquad& b) { b.highPass (sr, 200, 0.707); }); S (1, [&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); });
                S (2, [&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); }); S (3, [&] (Biquad& b) { b.peak (sr, 2000, 2.0, k[0]); });
                const float nz = k[2] * 0.0004f;
                for (int i = 0; i < n; ++i)
                {
                    L[i] += rng.bi() * nz; R[i] += rng.bi() * nz;
                    for (int s = 0; s < 4; ++s) st[s].process (L[i], R[i]);
                    L[i] = softClip (L[i] * 1.5f); R[i] = softClip (R[i] * 1.5f);
                }
                break;
            }
            case 6: S (0, [&] (Biquad& b) { b.peak (sr, k[0], k[2], k[1]); }); runStages (L, R, n, 1); break;
            case 7: case 19:
            {
                const double q = t == 7 ? 1.4 : 4.0;
                detL.bandPass (sr, k[0], q);
                for (int i = 0; i < n; ++i) det.process (detL.process (0.5f * (L[i] + R[i])));
                const float lvl = gainToDb (det.v * 1.4f);
                float tgt;
                if (t == 7) tgt = k[2] * clampf ((lvl - k[1]) / 12.0f, 0.0f, 1.0f);
                else tgt = -k[2] * clampf ((lvl - k[1]) / 9.0f, 0.0f, 1.0f);
                dynGain = tgt + 0.6f * (dynGain - tgt);
                S (0, [&] (Biquad& b) { b.peak (sr, k[0], q, dynGain); });
                runStages (L, R, n, 1);
                break;
            }
            case 8:
            {
                if (std::fabs (k[0] - lastLin[0]) > 0.01f || std::fabs (k[1] - lastLin[1]) > 0.01f || std::fabs (k[2] - lastLin[2]) > 0.01f)
                { designLinear (k[0], k[1], k[2]); lastLin[0] = k[0]; lastLin[1] = k[1]; lastLin[2] = k[2]; }
                for (int i = 0; i < n; ++i)
                {
                    hisL[(size_t) hpos] = L[i]; hisR[(size_t) hpos] = R[i];
                    float a = 0, b = 0;
                    int idx = hpos;
                    for (int j = 0; j < kTaps; ++j)
                    {
                        a += fir[(size_t) j] * hisL[(size_t) idx]; b += fir[(size_t) j] * hisR[(size_t) idx];
                        if (--idx < 0) idx = kTaps - 1;
                    }
                    hpos = (hpos + 1) % kTaps;
                    L[i] = a; R[i] = b;
                }
                break;
            }
            case 9:
                S (0, [&] (Biquad& b) { b.lowShelf (sr, 200, k[0]); }); S (1, [&] (Biquad& b) { b.peak (sr, 1000, 0.7, k[1]); });
                S (2, [&] (Biquad& b) { b.highShelf (sr, 5000, k[2]); }); runStages (L, R, n, 3); break;
            case 10:
                S (0, [&] (Biquad& b) { b.peak (sr, 125, 1.0, k[0]); }); S (1, [&] (Biquad& b) { b.peak (sr, 1000, 1.0, k[1]); });
                S (2, [&] (Biquad& b) { b.peak (sr, 8000, 1.0, k[2]); }); runStages (L, R, n, 3); break;
            case 11:
            {
                S (0, [&] (Biquad& b) { b.lowShelf (sr, k[1], -k[0] * 0.5, 0.5); });
                S (1, [&] (Biquad& b) { b.highShelf (sr, k[1], k[0] * 0.5, 0.5); });
                runStages (L, R, n, 2);
                const float g = dbToGain (k[2]);
                for (int i = 0; i < n; ++i) { L[i] *= g; R[i] *= g; }
                break;
            }
            case 12:
                S (0, [&] (Biquad& b) { b.lowShelf (sr, k[0], k[1], 0.7); }); S (1, [&] (Biquad& b) { b.peak (sr, k[0] * 2.5, 0.8, -k[2]); });
                runStages (L, R, n, 2); break;
            case 13:
                S (0, [&] (Biquad& b) { b.lowShelf (sr, 100.0 * k[2], k[0], 0.4); }); S (1, [&] (Biquad& b) { b.highShelf (sr, 10000.0 / k[2], k[1], 0.4); });
                runStages (L, R, n, 2); break;
            case 14: S (0, [&] (Biquad& b) { b.highShelf (sr, k[1], k[0], k[2]); }); runStages (L, R, n, 1); break;
            case 15: S (0, [&] (Biquad& b) { b.lowShelf (sr, k[1], -k[0], 0.8); }); runStages (L, R, n, 1); break;
            case 16: S (0, [&] (Biquad& b) { b.peak (sr, k[1], k[2], -k[0]); }); runStages (L, R, n, 1); break;
            case 17: S (0, [&] (Biquad& b) { b.peak (sr, k[1], k[2], k[0]); }); runStages (L, R, n, 1); break;
            case 18: S (0, [&] (Biquad& b) { b.peak (sr, k[0], k[1], k[2]); }); runStages (L, R, n, 1); break;
            case 20:
            {
                static const float F[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
                float pos = k[0];
                if (k[2] > 0.001f) { lfo += k[2] * n / sr; lfo -= std::floor (lfo); pos = 2.0f - 2.0f * std::cos (kTwoPi * (float) lfo); }
                pos = clampf (pos, 0.0f, 4.0f);
                const int a = std::min (3, (int) pos); const float fr = pos - (float) a;
                const float q = 4.0f + k[1] * 0.16f, gains[3] = { 1.0f, 0.7f, 0.45f };
                for (int f = 0; f < 3; ++f)
                {
                    const float hz = lerp (F[a][f], F[a + 1][f], fr);
                    fL[f].set (sr, hz, q); fR[f].set (sr, hz, q);
                }
                for (int i = 0; i < n; ++i)
                {
                    float ol = 0, orr = 0;
                    for (int f = 0; f < 3; ++f) { fL[f].process (L[i]); fR[f].process (R[i]); ol += fL[f].bp * gains[f]; orr += fR[f].bp * gains[f]; }
                    L[i] = ol * 2.0f; R[i] = orr * 2.0f;
                }
                break;
            }
            case 21:
            {
                const float d = (float) sr / k[0], fb = k[1] * 0.01f;
                dampL.setLP (sr, 20000.0 * std::pow (0.05, k[2] * 0.01)); dampR.a = dampL.a;
                for (int i = 0; i < n; ++i)
                {
                    const float yl = L[i] + fb * dampL.lp (combL.read (d - 1)), yr = R[i] + fb * dampR.lp (combR.read (d - 1));
                    combL.push (softClip (yl)); combR.push (softClip (yr));
                    L[i] = yl * (1.0f - std::fabs (fb) * 0.5f); R[i] = yr * (1.0f - std::fabs (fb) * 0.5f);
                }
                break;
            }
            case 22:
            {
                const int ns = std::max (1, std::min (6, (int) std::lround (k[1])));
                for (int s = 0; s < ns; ++s) S (s, [&] (Biquad& b) { b.allPass (sr, k[0], 0.7); });
                runStages (L, R, n, ns);
                break;
            }
            case 23:
            {
                det.set (sr, 3, 120);
                const float q = 0.8f + k[2] * 0.09f;
                for (int i = 0; i < n; ++i)
                {
                    const float e = det.process (0.5f * (L[i] + R[i]));
                    const float f = clampf (k[1] * std::pow (2.0f, std::min (5.0f, e * k[0] * 0.15f)), 50.0f, (float) sr * 0.45f);
                    svL.set (sr, f, q); svR.g = svL.g; svR.k = svL.k;
                    svL.process (L[i]); svR.process (R[i]);
                    L[i] = svL.bp * 1.6f; R[i] = svR.bp * 1.6f;
                }
                break;
            }
            case 24:
            {
                const float q = 0.7f + k[2] * 0.1f;
                for (int i = 0; i < n; ++i)
                {
                    lfo += k[0] / sr; if (lfo >= 1) lfo -= 1;
                    const float f = clampf (1000.0f * std::pow (2.0f, k[1] * 0.5f * std::sin (kTwoPi * (float) lfo)), 40.0f, (float) sr * 0.45f);
                    svL.set (sr, f, q); svR.g = svL.g; svR.k = svL.k;
                    svL.process (L[i]); svR.process (R[i]);
                    L[i] = svL.lp; R[i] = svR.lp;
                }
                break;
            }
            default: break;
        }
    }
};
} // namespace vf
