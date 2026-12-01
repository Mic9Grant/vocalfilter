// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 5: Delay & Echo
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModDelay : Module
{
    DelayLine dL, dR, catchBuf;
    Biquad2 lp, hp, bp;
    DiffuserAP dfL[4], dfR[4], pre[4];
    GrainShifter psL, psR;
    Env env;
    double lfo = 0, lfo2 = 0;
    float fbL = 0, fbR = 0, injPos = -1, duck = 1;
    bool above = false;
    float revPh = 0;
    struct Grain { float d, len, t, rate, pan; bool on; } grains[8] {};
    float gTimer = 0;
    int lastType = -1;

    void prepare (double s, int) override
    {
        sr = s;
        dL.prepare ((int) (sr * 4.2)); dR.prepare ((int) (sr * 4.2)); catchBuf.prepare ((int) (sr * 1.0));
        const float ms[4] = { 3.1f, 4.7f, 6.3f, 8.9f }, pms[4] = { 31.0f, 47.0f, 61.0f, 79.0f };
        for (int i = 0; i < 4; ++i)
        {
            dfL[i].prepare ((int) (sr * 0.012)); dfR[i].prepare ((int) (sr * 0.012));
            dfL[i].len = (int) (sr * ms[i] * 0.001); dfR[i].len = (int) (sr * ms[i] * 1.13 * 0.001);
            pre[i].prepare ((int) (sr * 0.09)); pre[i].len = (int) (sr * pms[i] * 0.001);
        }
        psL.prepare (sr); psR.prepare (sr);
        env.set (sr, 2, 25);
        reset();
    }
    void reset() override
    {
        dL.reset(); dR.reset(); catchBuf.reset(); lp.reset(); hp.reset(); bp.reset();
        for (int i = 0; i < 4; ++i) { dfL[i].reset(); dfR[i].reset(); pre[i].reset(); }
        psL.reset(); psR.reset(); env.reset();
        lfo = lfo2 = 0; fbL = fbR = 0; injPos = -1; duck = 1; above = false; revPh = 0;
        for (auto& g : grains) g.on = false;
    }
    float beatSamples (const Ctx& c, double beats) const { return (float) (beats * 60.0 / std::max (20.0, c.bpm) * sr); }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        if (t != lastType) { lastType = t; reset(); }
        const float msToS = 0.001f * (float) sr;
        float time = k[0] * msToS, fb = k[1] * 0.01f, tone = k[2];
        float timeR = time;
        bool ping = false, cross = false, sat = false, tapeMod = false;
        float modDepth = 0, modRate = 0.5f, hpHz = 60, noise = 0;
        switch (t)
        {
            case 1: sat = tapeMod = true; tone = 5500; hpHz = 120; modDepth = k[2] * 0.01f * 0.0025f * (float) sr; noise = 0.0006f; break;
            case 2: tone = k[2]; modDepth = 0.0004f * (float) sr; noise = 0.0008f; sat = true; break;
            case 4: ping = true; break;
            case 5: case 6: case 7: case 8:
            {
                const double b[4] = { 1.0, 0.5, 0.75, 1.0 / 3.0 };
                time = beatSamples (c, b[t - 5]); fb = k[0] * 0.01f; tone = k[1];
                timeR = time * (1.0f + k[2] * 0.0004f); break;
            }
            case 9: time = timeR = beatSamples (c, k[0] > 0.5f ? 4.0 : 2.0); break;
            case 11: time = timeR = beatSamples (c, divBeats ((int) std::lround (k[0]))); tone = 7000; break;
            case 12: case 13: tone = t == 13 ? k[2] : 9000; break;
            case 14: modDepth = k[2] * 0.01f * 0.004f * (float) sr; modRate = 0.8f; tone = 9000; break;
            case 15: tone = 9000; break;
            case 16: tone = 4000; break;
            case 17: fb = 0; break;
            case 19: tone = 9000; break;
            case 20: fb = k[1] * 0.01f; sat = true; modDepth = 0.0003f * (float) sr; break;
            case 22: tone = 8000; break;
            case 23: time = k[0] * msToS; timeR = k[1] * msToS; fb = k[2] * 0.01f; cross = true; tone = 9000; break;
            case 24: sat = true; tone = 3200; modDepth = k[2] * 0.01f * 0.004f * (float) sr; modRate = 4.5f; noise = 0.0003f; break;
            default: break;
        }
        if (t != 5 && t != 6 && t != 7 && t != 8 && t != 23) timeR = time;
        lp.set ([&] (Biquad& b) { b.lowPass (sr, tone, 0.707); });
        hp.set ([&] (Biquad& b) { b.highPass (sr, hpHz, 0.707); });
        if (t == 16) bp.set ([&] (Biquad& b) { b.bandPass (sr, k[2], 1.5); });

        for (int i = 0; i < n; ++i)
        {
            float inL = L[i], inR = R[i];
            const float mono = 0.5f * (inL + inR);
            lfo += modRate / sr; if (lfo >= 1) lfo -= 1;
            lfo2 += 6.3 / sr; if (lfo2 >= 1) lfo2 -= 1;
            float m = modDepth * std::sin (kTwoPi * (float) lfo);
            if (tapeMod) m += modDepth * 0.25f * std::sin (kTwoPi * (float) lfo2);
            if (t == 24) m = modDepth * (0.6f * std::sin (kTwoPi * (float) lfo) + 0.4f * std::sin (kTwoPi * (float) lfo * 2.7f));

            if (t == 11)
            {   // throw: feed the end of each phrase into the delay
                catchBuf.push (mono);
                const float e = env.process (mono), thr = dbToGain (k[2]);
                const int injLen = (int) (sr * 0.3);
                if (e > thr * 1.4f) above = true;
                else if (above && e < thr) { above = false; injPos = 0; }
                float inj = 0;
                if (injPos >= 0)
                {
                    const float w = std::sin (kPi * injPos / injLen);
                    inj = catchBuf.tap (injLen) * w;
                    if ((injPos += 1) >= injLen) injPos = -1;
                }
                inL = inR = inj;
            }
            if (t == 22) { float x = mono; for (auto& p : pre) { p.g = 0.4f + k[2] * 0.003f; x = p.process (x); } inL = inR = x; }

            float yL, yR;
            if (t == 13)
            {   // reverse: two read heads sweeping delay 2*j, half a chunk apart
                const float T = std::max (64.0f, time);
                revPh += 1.0f / T; if (revPh >= 1) revPh -= 1;
                float p2 = revPh + 0.5f; if (p2 >= 1) p2 -= 1;
                const float w1 = std::sin (kPi * revPh), w2 = std::sin (kPi * p2);
                yL = dL.read (2.0f * revPh * T + 1) * w1 * w1 + dL.read (2.0f * p2 * T + 1) * w2 * w2;
                yR = dR.read (2.0f * revPh * T + 1) * w1 * w1 + dR.read (2.0f * p2 * T + 1) * w2 * w2;
            }
            else if (t == 10)
            {
                const float fr[4] = { 0.25f, 0.5f, 0.75f, 1.0f }, g[4] = { 0.8f, 0.65f, 0.5f, 0.45f };
                yL = yR = 0;
                for (int tp = 0; tp < 4; ++tp)
                {
                    const float s = dL.read (time * fr[tp]) * g[tp];
                    float pl, pr; panGains ((tp & 1 ? 1.0f : -1.0f) * k[2] * 0.01f, pl, pr);
                    yL += s * pl; yR += s * pr;
                }
            }
            else if (t == 21)
            {
                yL = yR = 0;
                gTimer += (0.2f + k[1] * 0.03f) / (float) sr * 100.0f;
                if (gTimer >= 1) { gTimer -= 1; for (auto& g : grains) if (! g.on) { g = { time * (0.5f + rng.uni()), (float) sr * (0.04f + rng.uni() * 0.08f), 0, 1.0f - stToRatio (k[2]), rng.bi(), true }; break; } }
                for (auto& g : grains)
                {
                    if (! g.on) continue;
                    const float w = std::sin (kPi * g.t / g.len);
                    const float s = dL.read (std::max (1.0f, g.d + g.rate * g.t)) * w * w;
                    float pl, pr; panGains (g.pan, pl, pr);
                    yL += s * pl * 0.6f; yR += s * pr * 0.6f;
                    if ((g.t += 1) >= g.len) g.on = false;
                }
            }
            else
            {
                yL = dL.read (std::max (1.0f, time + m));
                yR = dR.read (std::max (1.0f, timeR + m * (t == 24 ? -1.0f : 1.0f)));
            }

            // feedback path
            float fL = yL, fR = yR;
            lp.process (fL, fR); hp.process (fL, fR);
            if (t == 15) { fL = psL.process (fL, stToRatio (k[2]), (float) (sr * 0.05)); fR = psR.process (fR, stToRatio (k[2]), (float) (sr * 0.05)); }
            if (t == 16) bp.process (fL, fR);
            if (t == 19) { for (auto& d : dfL) { d.g = k[2] * 0.007f; fL = d.process (fL); } for (auto& d : dfR) { d.g = k[2] * 0.007f; fR = d.process (fR); } }
            if (sat) { fL = softClip (fL * 1.2f) / 1.1f; fR = softClip (fR * 1.2f) / 1.1f; }
            if (noise > 0) { fL += rng.bi() * noise; fR += rng.bi() * noise; }
            float wL, wR;
            if (ping) { wL = mono + fb * fR; wR = fb * fL; }
            else if (cross) { wL = inL + fb * fR; wR = inR + fb * fL; }
            else if (t == 10) { wL = mono + fb * fL; wR = 0; }
            else { wL = inL + fb * fL; wR = inR + fb * fR; }
            if (t == 20 || t == 1) { wL = softClip (wL); wR = softClip (wR); }
            dL.push (wL); dR.push (t == 10 ? wL : wR);

            if (t == 12)
            {
                const float e = env.process (mono);
                const float tg = dbToGain (-k[2] * clampf ((gainToDb (e) + 45.0f) / 25.0f, 0.0f, 1.0f));
                duck = tg + 0.999f * (duck - tg);
                yL *= duck; yR *= duck;
            }
            if (t == 16) { float a = yL, b = yR; bp.process (a, b); yL = a * 1.6f; yR = b * 1.6f; }
            if (t == 17) { float pl, pr; panGains (k[1] * 0.01f, pl, pr); lp.process (yL, yR); const float s = 0.5f * (yL + yR); yL = s * pr * 0.0f + s * pl; yR = s * pr; }
            if (t == 18) { const bool rightSide = k[1] > 0.5f; yL = rightSide ? L[i] : yL; yR = rightSide ? yR : R[i]; }
            L[i] = yL; R[i] = yR;
        }
    }
};
} // namespace vf
