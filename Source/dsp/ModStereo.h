// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 8: Stereo Imaging & Spatialization
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModStereo : Module
{
    DelayLine dM, dL, dR;
    Biquad2 b0, b1, b2, b3;
    Biquad pinnaL, pinnaR, shadowL, shadowR, extra;
    Allpass1 ap[6];
    FreqShifter fsL, fsR;
    DiffuserAP df[3];
    Env env;
    double ph = 0, ph2 = 0, rot = 0;
    float dynW = 1;

    void prepare (double s, int) override
    {
        sr = s;
        dM.prepare ((int) (sr * 0.12)); dL.prepare ((int) (sr * 0.12)); dR.prepare ((int) (sr * 0.12));
        const float ms[3] = { 7.3f, 11.9f, 17.1f };
        for (int i = 0; i < 3; ++i) { df[i].prepare ((int) (sr * 0.03)); df[i].len = (int) (sr * ms[i] * 0.001); df[i].g = 0.6f; }
        env.set (sr, 10, 200);
        reset();
    }
    void reset() override
    {
        dM.reset(); dL.reset(); dR.reset(); b0.reset(); b1.reset(); b2.reset(); b3.reset();
        pinnaL.reset(); pinnaR.reset(); shadowL.reset(); shadowR.reset(); extra.reset();
        for (auto& a : ap) a.reset();
        fsL.reset(); fsR.reset(); for (auto& d : df) d.reset(); env.reset();
        ph = ph2 = rot = 0; dynW = 1;
    }

    // HRTF-style binaural placement (ITD + head shadow + pinna notch + distance)
    void binaural (float* L, float* R, int n, float azDeg, float elDeg, float dist)
    {
        const float az = azDeg * kPi / 180.0f, s = std::sin (az);
        const float itd = std::fabs (s) * 0.00066f * (float) sr;
        const float shadowHz = 20000.0f - 17000.0f * std::fabs (s);
        const float notch = 6000.0f + 4000.0f * clampf (elDeg / 90.0f, -0.5f, 1.0f);
        const bool rear = std::cos (az) < 0;
        pinnaL.peak (sr, notch, 4.0, -9.0); pinnaR.peak (sr, notch, 4.0, -9.0);
        if (s >= 0) { shadowL.lowPass (sr, shadowHz, 0.707); shadowR.identity(); } else { shadowR.lowPass (sr, shadowHz, 0.707); shadowL.identity(); }
        extra.highShelf (sr, 4000, rear ? -5.0 : (elDeg > 30 ? 2.0 : 0.0));
        const float dg = 1.0f / (1.0f + dist * 2.0f), ild = 1.0f - 0.45f * std::fabs (s);
        b0.set ([&] (Biquad& b) { b.lowPass (sr, 20000.0 - dist * 14000.0, 0.707); });
        for (int i = 0; i < n; ++i)
        {
            float m = extra.process (0.5f * (L[i] + R[i]));
            dM.push (m);
            float l = s >= 0 ? dM.read (itd) * ild : m;
            float r = s < 0 ? dM.read (itd) * ild : m;
            l = pinnaL.process (shadowL.process (l)); r = pinnaR.process (shadowR.process (r));
            b0.process (l, r);
            L[i] = l * dg; R[i] = r * dg;
        }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx&) override
    {
        const float ms = 0.001f * (float) sr;
        switch (t)
        {
            case 0:
            {
                b0.set ([&] (Biquad& b) { b.highPass (sr, k[1], 0.707); });
                const float w = k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]); float s = 0.5f * (L[i] - R[i]), z = s;
                    b0.process (s, z);
                    s *= w; L[i] = m + s; R[i] = m - s;
                }
                break;
            }
            case 1:
            {
                b0.set ([&] (Biquad& b) { b.peak (sr, 300, 1.0, -k[0]); }); b1.set ([&] (Biquad& b) { b.peak (sr, 4000, 0.8, k[1]); });
                b2.set ([&] (Biquad& b) { b.highShelf (sr, 10000, k[2]); });
                for (int i = 0; i < n; ++i)
                {
                    float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]), z1 = m, z2 = s;
                    b0.process (s, z2); b2.process (s, z2); b1.process (m, z1);
                    L[i] = m + s; R[i] = m - s;
                }
                break;
            }
            case 2: case 16: case 17:
            {
                for (int a = 0; a < 4; ++a) ap[a].setFreq (sr, (t == 2 ? k[1] : 900.0f) * (1.0f + a * 0.8f));
                b0.set ([&] (Biquad& b) { b.highPass (sr, t == 17 ? k[1] : 150.0f, 0.707); });
                float w = k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]); const float so = 0.5f * (L[i] - R[i]);
                    float x = m; for (int a = 0; a < 4; ++a) x = ap[a].process (x);
                    float sd = (x - m) * 0.5f, z = sd;
                    b0.process (sd, z);
                    if (t == 16)
                    {
                        const float lvl = gainToDb (env.process (m));
                        const float tg = 1.0f + (k[0] * 0.01f - 1.0f) * clampf ((lvl - k[1]) / 12.0f, 0.0f, 1.0f);
                        const float c = coefFromMs (sr, k[2]);
                        dynW = tg + c * (dynW - tg);
                        w = dynW - 1.0f;
                        const float s = so * dynW + sd * w;
                        L[i] = m + s; R[i] = m - s; continue;
                    }
                    const float s = so + sd * w;
                    L[i] = m + s; R[i] = m - s;
                }
                break;
            }
            case 3:
            {
                const float d = (float) sr / k[1], w = k[0] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]); dM.push (m);
                    const float c = dM.read (d) * 0.5f * w, s = 0.5f * (L[i] - R[i]);
                    L[i] = m + c + s; R[i] = m - c - s;
                }
                break;
            }
            case 4:
            {
                const float d = k[0] * ms, lv = dbToGain (k[2]);
                const bool right = k[1] > 0.5f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]); dM.push (m);
                    const float del = dM.read (d) * lv;
                    if (right) { L[i] = m; R[i] = del; } else { L[i] = del; R[i] = m; }
                }
                break;
            }
            case 5:
            {
                b0.set ([&] (Biquad& b) { b.lowPass (sr, k[0], 0.707); }); b1.set ([&] (Biquad& b) { b.lowPass (sr, k[0], 0.707); });
                for (int i = 0; i < n; ++i)
                {
                    float lL = L[i], lR = R[i]; b0.process (lL, lR); b1.process (lL, lR);
                    const float mono = 0.5f * (lL + lR);
                    L[i] = L[i] - lL + mono; R[i] = R[i] - lR + mono;
                }
                break;
            }
            case 6:
            {
                const int p = (int) std::lround (k[0]); const float g = dbToGain (k[1]);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]) * g;
                    L[i] = p == 2 ? 0.0f : (p == 1 ? m : m * 1.41f); R[i] = p == 0 ? 0.0f : (p == 1 ? m : m * 1.41f);
                }
                break;
            }
            case 7: case 8: binaural (L, R, n, k[0], k[1], k[2] * 0.01f); break;
            case 9: binaural (L, R, n, k[0] * 0.9f, k[1] * 0.81f, k[2] * 0.01f); break;
            case 10:
            {
                const float depth = k[1] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    ph += k[0] / sr; ph -= std::floor (ph);
                    const float x = std::sin (kTwoPi * (float) ph) * 3.0f * depth;
                    const float r = std::sqrt (x * x + 0.25f);
                    dM.push (0.5f * (L[i] + R[i]));
                    const float s = dM.read (r * 0.012f * (float) sr) / (r + 0.5f);
                    float pl, pr; panGains (x / (r + 0.3f) * k[2] * 0.01f, pl, pr);
                    L[i] = s * pl; R[i] = s * pr;
                }
                break;
            }
            case 11: case 24:
            {
                const float d = k[0] * 0.01f, air = t == 11 ? k[1] * 0.01f : 0.6f, room = t == 11 ? k[2] * 0.01f : d;
                b0.set ([&] (Biquad& b) { b.lowPass (sr, 20000.0 * std::pow (0.12, d * air), 0.707); });
                const float g = dbToGain (-d * 12.0f);
                for (int i = 0; i < n; ++i)
                {
                    float l = L[i], r = R[i]; b0.process (l, r);
                    float x = 0.5f * (l + r); for (auto& f : df) x = f.process (x);
                    dL.push (x);
                    L[i] = l * g + room * 0.5f * dL.read (9.1f * ms); R[i] = r * g + room * 0.5f * dL.read (13.7f * ms);
                }
                break;
            }
            case 12:
            {
                const float tm[6] = { 4.1f, 7.7f, 11.3f, 15.9f, 21.1f, 27.4f };
                const float sz = 0.5f + k[1] * 0.02f, dist = k[2] * 0.01f;
                float pl, pr; panGains (k[0] / 90.0f, pl, pr);
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]); dM.push (m);
                    float el = 0, er = 0;
                    for (int tp = 0; tp < 6; ++tp)
                    {
                        const float s = dM.read (tm[tp] * sz * ms) * (0.5f - tp * 0.06f);
                        const float side = (tp & 1) ? -k[0] / 90.0f : k[0] / 90.0f;
                        float ql, qr; panGains (clampf (side * 0.6f + (tp & 2 ? 0.4f : -0.4f), -1, 1), ql, qr);
                        el += s * ql; er += s * qr;
                    }
                    L[i] = m * pl * (1 - dist * 0.6f) + el * (0.3f + dist); R[i] = m * pr * (1 - dist * 0.6f) + er * (0.3f + dist);
                }
                break;
            }
            case 13:
            {
                for (int i = 0; i < n; ++i)
                {
                    rot += k[1] / sr; rot -= std::floor (rot);
                    const float a = k[0] * kPi / 180.0f + kTwoPi * (float) rot;
                    const float c = std::cos (a), s = std::sin (a), l = L[i], r = R[i];
                    L[i] = l * c - r * s; R[i] = l * s + r * c;
                }
                break;
            }
            case 14: if (k[0] > 0.5f) for (int i = 0; i < n; ++i) std::swap (L[i], R[i]); break;
            case 15: for (int i = 0; i < n; ++i) { if (k[0] > 0.5f) L[i] = -L[i]; if (k[1] > 0.5f) R[i] = -R[i]; } break;
            case 18:
            {
                const float w = k[0] * 0.01f, sz = k[1] / 12.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]); dM.push (m);
                    const float a = dM.read (3.1f * sz * ms) * 0.5f - dM.read (8.3f * sz * ms) * 0.3f + dM.read (12.0f * sz * ms) * 0.2f;
                    const float b = dM.read (4.7f * sz * ms) * 0.5f - dM.read (6.9f * sz * ms) * 0.3f + dM.read (10.4f * sz * ms) * 0.2f;
                    L[i] = m + a * w; R[i] = m + b * w;
                }
                break;
            }
            case 19:
            {
                const bool remove = k[0] > 0.5f; const float f = k[1] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]);
                    if (! remove) { const float o = m - f * std::fabs (s) * (m >= 0 ? 1.0f : -1.0f) * 0.5f; L[i] = R[i] = o; }
                    else { L[i] = lerp (L[i], s, f); R[i] = lerp (R[i], -s, f); }
                }
                break;
            }
            case 20: { const float f = 1.0f - k[0] * 0.01f; for (int i = 0; i < n; ++i) { const float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]) * f; L[i] = m + s; R[i] = m - s; } break; }
            case 21:
            {
                for (int i = 0; i < n; ++i)
                {
                    ph += k[0] / sr; ph -= std::floor (ph);
                    const float p = k[1] * 0.01f * (0.6f * std::sin (kTwoPi * (float) ph) + 0.4f * std::sin (kTwoPi * (float) ph * 1.618f + 1.0f));
                    float pl, pr; panGains (p, pl, pr);
                    const float m = 0.5f * (L[i] + R[i]); L[i] = m * pl; R[i] = m * pr;
                }
                break;
            }
            case 22:
            {
                const float lv = k[1] * 0.01f;
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (L[i] + R[i]);
                    L[i] += fsL.process (m, k[0] * 0.5f, sr) * lv; R[i] += fsR.process (m, -k[0] * 0.5f, sr) * lv;
                }
                break;
            }
            case 23:
            {
                b0.set ([&] (Biquad& b) { b.lowPass (sr, k[1], 0.707); });
                const float a = k[0] * 0.01f * 0.6f, norm = 1.0f / (1.0f + a * 0.5f);
                for (int i = 0; i < n; ++i)
                {
                    dL.push (L[i]); dR.push (R[i]);
                    float xl = dR.read (0.3f * ms), xr = dL.read (0.3f * ms); b0.process (xl, xr);
                    L[i] = (L[i] + xl * a) * norm; R[i] = (R[i] + xr * a) * norm;
                }
                break;
            }
            default: break;
        }
    }
};
} // namespace vf
