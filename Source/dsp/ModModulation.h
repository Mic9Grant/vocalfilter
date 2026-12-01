// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 6: Modulation
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModModulation : Module
{
    DelayLine dL, dR, d3;
    Allpass1 apL[12], apR[12];
    FreqShifter fsL, fsR;
    GrainShifter gL, gR;
    Biquad2 lp, hp, xl, xh, hornHp, drumLp;
    Svf svL, svR;
    Env env;
    double ph = 0, ph2 = 0, carrier = 0;
    float fbL = 0, fbR = 0, hornSpd = 0.8f, drumSpd = 0.7f, shTarget = 0, shCur = 0, shPan = 0, shPanCur = 0, shTimer = 0, drift = 0;
    double hornPh = 0, drumPh = 0;

    void prepare (double s, int) override
    {
        sr = s;
        dL.prepare ((int) (sr * 0.08)); dR.prepare ((int) (sr * 0.08)); d3.prepare ((int) (sr * 0.08));
        gL.prepare (sr); gR.prepare (sr);
        env.set (sr, 5, 150);
        reset();
    }
    void reset() override
    {
        dL.reset(); dR.reset(); d3.reset();
        for (int i = 0; i < 12; ++i) { apL[i].reset(); apR[i].reset(); }
        fsL.reset(); fsR.reset(); gL.reset(); gR.reset(); lp.reset(); hp.reset(); xl.reset(); xh.reset(); hornHp.reset(); drumLp.reset();
        svL.reset(); svR.reset(); env.reset();
        ph = ph2 = carrier = 0; fbL = fbR = 0; shTarget = shCur = shPan = shPanCur = shTimer = drift = 0; hornPh = drumPh = 0;
    }
    inline float sinP (double p) const { return std::sin (kTwoPi * (float) p); }
    inline void adv (double& p, double hz) const { p += hz / sr; p -= std::floor (p); }

    void phaser (float* L, float* R, int n, int stages, float rate, float depth, float fb, bool vibe)
    {
        for (int i = 0; i < n; ++i)
        {
            adv (ph, rate);
            float lf = sinP (ph), rf = sinP (ph + 0.25);
            if (vibe) { lf = lf > 0 ? lf * lf : -std::sqrt (-lf); rf = lf; }
            const float fl = 200.0f * std::pow (15.0f, (0.5f + 0.5f * lf * depth)), fr = 200.0f * std::pow (15.0f, (0.5f + 0.5f * rf * depth));
            float a = L[i] + fbL * fb, b = R[i] + fbR * fb;
            for (int s = 0; s < stages; ++s)
            {
                const float mul = vibe ? (1.0f + (float) s * 0.9f) : 1.0f;
                apL[s].setFreq (sr, fl * mul); apR[s].setFreq (sr, fr * mul);
                a = apL[s].process (a); b = apR[s].process (b);
            }
            fbL = softClip (a); fbR = softClip (b);
            L[i] = (L[i] + a) * 0.6f; R[i] = (R[i] + b) * 0.6f;
        }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        const float ms = 0.001f * (float) sr;
        switch (t)
        {
            case 0: case 20: case 22:
            {
                if (t == 20) lp.set ([&] (Biquad& b) { b.lowPass (sr, 6000, 0.707); });
                for (int i = 0; i < n; ++i)
                {
                    float rate = k[0], depth = k[1] * 0.01f;
                    if (t == 22) { const float e = clampf (env.process (0.5f * (L[i] + R[i])) * k[0] * 0.05f, 0.0f, 1.0f); depth *= e; rate = k[2] * (1.0f + 4.0f * e); }
                    adv (ph, rate);
                    const float base = t == 0 ? k[2] * ms : 12.0f * ms;
                    dL.push (L[i]); dR.push (R[i]);
                    float a = dL.read (base + depth * 4.0f * ms * (1 + sinP (ph)) * 0.5f);
                    float b = dR.read (base + depth * 4.0f * ms * (1 + sinP (ph + 0.25)) * 0.5f);
                    if (t == 20) { lp.process (a, b); a += rng.bi() * k[2] * 0.00003f; b += rng.bi() * k[2] * 0.00003f; }
                    L[i] = (L[i] + a) * 0.7f; R[i] = (R[i] + b) * 0.7f;
                }
                break;
            }
            case 1: case 3:
            {
                const int nv = t == 1 ? std::max (2, std::min (6, (int) std::lround (k[2]))) : 3;
                for (int i = 0; i < n; ++i)
                {
                    adv (ph, k[0]); adv (ph2, 6.0);
                    const float m = 0.5f * (L[i] + R[i]);
                    dL.push (m);
                    float ol = 0, orr = 0;
                    for (int v = 0; v < nv; ++v)
                    {
                        const double p = ph + (double) v / nv;
                        const float dly = (8.0f + 4.0f * k[1] * 0.01f * (1 + sinP (p)) + 0.15f * sinP (ph2 + v * 0.3)) * ms;
                        const float s = dL.read (dly);
                        const float pan = t == 1 ? (2.0f * v / (nv - 1) - 1.0f) * 0.8f : (float) (v - 1) * k[2] * 0.01f;
                        float pl, pr; panGains (pan, pl, pr);
                        ol += s * pl; orr += s * pr;
                    }
                    const float g = 1.2f / std::sqrt ((float) nv);
                    L[i] = L[i] * 0.6f + ol * g; R[i] = R[i] * 0.6f + orr * g;
                }
                break;
            }
            case 2:
            {
                const float depth = 0.08f + std::round (k[0]) * 0.07f, w = k[1] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    adv (ph, 0.25);
                    const float m = 0.5f * (L[i] + R[i]);
                    dL.push (m);
                    const float a = dL.read ((6.0f + depth * sinP (ph) * 3.0f) * ms), b = dL.read ((6.0f - depth * sinP (ph) * 3.0f) * ms);
                    L[i] = m * 0.7f + (a - b * 0.3f * w) * 0.6f; R[i] = m * 0.7f + (b - a * 0.3f * w) * 0.6f;
                }
                break;
            }
            case 4: case 6:
            {
                const float fb = t == 4 ? k[2] * 0.01f : -k[2] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    adv (ph, k[0]);
                    const float dl = (0.3f + k[1] * 0.05f * (1 + sinP (ph))) * ms, dr = (0.3f + k[1] * 0.05f * (1 + sinP (ph + 0.25))) * ms;
                    const float a = dL.read (dl), b = dR.read (dr);
                    dL.push (softClip (L[i] + a * fb)); dR.push (softClip (R[i] + b * fb));
                    if (t == 4) { L[i] = (L[i] + a) * 0.6f; R[i] = (R[i] + b) * 0.6f; }
                    else { L[i] = (L[i] - a) * 0.6f; R[i] = (R[i] - b) * 0.6f; }
                }
                break;
            }
            case 5:
            {
                const float D = 2.5f * ms;
                for (int i = 0; i < n; ++i)
                {
                    adv (ph, k[0]);
                    const float dry = dL.read (D), dryR = dR.read (D);
                    const float wl = dL.read (D + D * k[1] * 0.01f * sinP (ph) + 1), wr = dR.read (D + D * k[1] * 0.01f * sinP (ph + 0.1) + 1);
                    dL.push (L[i] + wl * k[2] * 0.005f); dR.push (R[i] + wr * k[2] * 0.005f);
                    L[i] = (dry - wl) * 0.7f + dry * 0.3f; R[i] = (dryR - wr) * 0.7f + dryR * 0.3f;
                }
                break;
            }
            case 7: phaser (L, R, n, 6, k[0], k[1] * 0.01f, k[2] * 0.01f, false); break;
            case 8: phaser (L, R, n, 4, k[0], k[1] * 0.01f, k[2] * 0.01f, false); break;
            case 9: phaser (L, R, n, 12, k[0], k[1] * 0.01f, k[2] * 0.01f, false); break;
            case 19:
            {
                phaser (L, R, n, 4, k[0], k[1] * 0.01f, 0.2f, true);
                if (k[2] > 0.5f) for (int i = 0; i < n; ++i) { L[i] *= 1.2f; R[i] *= 1.2f; }
                break;
            }
            case 10: case 17:
            {
                const float hz = k[0];
                for (int i = 0; i < n; ++i)
                {
                    const float spread = t == 17 ? k[2] * 0.01f : 0.0f;
                    const float fb = t == 10 ? k[2] * 0.01f : k[1] * 0.01f;
                    const float a = fsL.process (L[i] + fbL * fb, hz, sr), b = fsR.process (R[i] + fbR * fb, hz * (1.0f - 2.0f * spread), sr);
                    fbL = softClip (a); fbR = softClip (b);
                    if (t == 10) { L[i] = (L[i] + a) * 0.5f * (1 + k[1] * 0.005f); R[i] = (R[i] + b) * 0.5f * (1 + k[1] * 0.005f); }
                    else { L[i] = a; R[i] = b; }
                }
                break;
            }
            case 11:
            {
                const float A = (stToRatio (k[1] * 0.01f) - 1.0f) * (float) sr / (kTwoPi * k[0]);
                for (int i = 0; i < n; ++i)
                {
                    adv (ph, k[0]);
                    dL.push (L[i]); dR.push (R[i]);
                    const float d = A * (1 + sinP (ph)) + 2;
                    L[i] = dL.read (d); R[i] = dR.read (d);
                }
                break;
            }
            case 12: case 18:
            {
                for (int i = 0; i < n; ++i)
                {
                    adv (ph, k[0]);
                    float s = sinP (ph);
                    if (t == 12) s = lerp (s, s >= 0 ? 1.0f : -1.0f, k[2] * 0.01f);
                    const float g = 1.0f - k[1] * 0.01f * (0.5f + 0.5f * s);
                    L[i] *= g; R[i] *= g;
                }
                break;
            }
            case 13:
            {
                xl.set ([&] (Biquad& b) { b.lowPass (sr, k[2], 0.707); }); xh.set ([&] (Biquad& b) { b.highPass (sr, k[2], 0.707); });
                for (int i = 0; i < n; ++i)
                {
                    adv (ph, k[0]);
                    float lL = L[i], lR = R[i], hL = L[i], hR = R[i];
                    xl.process (lL, lR); xh.process (hL, hR);
                    const float s = sinP (ph), d = k[1] * 0.01f;
                    const float gl = 1 - d * (0.5f + 0.5f * s), gh = 1 - d * (0.5f - 0.5f * s);
                    L[i] = lL * gl + hL * gh; R[i] = lR * gl + hR * gh;
                }
                break;
            }
            case 14:
            {
                for (int i = 0; i < n; ++i)
                {
                    adv (ph, k[0]);
                    float s = sinP (ph); s = lerp (s, s >= 0 ? 1.0f : -1.0f, k[2] * 0.01f);
                    float pl, pr; panGains (s * k[1] * 0.01f, pl, pr);
                    const float m = 0.5f * (L[i] + R[i]);
                    L[i] = m * pl; R[i] = m * pr;
                }
                break;
            }
            case 15:
            {
                hornHp.set ([&] (Biquad& b) { b.highPass (sr, 800, 0.707); }); drumLp.set ([&] (Biquad& b) { b.lowPass (sr, 800, 0.707); });
                const bool fast = k[0] > 0.5f;
                const float hT = fast ? 6.7f : 0.8f, dT = fast ? 5.8f : 0.66f;
                for (int i = 0; i < n; ++i)
                {
                    hornSpd += (hT - hornSpd) * (float) (1.6 / sr); drumSpd += (dT - drumSpd) * (float) (0.6 / sr);
                    adv (hornPh, hornSpd); adv (drumPh, drumSpd);
                    const float m = 0.5f * (L[i] + R[i]);
                    float h = m, z = m, d = m, z2 = m;
                    hornHp.process (h, z); drumLp.process (d, z2);
                    dL.push (h);
                    const float hs = sinP (hornPh), ds = sinP (drumPh), depth = k[1] * 0.01f;
                    const float hv = dL.read ((1.0f + 0.35f * depth * hs) * ms) * (1.0f - 0.35f * depth * (0.5f + 0.5f * sinP (hornPh + 0.25)));
                    const float dv = d * (1.0f - 0.25f * depth * (0.5f + 0.5f * ds));
                    const float bal = k[2] * 0.01f;
                    float pl, pr; panGains (hs * 0.8f * depth, pl, pr);
                    float ql, qr; panGains (ds * 0.5f * depth, ql, qr);
                    L[i] = hv * pl * (0.5f + bal) + dv * ql * (1.5f - bal);
                    R[i] = hv * pr * (0.5f + bal) + dv * qr * (1.5f - bal);
                }
                break;
            }
            case 16:
            {
                float f = k[0];
                if (k[2] > 0.5f && c.voiced) f = c.pitchHz * (k[0] / 300.0f);
                drift = clampf (drift + rng.bi() * 0.02f * k[1] * 0.01f, -0.3f, 0.3f);
                f *= 1.0f + drift;
                for (int i = 0; i < n; ++i) { adv (carrier, f); const float s = sinP (carrier); L[i] *= s; R[i] *= s; }
                break;
            }
            case 21:
            {
                const float r = stToRatio (k[0] * 0.01f);
                const float d = k[1] * ms, w = (float) (sr * 0.03);
                for (int i = 0; i < n; ++i)
                {
                    gL.push (L[i]); gR.push (R[i]);
                    L[i] = 0.6f * L[i] + 0.6f * gL.read (r, w, d); R[i] = 0.6f * R[i] + 0.6f * gR.read (1.0f / r, w, d * 0.8f);
                }
                break;
            }
            case 23:
            {
                const float smooth = coefFromMs (sr, 1.0f + k[2] * 1.5f);
                for (int i = 0; i < n; ++i)
                {
                    shTimer += k[0] / (float) sr;
                    if (shTimer >= 1) { shTimer -= 1; shTarget = rng.bi(); shPan = rng.bi(); }
                    shCur = shTarget + smooth * (shCur - shTarget); shPanCur = shPan + smooth * (shPanCur - shPan);
                    const float f = 1200.0f * std::pow (6.0f, shCur * k[1] * 0.01f);
                    svL.set (sr, f, 1.2); svR.g = svL.g; svR.k = svL.k;
                    svL.process (L[i]); svR.process (R[i]);
                    float pl, pr; panGains (shPanCur * k[1] * 0.01f, pl, pr);
                    const float m = 0.5f * (svL.lp + svR.lp);
                    L[i] = lerp (svL.lp, m * pl, 0.6f); R[i] = lerp (svR.lp, m * pr, 0.6f);
                }
                break;
            }
            case 24:
            {
                float f = k[0];
                if (k[2] > 0.5f && c.voiced) f = c.pitchHz * (k[0] / 200.0f);
                for (int i = 0; i < n; ++i)
                {
                    adv (carrier, f);
                    dL.push (L[i]); dR.push (R[i]);
                    const float d = (1.0f + k[1] * 0.01f * 0.9f * sinP (carrier)) * ms;
                    L[i] = dL.read (d); R[i] = dR.read (d);
                }
                break;
            }
            default: break;
        }
    }
};
} // namespace vf
