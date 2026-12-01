// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 15: Acoustic, Cabinet, Mic & Physical Modeling
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct Voicing
{
    float hp, lp;
    float pf[3], pg[3], pq[3];
    float drive; int clipType;           // 0 soft even, 1 soft odd, 2 hard
    float combMs, combFb;
    float erMs[3], erG[3];
    float noise; int special;            // 0 none,1 crackle,2 rattle,3 packet loss,4 sympathetic strings,5 bubbles,6 feedback,7 squelch
};

static const Voicing kVoicings[25] = {
    { 30, 18000, { 120, 3000, 8000 }, { 1.5f, -1, 3 }, { 0.7f, 1, 0.8f }, 0.3f, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },          // tube mic
    { 40, 20000, { 200, 4500, 10000 }, { -1, 3, 1.5f }, { 1, 1.2f, 0.8f }, 0.1f, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },        // FET mic
    { 30, 9000, { 150, 4000, 12000 }, { 3, -2, -6 }, { 0.8f, 1, 0.7f }, 0.15f, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },          // ribbon
    { 80, 12000, { 200, 3500, 8000 }, { 1, 4, -3 }, { 1, 1, 1 }, 0.1f, 1, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },                  // broadcast dynamic
    { 300, 3500, { 1200, 2500, 600 }, { 8, 3, -2 }, { 1.5f, 1, 1 }, 0.8f, 1, 0.7f, 0.4f, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },        // bullet mic
    { 90, 5000, { 700, 2400, 4500 }, { 3, 5, -4 }, { 1, 2, 1 }, 0.7f, 1, 1.3f, 0.35f, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },           // guitar combo
    { 50, 3500, { 100, 400, 2000 }, { 5, 3, -4 }, { 0.8f, 1, 1 }, 0.4f, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },                 // bass amp
    { 600, 4500, { 1700, 3200, 900 }, { 10, 4, -3 }, { 2, 1, 1 }, 0.9f, 2, 0.45f, 0.5f, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },         // bullhorn
    { 400, 3000, { 1500, 2500, 800 }, { 6, 2, -2 }, { 1.5f, 1, 1 }, 0.8f, 2, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0.02f, 7 },          // walkie-talkie
    { 500, 4000, { 2000, 1000, 3000 }, { 6, -3, 2 }, { 3, 1, 1 }, 0.95f, 2, 0.6f, 0.4f, { 0, 0, 0 }, { 0, 0, 0 }, 0.002f, 0 },    // intercom
    { 350, 3200, { 900, 1800, 2600 }, { 6, 5, 2 }, { 1.5f, 2, 1 }, 0.4f, 0, 1.1f, 0.55f, { 0, 0, 0 }, { 0, 0, 0 }, 0.01f, 1 },    // gramophone
    { 200, 6000, { 1200, 400, 3000 }, { 4, -3, 2 }, { 1, 1, 1 }, 0.3f, 0, 0.9f, 0.45f, { 0, 0, 0 }, { 0, 0, 0 }, 0.003f, 0 },     // old TV
    { 60, 9000, { 100, 900, 5000 }, { 4, 3, -3 }, { 0.8f, 1, 1 }, 0.3f, 0, 0, 0, { 3, 5.5f, 0 }, { 0.4f, 0.25f, 0 }, 0, 2 },     // car
    { 400, 5000, { 1500, 3000, 700 }, { 6, 2, -2 }, { 1.5f, 1, 1 }, 0.5f, 1, 0.5f, 0.5f, { 120, 260, 410 }, { 0.5f, 0.35f, 0.2f }, 0, 0 }, // PA tannoy
    { 300, 3400, { 1500, 2500, 600 }, { 3, 1, -1 }, { 1, 1, 1 }, 0.3f, 1, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0, 3 },                 // cell / VoIP
    { 80, 12000, { 100, 220, 400 }, { 6, 6, 4 }, { 4, 4, 3 }, 0.0f, 0, 2.3f, 0.5f, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },              // guitar body
    { 40, 16000, { 0, 0, 0 }, { 0, 0, 0 }, { 1, 1, 1 }, 0.0f, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0, 4 },                          // piano soundboard
    { 100, 9000, { 1100, 2300, 450 }, { 6, 4, 2 }, { 6, 5, 3 }, 0.1f, 0, 3.1f, 0.85f, { 5.2f, 0, 0 }, { 0.5f, 0, 0 }, 0, 0 },    // metal pipe
    { 150, 5000, { 500, 1100, 2500 }, { 6, 3, -3 }, { 2, 2, 1 }, 0.0f, 0, 1.7f, 0.5f, { 2, 0, 0 }, { 0.4f, 0, 0 }, 0, 0 },        // cardboard box
    { 300, 8000, { 1800, 3600, 900 }, { 9, 5, -2 }, { 8, 6, 1 }, 0.0f, 0, 1.2f, 0.8f, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 },          // glass jar
    { 60, 700, { 300, 150, 1000 }, { 4, 2, -3 }, { 1, 1, 1 }, 0.0f, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0, 5 },                    // underwater
    { 40, 400, { 150, 80, 300 }, { 3, 2, 0 }, { 1, 1, 1 }, 0.0f, 0, 0, 0, { 15, 23, 0 }, { 0.5f, 0.3f, 0 }, 0, 0 },              // next room
    { 150, 9000, { 200, 3000, 800 }, { 3, 3, 0 }, { 1, 1, 1 }, 0.0f, 0, 0, 0, { 35, 70, 140 }, { 0.6f, 0.45f, 0.3f }, 0, 0 },     // subway tunnel
    { 60, 14000, { 0, 0, 0 }, { 0, 0, 0 }, { 1, 1, 1 }, 0.0f, 0, 0, 0, { 180, 400, 0 }, { 0.25f, 0.15f, 0 }, 0, 0 },             // forest
    { 80, 12000, { 0, 0, 0 }, { 0, 0, 0 }, { 1, 1, 1 }, 0.0f, 0, 0, 0, { 0, 0, 0 }, { 0, 0, 0 }, 0, 6 },                          // feedback
};

struct ModPhysical : Module
{
    Biquad2 hp1, hp2, lp1, lp2, pk[3];
    DelayLine comb, er, strings[12];
    OnePole cdamp, sdamp[12], bub;
    Env env, slow;
    float holdS = 0, holdCnt = 0, drop = 1, dropT = 0, sq = 0, rattle = 0, fbHowl = 0;
    double ph = 0;
    bool wasAbove = false;

    void prepare (double s, int) override
    {
        sr = s;
        comb.prepare ((int) (sr * 0.06)); er.prepare ((int) (sr * 0.5));
        for (auto& d : strings) d.prepare ((int) (sr / 30));
        env.set (sr, 3, 120); slow.set (sr, 30, 300);
        reset();
    }
    void reset() override
    {
        hp1.reset(); hp2.reset(); lp1.reset(); lp2.reset(); for (auto& p : pk) p.reset();
        comb.reset(); er.reset(); for (auto& d : strings) d.reset(); cdamp.reset(); for (auto& d : sdamp) d.reset(); bub.reset();
        env.reset(); slow.reset(); holdS = holdCnt = 0; drop = 1; dropT = 0; sq = 0; rattle = 0; fbHowl = 0; ph = 0; wasAbove = false;
    }
    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        const Voicing& v = kVoicings[std::max (0, std::min (24, t))];
        const float amt = k[0] / 70.0f, sp = k[2] / 30.0f;
        const float tf = (v.special == 4 || v.special == 6) ? 1.0f : std::pow (2.0f, k[1] * 0.01f);
        const float lpHz = v.special == 5 ? v.lp * tf : v.lp * tf;
        hp1.set ([&] (Biquad& b) { b.highPass (sr, v.hp * tf, 0.707); }); hp2 = hp1;
        lp1.set ([&] (Biquad& b) { b.lowPass (sr, std::min ((double) lpHz, sr * 0.45), 0.707); }); lp2 = lp1;
        for (int p = 0; p < 3; ++p)
        {
            if (v.pf[p] > 0) pk[p].set ([&] (Biquad& b) { b.peak (sr, v.pf[p] * tf, v.pq[p], v.pg[p] * amt); });
            else pk[p].set ([&] (Biquad& b) { b.identity(); });
        }
        cdamp.setLP (sr, 6000);
        const float drive = 1.0f + v.drive * amt * 6.0f;
        const float ms = 0.001f * (float) sr;
        if (v.special == 4)
            for (int s = 0; s < 12; ++s) sdamp[s].setLP (sr, 5000);
        for (int i = 0; i < n; ++i)
        {
            float x = 0.5f * (L[i] + R[i]);
            const float e = env.process (x);
            float y = x;
            if (v.special == 6)
            {   // controlled acoustic feedback: resonant loop at the chosen frequency
                const float d = (float) sr / k[1];
                const float loop = comb.read (d);
                fbHowl = softClip (y + loop * (0.9f + k[2] * 0.00098f) * (0.5f + amt * 0.5f));
                comb.push (fbHowl);
                y = lerp (y, fbHowl * 0.7f, 0.5f + amt * 0.4f);
            }
            if (v.special == 3)
            {   // 8 kHz telephony + packet loss
                if ((holdCnt -= 1) <= 0) { holdCnt = (float) (sr / 8000.0); holdS = std::round (y * 128.0f) / 128.0f; }
                y = holdS;
                if (dropT <= 0 && rng.uni() < k[2] * 0.000006f) dropT = (float) (sr * (0.02 + rng.uni() * 0.08));
                const float tg = dropT > 0 ? 0.0f : 1.0f; dropT -= 1; drop = tg + 0.99f * (drop - tg);
                y *= drop;
            }
            // drive
            if (v.drive > 0)
            {
                if (v.clipType == 0) y = (fastTanh (y * drive + 0.1f) - fastTanh (0.1f)) / std::sqrt (drive) * 1.2f;
                else if (v.clipType == 1) y = fastTanh (y * drive) / std::sqrt (drive) * 1.2f;
                else y = hardClip (y * drive, 0.5f) / std::sqrt (drive) * 1.8f;
            }
            float z = y;
            hp1.process (y, z); hp2.process (y, z); lp1.process (y, z); lp2.process (y, z);
            for (auto& p : pk) p.process (y, z);
            if (v.special == 5)
            {
                ph += 0.5 / sr + rng.uni() * 0.00002; ph -= std::floor (ph);
                bub.setLP (sr, std::max (100.0, (double) lpHz * (0.7 + 0.3 * std::sin (kTwoPi * (float) ph * 13.0f) + rng.bi() * 0.2)));
                y = bub.lp (y) * 1.6f;
            }
            if (v.combMs > 0)
            {
                const float cd = v.combMs * ms * (2.0f - tf);
                const float fb = clampf (v.combFb * (0.4f + sp * 0.6f), 0.0f, 0.95f);
                const float o = cdamp.lp (comb.read (cd));
                comb.push (y + o * fb);
                y = y * 0.6f + o * 0.6f;
            }
            if (v.special == 4)
            {   // sympathetic strings tuned to the key's scale
                float sum = 0; int si = 0;
                for (int nt = 0; nt < 24 && si < 12; ++nt)
                {
                    if (! Scales::inScale (nt, c.key, c.scale == 0 ? 1 : c.scale)) continue;
                    const float d = (float) sr / midiToHz (48.0f + (float) nt);
                    const float o = sdamp[si].lp (strings[si].read (d));
                    strings[si].push (y * 0.1f + o * (0.95f + k[1] * 0.0004f));
                    sum += o; ++si;
                }
                y = y + sum * amt * 0.5f;
            }
            if (v.erG[0] > 0)
            {
                er.push (y);
                float r = 0;
                for (int tp = 0; tp < 3; ++tp) if (v.erG[tp] > 0) r += er.read (v.erMs[tp] * ms) * v.erG[tp] * sp;
                y += r;
            }
            if (v.special == 1) { if (rng.uni() < 0.0006f) y += rng.bi() * 0.06f; }
            if (v.special == 2) { if (e > 0.15f) rattle = 1; rattle *= 0.995f; y += rng.bi() * rattle * 0.01f * amt; }
            if (v.special == 7)
            {   // squelch bursts at the start and end of each transmission
                const bool above = e > 0.01f;
                if (above != wasAbove) sq = 1.0f;
                wasAbove = above;
                sq *= 0.9994f;
                y += rng.bi() * sq * 0.08f * (k[2] / 40.0f);
            }
            if (v.noise > 0) y += rng.bi() * v.noise * (0.3f + 0.7f * clampf (e * 10.0f, 0.0f, 1.0f));
            L[i] = y; R[i] = y;
        }
    }
};
} // namespace vf
