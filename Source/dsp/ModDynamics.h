// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 3: Dynamics & Compression
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModDynamics : Module
{
    Comp c1, c2, band[3];
    Env fast, slow, scEnv;
    Biquad2 xlo1, xlo2, xhi1, xhi2, mlo1, mlo2, mhi1, mhi2, tone;
    DelayLine laL, laR;
    std::vector<float> gHist;
    int gPos = 0;
    float limGain = 1, riderDb = 0, holdCount = 0, gateGain = 1;
    float tpPrevL[3] {}, tpPrevR[3] {};

    void prepare (double s, int) override
    {
        sr = s;
        c1.prepare (sr); c2.prepare (sr); for (auto& b : band) b.prepare (sr);
        laL.prepare ((int) (sr * 0.01) + 8); laR.prepare ((int) (sr * 0.01) + 8);
        gHist.assign ((size_t) (sr * 0.005) + 4, 1.0f);
        reset();
    }
    void reset() override
    {
        c1.reset(); c2.reset(); for (auto& b : band) b.reset();
        fast.reset(); slow.reset(); scEnv.reset();
        xlo1.reset(); xlo2.reset(); xhi1.reset(); xhi2.reset(); mlo1.reset(); mlo2.reset(); mhi1.reset(); mhi2.reset(); tone.reset();
        laL.reset(); laR.reset(); std::fill (gHist.begin(), gHist.end(), 1.0f); gPos = 0;
        limGain = 1; riderDb = 0; holdCount = 0; gateGain = 1;
        for (int i = 0; i < 3; ++i) tpPrevL[i] = tpPrevR[i] = 0;
    }

    // generic stereo-linked compressor pass
    void compress (float* L, float* R, int n, float thr, float ratio, float knee, float atk, float rel, float makeup,
                   bool rmsDet, float colour, int colourType, bool programRel = false, float rmsMs = 20.0f)
    {
        c1.setTimes (atk, rel, rmsMs);
        const float mk = dbToGain (makeup);
        for (int i = 0; i < n; ++i)
        {
            const float lvl = c1.detect (std::max (std::fabs (L[i]), std::fabs (R[i])), rmsDet);
            const float tgt = Comp::computer (lvl, thr, ratio, knee);
            const float gr = c1.smooth (tgt, programRel ? 1.0f + std::fabs (c1.grDb) * 0.25f : 1.0f);
            const float g = dbToGain (gr) * mk;
            float l = L[i] * g, r = R[i] * g;
            if (colour > 0)
            {
                const float d = 1.0f + colour * (1.0f + std::fabs (gr) * 0.1f);
                if (colourType == 0) { l = softClip (l * d) / d; r = softClip (r * d) / d; }                       // odd/FET
                else { l = (softClip (l * d + 0.15f) - softClip (0.15f)) / d; r = (softClip (r * d + 0.15f) - softClip (0.15f)) / d; } // even/tube
            }
            L[i] = l; R[i] = r;
        }
    }
    // lookahead limiter (sliding-minimum gain, smooth release)
    void limit (float* L, float* R, int n, float ceilDb, float relMs, float inDb, bool truePeak)
    {
        const float ceil = dbToGain (ceilDb), ing = dbToGain (inDb);
        const int la = (int) gHist.size() - 2;
        const float rc = coefFromMs (sr, relMs);
        for (int i = 0; i < n; ++i)
        {
            const float l = L[i] * ing, r = R[i] * ing;
            float pk = std::max (std::fabs (l), std::fabs (r));
            if (truePeak)
            {
                const float ml = (-tpPrevL[1] + 6 * tpPrevL[0] + 3 * l) / 8.0f;
                const float mr = (-tpPrevR[1] + 6 * tpPrevR[0] + 3 * r) / 8.0f;
                pk = std::max (pk, std::max (std::fabs (ml), std::fabs (mr)) * 1.02f);
                tpPrevL[1] = tpPrevL[0]; tpPrevL[0] = l; tpPrevR[1] = tpPrevR[0]; tpPrevR[0] = r;
            }
            gHist[(size_t) gPos] = pk > ceil ? ceil / pk : 1.0f;
            gPos = (gPos + 1) % (int) gHist.size();
            float mn = 1.0f;
            for (float v : gHist) mn = std::min (mn, v);
            limGain = mn < limGain ? mn + 0.7f * (limGain - mn) : mn + rc * (limGain - mn);
            laL.push (l); laR.push (r);
            L[i] = hardClip (laL.tap (la) * limGain, ceil); R[i] = hardClip (laR.tap (la) * limGain, ceil);
        }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        switch (t)
        {
            case 0: compress (L, R, n, k[0], k[1], 3, k[2], 80, -k[0] * (1 - 1 / k[1]) * 0.4f, false, 0, 0); break;
            case 1:
            {   // FET: input drives into a fixed threshold
                const float in = dbToGain (k[0]);
                for (int i = 0; i < n; ++i) { L[i] *= in; R[i] *= in; }
                compress (L, R, n, -18, k[1], 2, 0.15f, k[2], -k[0] * 0.55f, false, 0.4f, 0);
                break;
            }
            case 2: compress (L, R, n, -k[0] * 0.4f, k[2], 8, 10, 80, k[1], true, 0.1f, 1, true); break;
            case 3:
            {
                const float ratio = 1.5f + std::min (4.5f, std::fabs (c1.grDb) * 0.4f);
                compress (L, R, n, k[0], ratio, 12, 20, k[1], -k[0] * 0.25f, true, k[2] * 0.02f, 1);
                break;
            }
            case 4: compress (L, R, n, k[0], k[1], 6, 4, 150, -k[0] * (1 - 1 / k[1]) * 0.35f, false, k[2] * 0.015f, 1); break;
            case 5:
            {
                const double f1 = 200.0 * k[2], f2 = 3000.0 * k[2];
                xlo1.set ([&] (Biquad& b) { b.lowPass (sr, f1, 0.707); }); xlo2.set ([&] (Biquad& b) { b.lowPass (sr, f1, 0.707); });
                xhi1.set ([&] (Biquad& b) { b.highPass (sr, f2, 0.707); }); xhi2.set ([&] (Biquad& b) { b.highPass (sr, f2, 0.707); });
                mlo1.set ([&] (Biquad& b) { b.highPass (sr, f1, 0.707); }); mlo2.set ([&] (Biquad& b) { b.highPass (sr, f1, 0.707); });
                mhi1.set ([&] (Biquad& b) { b.lowPass (sr, f2, 0.707); }); mhi2.set ([&] (Biquad& b) { b.lowPass (sr, f2, 0.707); });
                for (auto& b : band) b.setTimes (5, 120);
                const float mk = dbToGain (-k[0] * (1 - 1 / k[1]) * 0.45f);
                for (int i = 0; i < n; ++i)
                {
                    float lL = L[i], lR = R[i]; xlo1.process (lL, lR); xlo2.process (lL, lR);
                    float hL = L[i], hR = R[i]; xhi1.process (hL, hR); xhi2.process (hL, hR);
                    float mL = L[i], mR = R[i]; mlo1.process (mL, mR); mlo2.process (mL, mR); mhi1.process (mL, mR); mhi2.process (mL, mR);
                    float* bl[3] = { &lL, &mL, &hL }; float* br[3] = { &lR, &mR, &hR };
                    float ol = 0, orr = 0;
                    for (int b = 0; b < 3; ++b)
                    {
                        const float lvl = gainToDb (std::max (std::fabs (*bl[b]), std::fabs (*br[b])));
                        // OTT-ish: downward above threshold, gentle upward below
                        float tgt = Comp::computer (lvl, k[0], k[1], 6);
                        if (lvl < k[0] - 20 && lvl > -70) tgt += std::min (8.0f, (k[0] - 20 - lvl) * (1 - 1 / k[1]) * 0.3f);
                        const float g = dbToGain (band[b].smooth (tgt));
                        ol += *bl[b] * g; orr += *br[b] * g;
                    }
                    L[i] = ol * mk; R[i] = orr * mk;
                }
                break;
            }
            case 6:
            {
                tone.set ([&] (Biquad& b) { b.highShelf (sr, 6000, k[2]); });
                c1.setTimes (1, 60);
                const float bl = k[1] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    const float lvl = gainToDb (std::max (std::fabs (L[i]), std::fabs (R[i])));
                    const float g = dbToGain (c1.smooth (Comp::computer (lvl, k[0], 10, 2)) - k[0] * 0.6f);
                    float l = L[i] * g, r = R[i] * g; tone.process (l, r);
                    L[i] += softClip (l) * bl * 1.5f; R[i] += softClip (r) * bl * 1.5f;
                }
                break;
            }
            case 7:
            {
                compress (L, R, n, k[0] + 6, 4, 2, 0.3f, 60, 0, false, 0.15f, 0);
                // second (opto-ish) stage
                c2.setTimes (12, 250, 20);
                const float mk = dbToGain (k[2]);
                for (int i = 0; i < n; ++i)
                {
                    const float lvl = c2.detect (std::max (std::fabs (L[i]), std::fabs (R[i])), true);
                    const float g = dbToGain (c2.smooth (Comp::computer (lvl, k[0], k[1], 8), 1.0f + std::fabs (c2.grDb) * 0.2f)) * mk;
                    L[i] *= g; R[i] *= g;
                }
                break;
            }
            case 8: case 10:
            {
                c1.setTimes (8, 150);
                for (int i = 0; i < n; ++i)
                {
                    const float lvl = gainToDb (std::max (std::fabs (L[i]), std::fabs (R[i])));
                    float tgt = 0;
                    if (t == 8 && lvl < k[0] && lvl > -75) tgt = std::min (k[2], (k[0] - lvl) * (1 - 1 / k[1]));
                    if (t == 10 && lvl > k[0]) tgt = std::min (k[2], (lvl - k[0]) * (k[1] - 1));
                    c1.grDb = tgt + (tgt > c1.grDb ? c1.atk : c1.rel) * (c1.grDb - tgt);
                    const float g = dbToGain (c1.grDb); L[i] *= g; R[i] *= g;
                }
                break;
            }
            case 9: case 11: case 12:
            {
                const float relMs = t == 9 ? 150 : (t == 11 ? k[1] : k[2]);
                const float rc = coefFromMs (sr, relMs), ac = coefFromMs (sr, 0.5f);
                for (int i = 0; i < n; ++i)
                {
                    const float lvl = gainToDb (fast.process (std::max (std::fabs (L[i]), std::fabs (R[i]))));
                    float tgtDb = 0;
                    if (t == 9 && lvl < k[0]) tgtDb = -std::min (k[2], (k[0] - lvl) * (k[1] - 1));
                    if (t == 11) { if (lvl > k[0]) holdCount = (float) (sr * 0.02); tgtDb = holdCount > 0 ? 0 : -k[2]; holdCount -= 1; }
                    if (t == 12) { const float x = clampf ((lvl - (k[0] - k[1] * 0.5f)) / std::max (1.0f, k[1]), 0.0f, 1.0f); tgtDb = -60.0f * (1 - x) * (1 - x); }
                    const float tg = dbToGain (tgtDb);
                    gateGain = tg + (tg > gateGain ? ac : rc) * (gateGain - tg);
                    L[i] *= gateGain; R[i] *= gateGain;
                }
                fast.set (sr, 0.5f, 30);
                break;
            }
            case 13: limit (L, R, n, k[0], k[1], k[2], false); break;
            case 14: limit (L, R, n, k[0], k[1], k[2], true); break;
            case 15: limit (L, R, n, k[1], 10.0f + (100 - k[2]) * 3.0f + std::fabs (gainToDb (limGain)) * 20.0f, k[0], true); break;
            case 16: case 17:
            {
                const float d = dbToGain (k[0]), ce = dbToGain (k[1]);
                const float trim = t == 17 ? dbToGain (k[2]) : 1.0f;
                const float knee = 0.2f + k[2] * 0.02f;
                for (int i = 0; i < n; ++i)
                {
                    if (t == 16) { L[i] = ce * softClip (L[i] * d / ce * knee) / knee; R[i] = ce * softClip (R[i] * d / ce * knee) / knee; }
                    else { L[i] = hardClip (L[i] * d, ce) * trim; R[i] = hardClip (R[i] * d, ce) * trim; }
                }
                break;
            }
            case 18: case 19:
            {
                fast.set (sr, t == 18 ? 0.5f : 1.0f, t == 18 ? k[1] * 4 : 20.0f);
                slow.set (sr, t == 18 ? k[1] : 15.0f, t == 18 ? k[1] * 4 : k[1]);
                const float out = dbToGain (k[2]);
                for (int i = 0; i < n; ++i)
                {
                    const float x = std::max (std::fabs (L[i]), std::fabs (R[i]));
                    const float f = fast.process (x), s = slow.process (x);
                    const float diff = gainToDb (f + 1e-5f) - gainToDb (s + 1e-5f);   // >0 during attacks, <0 in tails
                    const float g = t == 18 ? dbToGain (clampf (diff, 0, 12) / 12.0f * k[0]) : dbToGain (clampf (-diff, 0, 12) / 12.0f * k[0]);
                    L[i] *= g * out; R[i] *= g * out;
                }
                break;
            }
            case 20:
            {
                slow.set (sr, 50, 400);
                const float rc = coefFromMs (sr, k[2]);
                for (int i = 0; i < n; ++i)
                {
                    const float e = slow.process (std::max (std::fabs (L[i]), std::fabs (R[i])));
                    const float lvl = gainToDb (e);
                    const float tgt = lvl < -60 ? riderDb : clampf (k[0] - lvl, -k[1], k[1]);
                    riderDb = tgt + rc * (riderDb - tgt);
                    const float g = dbToGain (riderDb); L[i] *= g; R[i] *= g;
                }
                break;
            }
            case 21: case 22:
            {
                scEnv.set (sr, 1, 25);
                const float depth = k[0], thr = t == 21 ? k[2] : -40.0f;
                const float atkC = coefFromMs (sr, t == 21 ? 2.0f : k[1]), relC = coefFromMs (sr, t == 21 ? k[1] : k[2]);
                for (int i = 0; i < n; ++i)
                {
                    float key;
                    if (c.scL != nullptr) key = std::max (std::fabs (c.scL[i]), std::fabs (c.scR[i]));
                    else
                    {   // no sidechain connected: duck on every host beat ("virtual kick")
                        const double beat = c.playing ? c.ppq + c.ppqPerSample * i : (c.samplesSinceStart + i) * c.bpm / 60.0 / sr;
                        const double fr = beat - std::floor (beat);
                        key = fr < 0.05 ? 1.0f : 0.0f;
                    }
                    const float e = scEnv.process (key);
                    const float amt = clampf ((gainToDb (e) - thr) / 12.0f, 0.0f, 1.0f);
                    const float tg = -depth * amt;
                    riderDb = tg + (tg < riderDb ? atkC : relC) * (riderDb - tg);
                    const float g = dbToGain (riderDb);
                    L[i] *= g; R[i] *= g;
                }
                break;
            }
            case 23:
            {
                const float in = dbToGain (k[0]);
                for (int i = 0; i < n; ++i) { L[i] *= in; R[i] *= in; }
                c1.setTimes (0.05f, k[1]);
                const float grit = k[2] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    const float lvl = gainToDb (std::max (std::fabs (L[i]), std::fabs (R[i])));
                    // all-buttons: ratio slams to ~infinity, attack overshoots
                    const float gr = c1.smooth (Comp::computer (lvl, -20, 30, 0) * 1.15f);
                    const float g = dbToGain (gr + 6.0f);
                    L[i] = lerp (L[i] * g, softClip (L[i] * g * 2.5f) * 0.6f, grit);
                    R[i] = lerp (R[i] * g, softClip (R[i] * g * 2.5f) * 0.6f, grit);
                }
                break;
            }
            case 24: compress (L, R, n, k[0], 2.5f, 10, 30, 400, k[2], true, 0, 0, false, k[1]); break;
            default: break;
        }
    }
};
} // namespace vf
