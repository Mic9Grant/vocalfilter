// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 4: Reverb & Spatial Ambience
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct Spring
{
    DelayLine d;
    Allpass1 ap[16];
    OnePole lp;
    float len = 1000;
    void prepare (double sr, float ms) { d.prepare ((int) (sr * 0.1)); len = (float) (sr * ms * 0.001); reset(); }
    void reset() { d.reset(); for (auto& a : ap) a.reset(); lp.reset(); }
    inline float process (float x, double sr, float decay, float tone, float drip)
    {
        const float fb = std::pow (10.0f, -3.0f * len / (decay * (float) sr));
        const int stages = 4 + (int) (drip * 12.0f);
        float y = x + fb * lp.lp (d.read (len));
        for (int i = 0; i < stages; ++i) { ap[i].a = 0.55f + 0.1f * drip; y = ap[i].process (y); }
        lp.setLP (sr, tone);
        d.push (softClip (y));
        return y;
    }
};

struct ModReverb : Module
{
    Fdn fdn;
    Spring spL, spR;
    ConvEngine conv;
    DelayLine pre, erL, erR, wetBufL, wetBufR, nlBuf;
    DiffuserAP nlDiff[2];
    GrainShifter shim;
    Env inEnv, slowEnv;
    Biquad2 hp1, hp2, lp1, lp2;
    std::vector<float> revA, revB;
    int revW = 0, revLen = 1;
    float shimFb = 0, gate = 0, holdLeft = 0, burst = 0, lofiHoldL = 0, lofiHoldR = 0, lofiCount = 0, duckG = 1;
    struct Grain { float pos, len, t, pan; bool on; } grains[16] {};
    float grainTimer = 0;
    int lastType = -1;

    void prepare (double s, int) override
    {
        sr = s;
        fdn.prepare (sr);
        spL.prepare (sr, 33.1f); spR.prepare (sr, 41.7f);
        conv.prepare (sr);
        pre.prepare ((int) (sr * 0.25)); erL.prepare ((int) (sr * 0.4)); erR.prepare ((int) (sr * 0.4));
        wetBufL.prepare ((int) (sr * 1.2)); wetBufR.prepare ((int) (sr * 1.2)); nlBuf.prepare ((int) (sr * 1.1));
        for (int i = 0; i < 2; ++i) { nlDiff[i].prepare ((int) (sr * 0.02)); nlDiff[i].len = (int) (sr * (i ? 0.0071 : 0.0113)); nlDiff[i].g = 0.7f; }
        shim.prepare (sr);
        revA.assign ((size_t) (sr * 2.1), 0.0f); revB.assign ((size_t) (sr * 2.1), 0.0f);
        inEnv.set (sr, 1, 60); slowEnv.set (sr, 20, 200);
        reset();
    }
    void reset() override
    {
        fdn.freeze = false; fdn.reset(); spL.reset(); spR.reset(); conv.reset(); pre.reset(); erL.reset(); erR.reset();
        wetBufL.reset(); wetBufR.reset(); nlBuf.reset(); for (auto& d : nlDiff) d.reset(); shim.reset();
        inEnv.reset(); slowEnv.reset(); hp1.reset(); hp2.reset(); lp1.reset(); lp2.reset();
        std::fill (revA.begin(), revA.end(), 0.0f); std::fill (revB.begin(), revB.end(), 0.0f);
        revW = 0; shimFb = 0; gate = 0; holdLeft = 0; burst = 0; lofiCount = 0; duckG = 1;
        for (auto& g : grains) g.on = false;
    }

    void fdnRun (float* L, float* R, int n, float inGain = 1.0f)
    {
        for (int i = 0; i < n; ++i) { float a, b; fdn.process (0.5f * (L[i] + R[i]) * inGain, a, b); L[i] = a; R[i] = b; }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        if (t != lastType) { lastType = t; reset(); }
        fdn.freeze = false;
        switch (t)
        {
            case 0: fdn.set (k[0], 0.8f, k[2], k[1], 0.2f, 0.6f, 0.78f); fdnRun (L, R, n); break;
            case 2: fdn.set (k[0], 0.35f, k[2], k[1], 0.05f, 0.4f, 0.7f); fdnRun (L, R, n); break;
            case 3: fdn.set (k[1], 0.08f + 0.3f * k[0] * 0.01f, k[2], 0, 0.02f, 0.3f, 0.6f); fdnRun (L, R, n); break;
            case 4: fdn.set (k[0], 0.9f, k[2], k[1], 0.1f, 0.4f, 0.8f); fdnRun (L, R, n); break;
            case 5: fdn.set (k[0], 1.4f, k[2], k[1], 0.3f, 0.5f, 0.75f); fdnRun (L, R, n); break;
            case 6: fdn.set (k[0], 2.2f, k[2], k[1], 0.4f, 0.3f, 0.8f); fdnRun (L, R, n); break;
            case 9: fdn.set (k[0], 0.3f + 1.7f * k[1] * 0.01f, 9000, 10, k[2] * 0.01f, 0.7f, 0.75f); fdnRun (L, R, n); break;
            case 15: fdn.set (k[1], 1.0f, k[2], k[0], 0.2f, 0.5f, 0.75f); fdnRun (L, R, n); break;
            case 19: fdn.set (k[0], 1.2f, 7000, 15, k[1] * 0.03f, k[2], 0.75f); fdnRun (L, R, n); break;
            case 22: fdn.set (k[0], 2.0f, k[2], k[1], 0.2f, 0.25f, 0.82f); fdnRun (L, R, n); break;
            case 7: case 21:
            {
                if (t == 7) fdn.set (k[0], 1.8f, k[2], 20, 0.25f, 0.4f, 0.7f);
                else fdn.set (k[0], 0.22f, k[2], k[1], 0.05f, 1.0f, 0.5f);
                const float sl = t == 7 ? k[1] : 7.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    float a, b; fdn.process (m, a, b);
                    const float el = erL.read (sl * 0.001f * (float) sr), er = erR.read (sl * 1.31f * 0.001f * (float) sr);
                    const float fbk = t == 21 ? 0.55f : 0.35f;
                    erL.push (m + el * fbk * 0.5f); erR.push (m + er * fbk * 0.5f);
                    L[i] = a + el * 0.6f; R[i] = b + er * 0.6f;
                }
                break;
            }
            case 1: case 20:
            {
                const float decay = k[0], tone = t == 1 ? k[1] : 4000.0f, drip = t == 1 ? k[2] * 0.01f : 0.6f;
                for (int i = 0; i < n; ++i)
                {
                    float m = 0.5f * (L[i] + R[i]);
                    if (t == 20)
                    {
                        const float f = inEnv.process (m), s = slowEnv.process (m);
                        if (gainToDb (f) > k[1] && f > s * 2.5f && burst < 0.05f) burst = 1.0f;
                        m += rng.bi() * burst * k[2] * 0.012f;
                        burst *= 0.9993f;
                    }
                    L[i] = spL.process (m, sr, decay, tone, drip) * 0.7f;
                    R[i] = spR.process (m, sr, decay, tone, drip) * 0.7f;
                }
                break;
            }
            case 8:
            {
                for (int i = 0; i < n; ++i)
                {
                    pre.push (0.5f * (L[i] + R[i]));
                    float a, b; conv.process (pre.read (k[1] * 0.001f * (float) sr), a, b);
                    L[i] = a; R[i] = b;
                }
                break;
            }
            case 10:
            {
                fdn.set (k[0], 1.5f, k[2], 20, 0.3f, 0.4f, 0.78f);
                const float amt = k[1] * 0.01f * 0.55f;
                for (int i = 0; i < n; ++i)
                {
                    float a, b; fdn.process (0.5f * (L[i] + R[i]) + shimFb * amt, a, b);
                    shimFb = shim.process ((a + b) * 0.5f, 2.0f, (float) (sr * 0.06));
                    L[i] = a; R[i] = b;
                }
                break;
            }
            case 11:
            {
                fdn.set (1.6f, 0.5f + k[1] * 0.012f, k[2], 0, 0.05f, 0.5f, 0.8f);
                const float hold = k[0] * 0.001f * (float) sr;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    if (inEnv.process (m) > 0.03f) holdLeft = hold;
                    const float tg = holdLeft > 0 ? 1.0f : 0.0f; holdLeft -= 1;
                    gate = tg + (tg > gate ? 0.9f : 0.995f) * (gate - tg);
                    float a, b; fdn.process (m, a, b);
                    L[i] = a * gate; R[i] = b * gate;
                }
                break;
            }
            case 12: case 13:
            {
                if (t == 12)
                {
                    fdn.set (k[1], 1.2f, k[2], 0, 0.2f, 0.5f, 0.8f);
                    revLen = std::max (64, std::min ((int) revA.size() - 1, (int) (k[0] * 0.001f * (float) sr)));
                    const int fade = std::max (8, (int) (sr * 0.005));
                    for (int i = 0; i < n; ++i)
                    {
                        float a, b; fdn.process (0.5f * (L[i] + R[i]), a, b);
                        if (revW >= revLen) { revW = 0; std::swap (revA, revB); }
                        revA[(size_t) revW] = 0.5f * (a + b);
                        const int ri = revLen - 1 - revW;
                        float w = 1.0f;
                        if (revW < fade) w = (float) revW / fade; else if (revW > revLen - fade) w = (float) (revLen - revW) / fade;
                        const float y = revB[(size_t) ri] * w;
                        ++revW;
                        L[i] = y * 1.3f + a * 0.15f; R[i] = y * 1.3f + b * 0.15f;
                    }
                }
                else
                {
                    const float len = k[0] * 0.001f * (float) sr, sh = k[1] * 0.01f;
                    lp1.set ([&] (Biquad& b) { b.lowPass (sr, k[2], 0.707); });
                    for (int i = 0; i < n; ++i)
                    {
                        float x = 0.5f * (L[i] + R[i]);
                        for (auto& d : nlDiff) x = d.process (x);
                        nlBuf.push (x);
                        float ol = 0, orr = 0;
                        for (int tp = 0; tp < 24; ++tp)
                        {
                            const float xf = (float) tp / 23.0f;
                            const float g = lerp (1.0f - xf, xf, (sh + 1.0f) * 0.5f) * ((tp * 7919) % 3 == 0 ? -1.0f : 1.0f);
                            const float s = nlBuf.tap ((int) (len * (0.04f + 0.96f * xf)));
                            if (tp & 1) ol += s * g; else orr += s * g;
                        }
                        ol *= 0.22f; orr *= 0.22f; lp1.process (ol, orr);
                        L[i] = ol; R[i] = orr;
                    }
                }
                break;
            }
            case 14: fdn.freeze = k[0] > 0.5f; fdn.set (6, 0.5f + k[1] * 0.015f, k[2], 0, 0.15f, 0.3f, 0.8f); fdnRun (L, R, n); break;
            case 16:
            {
                fdn.set (k[0], 1.3f, 8000, 20, 0.2f, 0.5f, 0.75f);
                slowEnv.set (sr, 5, k[2]);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    const float e = gainToDb (slowEnv.process (m));
                    const float g = dbToGain (-k[1] * clampf ((e + 45.0f) / 25.0f, 0.0f, 1.0f));
                    float a, b; fdn.process (m, a, b); L[i] = a * g; R[i] = b * g;
                }
                break;
            }
            case 17:
            {
                fdn.set (k[0], 0.9f, 12000, 15, 0.15f, 0.5f, 0.78f); fdnRun (L, R, n);
                hp1.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); }); hp2.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                lp1.set ([&] (Biquad& b) { b.lowPass (sr, k[2], 0.707); }); lp2.set ([&] (Biquad& b) { b.lowPass (sr, k[2], 0.707); });
                for (int i = 0; i < n; ++i) { hp1.process (L[i], R[i]); hp2.process (L[i], R[i]); lp1.process (L[i], R[i]); lp2.process (L[i], R[i]); }
                break;
            }
            case 18:
            {
                fdn.set (k[0], 1.2f, k[1], 25, 0.2f, 0.4f, 0.8f); fdnRun (L, R, n);
                const int hold = 1 + (int) (k[2] * 0.07f);
                const float q = std::pow (2.0f, 16.0f - k[2] * 0.08f);
                for (int i = 0; i < n; ++i)
                {
                    if (lofiCount <= 0) { lofiHoldL = std::round (L[i] * q) / q; lofiHoldR = std::round (R[i] * q) / q; lofiCount = (float) hold; }
                    lofiCount -= 1; L[i] = lofiHoldL; R[i] = lofiHoldR;
                }
                break;
            }
            case 23:
            {
                fdn.set (k[0], 0.9f, 6000, k[1], 0.05f, 0.3f, 0.8f); fdnRun (L, R, n);
                hp1.set ([&] (Biquad& b) { b.highPass (sr, 300, 0.707); }); lp1.set ([&] (Biquad& b) { b.lowPass (sr, k[2], 0.707); });
                for (int i = 0; i < n; ++i) { float m = 0.5f * (L[i] + R[i]), z = m; hp1.process (m, z); lp1.process (m, z); L[i] = R[i] = m * 1.3f; }
                break;
            }
            case 24:
            {
                fdn.set (3.0f, 1.3f, 8000, 10, 0.3f, 0.5f, 0.8f);
                const float glen = k[1] * 0.001f * (float) sr, rate = (0.5f + k[0] * 0.6f) / (float) sr * 1000.0f;
                for (int i = 0; i < n; ++i)
                {
                    float a, b; fdn.process (0.5f * (L[i] + R[i]), a, b);
                    wetBufL.push (a); wetBufR.push (b);
                    grainTimer += rate * 0.001f * 40.0f;
                    if (grainTimer >= 1.0f)
                    {
                        grainTimer -= 1.0f;
                        for (auto& g : grains) if (! g.on) { g = { (float) (rng.uni() * sr * 0.5 + glen), glen, 0, rng.bi() * k[2] * 0.01f, true }; break; }
                    }
                    float ol = a * 0.25f, orr = b * 0.25f;
                    for (auto& g : grains)
                    {
                        if (! g.on) continue;
                        const float w = std::sin (kPi * g.t / g.len);
                        const float s = wetBufL.read (g.pos) * w * w;
                        float pl, pr; panGains (g.pan, pl, pr);
                        ol += s * pl * 0.5f; orr += s * pr * 0.5f;
                        if ((g.t += 1.0f) >= g.len) g.on = false;
                    }
                    L[i] = ol; R[i] = orr;
                }
                break;
            }
            default: break;
        }
        (void) c;
    }
};
} // namespace vf
