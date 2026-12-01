// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 13: Audio Restoration & Cleanup
#pragma once
#include "ModSpectral.h"

namespace vf
{
struct ModRestore : Module
{
    StereoStft st;
    int B = 1025;
    std::vector<float> noise[2], gainS[2], late[2], learnAcc[2];
    float learnFrames = 0;
    bool learnedRoom = false, learnedNoise = false;
    Biquad2 det, band, band2, notch[40], hp;
    Biquad detB, detB2, detB3;
    Env fast, slow, fast2, slow2;
    Hilbert hL, hR;
    GrainShifter gL, gR;
    DelayLine dL, dR;
    float g = 1, g2 = 1, hold = 0, slowPitch = 0;
    float medL[5] {}, medR[5] {};
    int medCount = 0, clickHold = 0;
    float runMaxL = 0.5f;
    int lastType = -1;

    void prepare (double s, int) override
    {
        sr = s;
        st.prepare (sr > 60000 ? 4096 : 2048); B = st.bins();
        for (int c = 0; c < 2; ++c) { noise[c].assign ((size_t) B, 0); gainS[c].assign ((size_t) B, 1); late[c].assign ((size_t) B, 0); learnAcc[c].assign ((size_t) B, 0); }
        gL.prepare (sr); gR.prepare (sr);
        dL.prepare ((int) (sr * 0.01)); dR.prepare ((int) (sr * 0.01));
        reset();
    }
    void reset() override
    {
        st.reset();
        for (int c = 0; c < 2; ++c) { std::fill (gainS[c].begin(), gainS[c].end(), 1.0f); std::fill (late[c].begin(), late[c].end(), 0.0f); }
        det.reset(); band.reset(); band2.reset(); for (auto& n : notch) n.reset(); hp.reset();
        detB.reset(); detB2.reset(); detB3.reset(); fast.reset(); slow.reset(); fast2.reset(); slow2.reset();
        hL.reset(); hR.reset(); gL.reset(); gR.reset(); dL.reset(); dR.reset();
        g = g2 = 1; hold = 0; slowPitch = 0; medCount = 0; clickHold = 0;
        for (int i = 0; i < 5; ++i) medL[i] = medR[i] = 0;
    }
    bool needsPitch (int t) const override { return t == 20; }
    static float med3 (float a, float b, float c) { return std::max (std::min (a, b), std::min (std::max (a, b), c)); }
    static float med5 (const float* v) { float t[5]; std::copy (v, v + 5, t); std::nth_element (t, t + 2, t + 5); return t[2]; }

    void spectral (float* L, float* R, int n, int t, const float* k, Ctx& c)
    {
        const bool hasSc = c.scL != nullptr && t == 15;
        const float hopSec = (float) st.hop / (float) sr;
        for (int i = 0; i < n; ++i)
        {
            const float sc = hasSc ? 0.5f * (c.scL[i] + c.scR[i]) : 0.0f;
            st.process (L[i], R[i], sc, hasSc, [&] (std::complex<float>* a, std::complex<float>* b, std::complex<float>* s, int nb)
            {
                std::complex<float>* S[2] = { a, b };
                float frameE = 0;
                for (int kk = 0; kk < nb; ++kk) frameE += std::norm (a[kk]) + std::norm (b[kk]);
                const float frameDb = gainToDb (std::sqrt (frameE / (float) nb) / ((float) st.N * 0.25f)) + 30.0f;
                for (int ch = 0; ch < 2; ++ch)
                    for (int kk = 0; kk < nb; ++kk)
                    {
                        const float m = std::abs (S[ch][kk]);
                        float gg = 1.0f;
                        switch (t)
                        {
                            case 7:
                            {
                                const float a2 = std::exp (-hopSec * 1000.0f / k[1]);
                                const float est = late[ch][(size_t) kk] * a2;
                                gg = std::max (0.1f, 1.0f - k[0] * 0.012f * est / (m + 1e-9f));
                                late[ch][(size_t) kk] = std::max (est, m * 0.5f);
                                break;
                            }
                            case 8: case 9: case 21:
                            {
                                float& nz = noise[ch][(size_t) kk];
                                if (t == 8 && k[1] > 0.5f) { nz = lerp (m, nz, 0.9f); learnedNoise = true; break; }
                                if (t == 9 || t == 21)
                                {
                                    const float rise = 1.0f + (t == 21 ? 0.002f : k[1] * 0.0002f);
                                    nz = std::min (nz * rise + 1e-7f, std::max (m, 1e-9f));
                                }
                                const float red = t == 21 ? 25.0f * k[0] * 0.01f : k[0];
                                const float floorG = dbToGain (-red);
                                const float snr = m / (nz * 1.8f + 1e-9f);
                                float tg = clampf (1.0f - 1.0f / (snr * snr + 1e-9f), floorG, 1.0f);
                                if (t == 21) { const float f = (float) kk * (float) sr / (float) st.N; if (f < 120 || f > 8000) tg *= 1.0f - k[0] * 0.007f; }
                                const float smth = t == 8 ? k[2] * 0.009f : 0.6f;
                                gainS[ch][(size_t) kk] = lerp (tg, gainS[ch][(size_t) kk], smth);
                                gg = gainS[ch][(size_t) kk];
                                break;
                            }
                            case 15:
                                if (s != nullptr) { const float sm = std::abs (s[kk]); gg = std::max (0.05f, 1.0f - k[0] * 0.015f * sm / (m + 1e-9f)); }
                                break;
                            case 22:
                            {
                                if (k[0] > 0.5f) { learnAcc[ch][(size_t) kk] = lerp (m, learnAcc[ch][(size_t) kk], 0.9f); learnedRoom = true; break; }
                                if (learnedRoom && frameDb < k[2] + 30.0f)
                                {
                                    S[ch][kk] += std::polar (learnAcc[ch][(size_t) kk] * dbToGain (k[1] + 50.0f) * 0.1f, rng.uni() * kTwoPi);
                                }
                                break;
                            }
                            default: break;
                        }
                        S[ch][kk] *= gg;
                    }
            });
        }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        if (t != lastType) { lastType = t; reset(); }
        switch (t)
        {
            case 0: case 1:
            {
                det.set ([&] (Biquad& b) { b.bandPass (sr, k[2], 1.5); });
                band.set ([&] (Biquad& b) { b.highPass (sr, k[2] * 0.66, 0.707); });
                fast.set (sr, 0.5f, 60);
                for (int i = 0; i < n; ++i)
                {
                    float a = L[i], z = R[i]; det.process (a, z);
                    const float lvl = gainToDb (fast.process (std::max (std::fabs (a), std::fabs (z))) * 1.4f);
                    const float tg = dbToGain (-std::min (k[1], std::max (0.0f, (lvl - k[0]) * 0.7f)));
                    g = tg + (tg < g ? 0.3f : 0.995f) * (g - tg);
                    if (t == 0) { L[i] *= g; R[i] *= g; }
                    else { float hl = L[i], hr = R[i]; band.process (hl, hr); L[i] = L[i] - hl + hl * g; R[i] = R[i] - hr + hr * g; }
                }
                break;
            }
            case 2: case 13:
            {
                band.set ([&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); }); band2.set ([&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); });
                hp.set ([&] (Biquad& b) { b.highPass (sr, t == 13 ? 60.0 : 20.0, 0.707); });
                fast.set (sr, 1, 80); slow.set (sr, 50, 400);
                for (int i = 0; i < n; ++i)
                {
                    float lo = L[i], lr = R[i]; band.process (lo, lr); band2.process (lo, lr);
                    const float e = fast.process (std::max (std::fabs (lo), std::fabs (lr)));
                    float amt;
                    if (t == 2) amt = clampf ((gainToDb (e) - k[0]) / 10.0f, 0.0f, 1.0f) * k[2];
                    else { const float s = slow.process (e); amt = clampf ((e / (s + 1e-6f) - 1.0f), 0.0f, 1.0f) * 24.0f * k[0] * 0.01f + k[0] * 0.06f; }
                    const float tg = dbToGain (-amt);
                    g = tg + (tg < g ? 0.5f : 0.998f) * (g - tg);
                    L[i] = L[i] - lo + lo * g; R[i] = R[i] - lr + lr * g;
                    hp.process (L[i], R[i]);
                }
                break;
            }
            case 3: case 14: case 24:
            {
                const double f = t == 3 ? 2000.0 : (t == 14 ? 1000.0 : k[1]);
                band.set ([&] (Biquad& b) { b.highPass (sr, f, 0.707); });
                fast.set (sr, 0.2f, 5); slow.set (sr, 10, 120);
                for (int i = 0; i < n; ++i)
                {
                    float hl = L[i], hr = R[i]; band.process (hl, hr);
                    const float x = std::max (std::fabs (hl), std::fabs (hr));
                    const float fe = fast.process (x), se = slow.process (x);
                    const float ratio = fe / (se + 1e-6f);
                    float tg;
                    if (t == 24) tg = dbToGain (clampf ((ratio - 1.2f) * 4.0f, 0.0f, k[0]));
                    else
                    {
                        const float sens = t == 3 ? 4.5f - k[0] * 0.03f : 3.5f - k[0] * 0.02f;
                        const float range = t == 3 ? k[1] : 18.0f * k[0] * 0.01f;
                        tg = ratio > sens ? dbToGain (-range) : 1.0f;
                    }
                    g = tg + (tg < g ? 0.2f : 0.997f) * (g - tg);
                    L[i] = L[i] - hl + hl * g; R[i] = R[i] - hr + hr * g;
                }
                break;
            }
            case 4: case 5:
            {
                band.set ([&] (Biquad& b) { b.highPass (sr, 3000, 0.707); });
                slow.set (sr, 5, 50);
                const float thr = 8.0f - k[0] * 0.06f;
                for (int i = 0; i < n; ++i)
                {
                    for (int m = 0; m < 4; ++m) { medL[m] = medL[m + 1]; medR[m] = medR[m + 1]; }
                    medL[4] = L[i]; medR[4] = R[i];
                    dL.push (L[i]); dR.push (R[i]);
                    if (t == 4)
                    {
                        const float pred = 2.0f * medL[3] - medL[2];
                        const float err = std::fabs (medL[4] - pred), lvl = slow.process (L[i]) + 1e-4f;
                        if (err > thr * lvl * 4.0f) clickHold = 32;
                        if (clickHold > 0) { --clickHold; L[i] = med5 (medL); R[i] = med5 (medR); }
                        else { L[i] = medL[2]; R[i] = medR[2]; }
                    }
                    else
                    {
                        float hl = medL[2], hr = medR[2], zz = hl;
                        (void) zz;
                        float h1 = medL[1], h2 = medL[3];
                        const float ml = med3 (h1, hl, h2), mr = med3 (medR[1], hr, medR[3]);
                        float a = medL[2], b = medR[2];
                        L[i] = lerp (a, ml, k[0] * 0.01f); R[i] = lerp (b, mr, k[0] * 0.01f);
                        band.process (a, b);
                    }
                }
                break;
            }
            case 6:
            {
                band.set ([&] (Biquad& b) { b.highPass (sr, 4000, 0.707); });
                fast.set (sr, 3, 80); fast2.set (sr, 3, 80);
                for (int i = 0; i < n; ++i)
                {
                    float hl = L[i], hr = R[i]; band.process (hl, hr);
                    const float e = fast.process (0.5f * (L[i] + R[i])), h = fast2.process (0.5f * (hl + hr));
                    const bool breath = gainToDb (e) < k[0] && gainToDb (e) > -75.0f && h / (e + 1e-6f) > 0.25f;
                    const float tg = breath ? dbToGain (-k[1]) : 1.0f;
                    g = tg + 0.995f * (g - tg);
                    L[i] *= g; R[i] *= g;
                }
                break;
            }
            case 7: case 8: case 9: case 15: case 21: case 22: spectral (L, R, n, t, k, c); break;
            case 10: case 11:
            {
                const float base = k[0] > 0.5f ? 60.0f : 50.0f;
                const int nh = std::max (1, std::min (40, (int) std::lround (k[1])));
                for (int h = 0; h < nh; ++h)
                {
                    const double f = base * (h + 1);
                    if (f > sr * 0.45) break;
                    notch[h].set ([&] (Biquad& b) { b.peak (sr, f, t == 10 ? 30.0 : 15.0, -k[2]); });
                }
                for (int i = 0; i < n; ++i) for (int h = 0; h < nh && base * (h + 1) < sr * 0.45; ++h) notch[h].process (L[i], R[i]);
                break;
            }
            case 12:
            {
                const float thr = k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    runMaxL = std::max (runMaxL * 0.99999f, std::max (std::fabs (L[i]), std::fabs (R[i])));
                    const float cl = runMaxL * thr;
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        float* X = ch == 0 ? L : R;
                        float* M = ch == 0 ? medL : medR;
                        for (int m = 0; m < 4; ++m) M[m] = M[m + 1];
                        M[4] = X[i];
                        float y = M[2];
                        if (std::fabs (y) >= cl && cl > 0.01f)
                        {   // extrapolate the clipped peak from its neighbours' slopes
                            const float slope = 0.5f * ((M[1] - M[0]) - (M[4] - M[3]));
                            y += (y > 0 ? 1.0f : -1.0f) * std::fabs (slope) * 0.8f;
                        }
                        X[i] = y;
                    }
                }
                break;
            }
            case 16: case 23:
            {
                const float fcs[3] = { 5000, 7000, 9000 };
                if (t == 16)
                {
                    detB.bandPass (sr, fcs[0], 3); detB2.bandPass (sr, fcs[1], 3); detB3.bandPass (sr, fcs[2], 3);
                }
                else detB.bandPass (sr, k[1], 1.5);
                fast.set (sr, 0.5f, 50); fast2.set (sr, 0.5f, 50); slow.set (sr, 0.5f, 50); slow2.set (sr, 5, 150);
                float f = t == 16 ? fcs[0] : k[1], lvl = -120;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    const float a = fast.process (detB.process (m));
                    if (t == 16)
                    {
                        const float b = fast2.process (detB2.process (m)), cc = slow.process (detB3.process (m));
                        const float mx = std::max (a, std::max (b, cc));
                        f = (a >= b && a >= cc) ? fcs[0] : (b >= cc ? fcs[1] : fcs[2]);
                        lvl = gainToDb (mx * 1.4f);
                    }
                    else lvl = gainToDb (a) - gainToDb (slow2.process (m)) + 0.0f;
                }
                float cut;
                if (t == 16) cut = std::min (k[1], std::max (0.0f, (lvl - k[0]) * 0.8f));
                else cut = clampf ((lvl + 3.0f) * 1.5f, 0.0f, k[0]);
                g2 = cut + 0.5f * (g2 - cut);
                band.set ([&] (Biquad& b) { b.peak (sr, f, t == 16 ? k[2] : 1.5, -g2); });
                for (int i = 0; i < n; ++i) band.process (L[i], R[i]);
                break;
            }
            case 17:
                hp.set ([&] (Biquad& b) { b.highPass (sr, k[0], 0.707); });
                for (int i = 0; i < n; ++i) hp.process (L[i], R[i]);
                break;
            case 18:
            {
                const float th = k[0] * kPi / 180.0f, cs = std::cos (th), sn = std::sin (th);
                for (int i = 0; i < n; ++i)
                {
                    float re, im; hL.process (L[i], re, im); L[i] = re * cs + im * sn;
                    hR.process (R[i], re, im); R[i] = re * cs + im * sn;
                }
                break;
            }
            case 19:
            {
                const float d = std::fabs (k[0]) * 0.001f * (float) sr;
                for (int i = 0; i < n; ++i)
                {
                    dL.push (L[i]); dR.push (R[i]);
                    if (k[0] >= 0) R[i] = dR.read (d); else L[i] = dL.read (d);
                }
                break;
            }
            case 20:
            {
                float r = 1.0f;
                if (c.voiced && c.pitchHz > 0)
                {
                    const float a = std::exp (-(float) n / (float) (sr * k[1] * 0.001f));
                    slowPitch = slowPitch <= 0 ? c.pitchHz : c.pitchHz + a * (slowPitch - c.pitchHz);
                    r = std::pow (slowPitch / c.pitchHz, k[0] * 0.01f);
                }
                const float w = grainWinFor (c, sr);
                for (int i = 0; i < n; ++i) { L[i] = gL.process (L[i], r, w); R[i] = gR.process (R[i], r, w); }
                break;
            }
            default: break;
        }
    }
};
} // namespace vf
