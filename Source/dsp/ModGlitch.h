// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 11: Time, Rhythm, Glitch & Stutter (tempo-synced, seeded)
#pragma once
#include "ModuleBase.h"

namespace vf
{
struct ModGlitch : Module
{
    DelayLine bL, bR, rvL, rvR;
    Fdn fdn;
    GrainShifter gsL, gsR;
    Fft ffts[5];          // 1024 .. 16384, built in prepare() so the audio thread never allocates
    Fft* fft = nullptr;
    std::vector<float> pwin, pout;
    std::vector<std::complex<float>> pbuf;
    int pN = 8192, pHop = 2048, pPos = 0;
    double pD = 0;
    long long lastSlot = LLONG_MIN, lastBar = LLONG_MIN;
    bool active = false;
    int action = 0, perm[64] {};
    float fxMix = 0, srcBack = 0, loopPos = 0, tapeD = 0, grainPh = 0, gD1 = 0, gD2 = 0, gate = 1, swingX = 0;
    long long lastPaulRefresh = LLONG_MIN;

    void prepare (double s, int) override
    {
        sr = s;
        bL.prepare ((int) (sr * 10)); bR.prepare ((int) (sr * 10)); rvL.prepare ((int) (sr * 5)); rvR.prepare ((int) (sr * 5));
        fdn.prepare (sr); gsL.prepare (sr); gsR.prepare (sr);
        for (int i = 0; i < 5; ++i) ffts[i].prepare (1024 << i);
        fft = &ffts[3];
        pwin.assign (16384, 0.0f); pout.assign (16384 * 2, 0.0f); pbuf.assign (16384, {});
        reset();
    }
    void reset() override
    {
        bL.reset(); bR.reset(); rvL.reset(); rvR.reset(); fdn.reset(); gsL.reset(); gsR.reset();
        std::fill (pout.begin(), pout.end(), 0.0f); pPos = 0; pD = 0;
        lastSlot = lastBar = LLONG_MIN; active = false; action = 0; fxMix = 0; srcBack = 0; loopPos = 0; tapeD = 0;
        grainPh = 0; gD1 = gD2 = 0; gate = 1; swingX = 0; lastPaulRefresh = LLONG_MIN;
        for (int i = 0; i < 64; ++i) perm[i] = i;
    }
    void decide (const Ctx& c, long long slot, uint64_t salt) { rng.seed (c.seed ^ ((uint64_t) slot * 0x9E3779B97F4A7C15ull) ^ salt); }

    // read with a short crossfade around loop wraps
    static inline float loopWin (float j, float len, float fade)
    {
        const float p = std::fmod (j, len);
        return std::min (1.0f, std::min (p / fade, (len - p) / fade));
    }
    // two-tap granular read for time-stretching (constant pitch), target lag D
    inline void stretchRead (float D, float grainLen, float& oL, float& oR)
    {
        grainPh += 1.0f / grainLen;
        if (grainPh >= 1.0f) { grainPh -= 1.0f; gD1 = D; }
        float p2 = grainPh + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
        if (std::fabs (p2) < 1.0f / grainLen) gD2 = D;
        const float w1 = std::sin (kPi * grainPh), w2 = std::sin (kPi * p2);
        oL = bL.read (gD1) * w1 * w1 + bL.read (gD2) * w2 * w2;
        oR = bR.read (gD1) * w1 * w1 + bR.read (gD2) * w2 * w2;
        gD1 -= 0.0f; gD2 -= 0.0f;
    }
    void paul (float factor, float& oL, float& oR)
    {
        if (pPos == 0)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const DelayLine& b = ch == 0 ? bL : bR;
                for (int i = 0; i < pN; ++i)
                {
                    const float w = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) pN);
                    pbuf[(size_t) i] = { b.read ((float) pD + (float) (pN - i)) * w, 0.0f };
                }
                fft->transform (pbuf.data(), false);
                for (int kk = 1; kk < pN / 2; ++kk) { const float m = std::abs (pbuf[(size_t) kk]); pbuf[(size_t) kk] = std::polar (m, rng.uni() * kTwoPi); pbuf[(size_t) (pN - kk)] = std::conj (pbuf[(size_t) kk]); }
                pbuf[0] = 0; pbuf[(size_t) pN / 2] = 0;
                fft->transform (pbuf.data(), true);
                for (int i = 0; i < pN; ++i)
                {
                    const float w = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) pN);
                    pout[(size_t) (ch * 16384 + i)] += pbuf[(size_t) i].real() * w * 0.5f;
                }
            }
            pD += pHop * (1.0 - 1.0 / factor);
            if (pD > sr * 9.0 - pN) pD = 0;
        }
        oL = pout[(size_t) pPos]; oR = pout[(size_t) (16384 + pPos)];
        if (++pPos >= pHop)
        {
            pPos = 0;
            for (int ch = 0; ch < 2; ++ch)
            {
                float* o = pout.data() + ch * 16384;
                std::memmove (o, o + pHop, sizeof (float) * (size_t) (pN - pHop));
                std::fill (o + pN - pHop, o + pN, 0.0f);
            }
        }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        const double spb = 60.0 / std::max (20.0, c.bpm) * sr;   // samples per beat
        static const uint8_t pats[8][16] = {
            { 1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0 }, { 1,1,0,1,1,0,1,0,1,1,0,1,1,0,1,0 }, { 1,0,0,1,0,0,1,0,1,0,0,1,0,0,1,0 }, { 1,1,1,0,1,1,1,0,1,1,1,0,1,0,1,0 },
            { 1,0,1,1,0,1,1,0,1,0,1,1,0,1,0,1 }, { 1,1,0,0,1,1,0,0,1,1,0,0,1,0,1,0 }, { 1,0,0,0,1,0,1,0,1,0,0,0,1,0,1,1 }, { 0,1,0,1,0,1,0,1,0,1,0,1,0,1,1,1 } };

        if (t == 11)
        {
            const float win = k[1];
            int N = 1024; while (N < (int) (win * sr) && N < 16384) N <<= 1;
            if (N != pN || fft->n != N)
            {
                pN = N; pHop = N / 4;
                int idx = 0; while ((1024 << idx) < N && idx < 4) ++idx;
                fft = &ffts[idx];
                std::fill (pout.begin(), pout.end(), 0.0f); pPos = 0;
            }
        }
        if (t == 8) fdn.set (k[1], 1.2f, 7000, 0, 0.2f, 0.5f, 0.8f);

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            bL.push (inL); bR.push (inR);
            const double pos = c.playing ? c.ppq + c.ppqPerSample * i : (c.samplesSinceStart + i) * c.bpm / 60.0 / sr;
            float oL = inL, oR = inR;
            bool fx = false;
            auto slotOf = [&] (double beats, long long& slot, float& j, float& len)
            {
                slot = (long long) std::floor (pos / beats);
                len = (float) (beats * spb);
                j = (float) ((pos - (double) slot * beats) * spb);
            };
            long long slot; float j, len;
            switch (t)
            {
                case 0: case 1: case 13: case 15:
                {
                    const double div = t == 13 || t == 15 ? divBeats ((int) std::lround (k[2])) : divBeats ((int) std::lround (k[0]));
                    const double dslot = std::max (1.0, div);
                    long long ds; float dj, dlen; slotOf (dslot, ds, dj, dlen);
                    if (ds != lastSlot) { lastSlot = ds; decide (c, ds, (uint64_t) t); active = rng.uni() * 100.0f < (t == 13 ? k[1] : (t == 15 ? k[1] : k[1])); }
                    float rep = (float) (div * spb);
                    if (t == 13 || t == 15) rep = k[0] * 0.001f * (float) sr;
                    if (! active || c.samplesSinceStart + i < rep) break;   // nothing recorded yet to repeat
                    if (t == 13) rep = k[0] * 0.001f * (float) sr;
                    if (t == 15) rep = k[0] * 0.001f * (float) sr;
                    const float D = dj + rep - std::fmod (dj, rep);
                    const int repIdx = (int) (dj / rep);
                    float g = loopWin (dj, rep, std::min (rep * 0.25f, (float) sr * 0.002f));
                    if (t == 0) g *= std::pow (1.0f - k[2] * 0.01f, (float) repIdx);
                    if (t == 1 && std::fmod (dj, rep) > rep * k[2] * 0.01f) g = 0;
                    oL = bL.read (D) * g; oR = bR.read (D) * g; fx = true;
                    break;
                }
                case 2: case 3:
                {
                    const double group = std::max (1.0f, std::round (k[1])) * 4.0;
                    slotOf (group, slot, j, len);
                    const float rl = (float) (divBeats ((int) std::lround (k[0])) * spb);
                    if (t == 2)
                    {
                        const float startAt = len - rl;
                        if (j >= startAt) { const float x = (j - startAt) / rl; const float rate = std::pow (1.0f - x, k[2]); tapeD += 1.0f - rate; fx = true; }
                        else tapeD = 0;
                    }
                    else
                    {
                        if (j < rl) { const float x = j / rl; const float rate = std::pow (x, k[2]); tapeD += 1.0f - rate; fx = true; }
                        else tapeD = std::max (0.0f, tapeD - 4.0f);
                        if (tapeD > 0) fx = true;
                    }
                    if (fx) { const float g = t == 3 && j < rl ? std::min (1.0f, j / rl * 3.0f) : 1.0f; oL = bL.read (tapeD) * g; oR = bR.read (tapeD) * g; }
                    break;
                }
                case 4: case 16:
                {
                    const double div = divBeats ((int) std::lround (k[0]));
                    slotOf (div, slot, j, len);
                    if (slot != lastSlot) { lastSlot = slot; decide (c, slot, 4); active = rng.uni() * 100.0f < k[t == 4 ? 2 : 2]; }
                    if (! active) break;
                    const float cycles = t == 4 ? 2.0f : 1.0f;
                    const float A = k[1] * 0.01f * len / cycles * 0.5f;
                    const float D = A * (0.5f - 0.5f * std::cos (kTwoPi * cycles * j / len)) + 1.0f;
                    oL = bL.read (D); oR = bR.read (D); fx = true;
                    break;
                }
                case 5:
                {
                    const double div = divBeats ((int) std::lround (k[0]));
                    slot = (long long) std::floor (pos / div);
                    const int step = (int) (((slot % 16) + 16) % 16);
                    const float tg = pats[std::max (0, std::min (7, (int) std::lround (k[1])))][step] ? 1.0f : 0.0f;
                    const float cf = coefFromMs (sr, 0.5f + k[2] * 0.3f);
                    gate = tg + cf * (gate - tg);
                    oL = inL * gate; oR = inR * gate; fx = true;
                    break;
                }
                case 6:
                {
                    const double div = divBeats ((int) std::lround (k[2]));
                    slotOf (div, slot, j, len);
                    const float ph = j / len;
                    const float g = 1.0f - k[0] * 0.01f * std::pow (1.0f - ph, k[1]);
                    oL = inL * g; oR = inR * g; fx = true;
                    break;
                }
                case 7: case 22:
                {
                    const double div = divBeats ((int) std::lround (k[0]));
                    slotOf (div, slot, j, len);
                    if (slot != lastSlot)
                    {
                        lastSlot = slot; decide (c, slot, 7);
                        const long long barsEvery = t == 7 ? std::max (1LL, (long long) std::lround (k[2])) : 1;
                        const long long bar = (long long) std::floor (pos / 4.0);
                        active = (bar % barsEvery == 0) && rng.uni() * 100.0f < k[1] && (t == 7 || (slot & 1));
                    }
                    if (! active) break;
                    const float D = 2.0f * j + 1.0f, g = loopWin (j, len, (float) sr * 0.003f);
                    oL = bL.read (D) * g; oR = bR.read (D) * g; fx = true;
                    break;
                }
                case 8:
                {
                    float a, b; fdn.process (0.5f * (inL + inR), a, b);
                    rvL.push (a); rvR.push (b);
                    const double div = divBeats ((int) std::lround (k[0]));
                    slotOf (div, slot, j, len);
                    const float D = 2.0f * j + 1.0f, g = loopWin (j, len, (float) sr * 0.004f) * dbToGain (k[2]);
                    oL = inL + rvL.read (D) * g; oR = inR + rvR.read (D) * g; fx = true;
                    break;
                }
                case 9: case 10:
                {
                    const double div = divBeats ((int) std::lround (k[1]));
                    slotOf (div, slot, j, len);
                    const float f = std::max (1.0f, k[0]);
                    const float D = t == 9 ? j * (1.0f - 1.0f / f) : (f - 1.0f) * (len - j);
                    stretchRead (D + 1.0f, k[2] * 0.001f * (float) sr, oL, oR);
                    fx = true;
                    break;
                }
                case 11:
                {
                    const double group = std::max (1.0f, std::round (k[2])) * 4.0;
                    const long long g = (long long) std::floor (pos / group);
                    if (g != lastPaulRefresh) { lastPaulRefresh = g; pD = 0; }
                    rng.seed (c.seed ^ 0x51ull ^ (uint64_t) (c.samplesSinceStart + i));
                    paul (k[0], oL, oR); fx = true;
                    break;
                }
                case 12:
                {
                    const double div = divBeats ((int) std::lround (k[0]));
                    slotOf (div, slot, j, len);
                    if (slot != lastSlot) { lastSlot = slot; decide (c, slot, 12); active = rng.uni() * 100.0f < k[1]; srcBack = (float) (1 + (int) (rng.uni() * 4)) * len; }
                    if (! active) { gsL.push (inL); gsR.push (inR); break; }
                    const float g = loopWin (j, len, (float) sr * 0.003f);
                    const float a = bL.read (srcBack) * g, b = bR.read (srcBack) * g;
                    if (std::fabs (k[2]) > 0.05f) { const float r = stToRatio (k[2]); oL = gsL.process (a, r, (float) (sr * 0.03)); oR = gsR.process (b, r, (float) (sr * 0.03)); }
                    else { gsL.push (a); gsR.push (b); oL = a; oR = b; }
                    fx = true;
                    break;
                }
                case 14:
                {
                    const double div = divBeats ((int) std::lround (k[1]));
                    slotOf (div, slot, j, len);
                    if (slot != lastSlot) { lastSlot = slot; decide (c, slot, 14); active = rng.uni() * 100.0f < k[0]; action = (int) (rng.uni() * 4); }
                    if (! active) { gsL.push (inL); gsR.push (inR); break; }
                    const float fade = (float) sr * 0.002f;
                    if (action == 0) { const float rep = len * 0.5f, D = j + rep - std::fmod (j, rep), g = loopWin (j, rep, fade); oL = bL.read (D) * g; oR = bR.read (D) * g; }
                    else if (action == 1) { const float D = 2 * j + 1, g = loopWin (j, len, fade); oL = bL.read (D) * g; oR = bR.read (D) * g; }
                    else if (action == 2) { const float r = stToRatio (k[2]); oL = gsL.process (inL, r, (float) (sr * 0.03)); oR = gsR.process (inR, r, (float) (sr * 0.03)); }
                    else { oL = oR = 0; }
                    if (action != 2) { gsL.push (inL); gsR.push (inR); }
                    fx = true;
                    break;
                }
                case 17: case 18:
                {
                    const double div = divBeats ((int) std::lround (k[0]));
                    slotOf (div, slot, j, len);
                    if (slot != lastSlot) { lastSlot = slot; decide (c, slot, 17); active = rng.uni() * 100.0f < k[1]; }
                    if (! active) break;
                    const float D = t == 17 ? j * 0.5f + 1.0f : j + len - std::fmod (2.0f * j, len);
                    const float g = t == 17 ? loopWin (j, len, (float) sr * (0.002f + k[2] * 0.0002f)) : loopWin (2.0f * j, len, (float) sr * (0.002f + k[2] * 0.0002f));
                    oL = bL.read (D) * g; oR = bR.read (D) * g; fx = true;
                    break;
                }
                case 19: case 24:
                {
                    const double div = divBeats ((int) std::lround (k[1]));
                    slot = (long long) std::floor (pos / div);
                    float D;
                    if (t == 19) D = (slot & 1) ? k[0] * 0.01f * (float) (div * spb) : 0.0f;
                    else
                    {
                        if (slot != lastSlot) { lastSlot = slot; decide (c, slot, 24); srcBack = rng.uni(); }
                        D = std::max (0.0f, (k[0] + srcBack * k[2] * 0.4f)) * 0.001f * (float) sr;
                    }
                    const float cf = coefFromMs (sr, 3.0f);
                    swingX = D + cf * (swingX - D);
                    oL = bL.read (swingX); oR = bR.read (swingX); fx = true;
                    break;
                }
                case 20:
                {
                    const double div = divBeats ((int) std::lround (k[0]));
                    const int per = std::max (1, (int) std::lround (4.0 / div));
                    const long long bar = (long long) std::floor (pos / 4.0);
                    if (bar != lastBar)
                    {
                        lastBar = bar; decide (c, bar, 20);
                        for (int s = 0; s < 64; ++s) perm[s] = s;
                        if (rng.uni() * 100.0f < k[1]) for (int s = std::min (per, 64) - 1; s > 0; --s) std::swap (perm[s], perm[(int) (rng.uni() * (float) (s + 1))]);
                    }
                    slotOf (div, slot, j, len);
                    const int s = (int) (((slot % per) + per) % per);
                    const float barLen = (float) (4.0 * spb);
                    const float D = barLen + (float) (s - perm[std::min (s, 63)]) * len;
                    const float g = loopWin (j, len, (float) sr * 0.003f);
                    oL = bL.read (std::max (1.0f, D)) * g; oR = bR.read (std::max (1.0f, D)) * g; fx = true;
                    break;
                }
                case 21:
                {
                    const double div = divBeats ((int) std::lround (k[1]));
                    slotOf (div, slot, j, len);
                    const float x = j / len;
                    const float loopLen = std::max (16.0f, k[0] * 0.001f * (float) sr * std::pow (k[2] / k[0], x));
                    if (slot != lastSlot) { lastSlot = slot; loopPos = 0; }
                    loopPos += 1.0f; if (loopPos >= loopLen) loopPos -= loopLen;
                    const float D = j + loopLen - loopPos + 1.0f;
                    const float g = std::min (1.0f, std::min (loopPos, loopLen - loopPos) / std::max (2.0f, loopLen * 0.1f));
                    oL = bL.read (D) * g; oR = bR.read (D) * g; fx = true;
                    break;
                }
                case 23:
                {
                    const double div = divBeats ((int) std::lround (k[0]));
                    slotOf (div, slot, j, len);
                    if (slot != lastSlot) { lastSlot = slot; decide (c, slot, 23); active = rng.uni() * 100.0f < k[1]; }
                    const float tg = active ? 0.0f : 1.0f, cf = coefFromMs (sr, 0.5f + k[2] * 0.2f);
                    gate = tg + cf * (gate - tg);
                    oL = inL * gate; oR = inR * gate; fx = true;
                    break;
                }
                default: break;
            }
            // de-click when switching between dry and effect
            const float tgt = fx ? 1.0f : 0.0f;
            fxMix = tgt + 0.995f * (fxMix - tgt);
            if (! fx) { oL = inL; oR = inR; }
            L[i] = lerp (inL, oL, fx ? std::max (fxMix, 0.0f) : 0.0f) + (fx ? 0.0f : 0.0f);
            if (fx && fxMix > 0.999f) L[i] = oL;
            R[i] = fx ? (fxMix > 0.999f ? oR : lerp (inR, oR, fxMix)) : inR;
        }
    }
};
} // namespace vf
