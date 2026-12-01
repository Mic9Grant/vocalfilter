// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — Module 12: Spectral & Frequency-Domain FX
#pragma once
#include "ModuleBase.h"
#include <array>

namespace vf
{
// stereo STFT with optional sidechain analysis; callback sees both channels' spectra together
struct StereoStft
{
    int N = 2048, hop = 512, pos = 0;
    Fft fft;
    std::vector<float> win, in[3], out[2];
    std::vector<std::complex<float>> spec[3];
    void prepare (int size)
    {
        N = size; hop = N / 4; pos = 0; fft.prepare (N);
        win.resize ((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);
        for (int c = 0; c < 3; ++c) { in[c].assign ((size_t) N, 0.0f); spec[c].assign ((size_t) N, {}); }
        for (int c = 0; c < 2; ++c) out[c].assign ((size_t) N, 0.0f);
    }
    void reset() { for (auto& v : in) std::fill (v.begin(), v.end(), 0.0f); for (auto& v : out) std::fill (v.begin(), v.end(), 0.0f); pos = 0; }
    int bins() const { return N / 2 + 1; }
    template <typename F> inline void process (float& l, float& r, float sc, bool hasSc, F&& onFrame)
    {
        const float yl = out[0][(size_t) pos], yr = out[1][(size_t) pos];
        in[0][(size_t) (N - hop + pos)] = l; in[1][(size_t) (N - hop + pos)] = r; in[2][(size_t) (N - hop + pos)] = sc;
        l = yl; r = yr;
        if (++pos < hop) return;
        pos = 0;
        const int nc = hasSc ? 3 : 2;
        for (int c = 0; c < nc; ++c)
        {
            for (int i = 0; i < N; ++i) spec[c][(size_t) i] = { in[c][(size_t) i] * win[(size_t) i], 0.0f };
            fft.transform (spec[c].data(), false);
        }
        onFrame (spec[0].data(), spec[1].data(), hasSc ? spec[2].data() : nullptr, bins());
        for (int c = 0; c < 2; ++c)
        {
            auto& s = spec[c];
            for (int k = 1; k < N / 2; ++k) s[(size_t) (N - k)] = std::conj (s[(size_t) k]);
            s[0] = { s[0].real(), 0 }; s[(size_t) N / 2] = { s[(size_t) N / 2].real(), 0 };
            fft.transform (s.data(), true);
            for (int i = 0; i < N; ++i) out[c][(size_t) i] = (i + hop < N ? out[c][(size_t) (i + hop)] : 0.0f) + s[(size_t) i].real() * win[(size_t) i] * (2.0f / 3.0f);
        }
        for (int c = 0; c < 3; ++c) std::memmove (in[c].data(), in[c].data() + hop, sizeof (float) * (size_t) (N - hop));
    }
};

struct ModSpectral : Module
{
    static constexpr int kFrames = 100;
    StereoStft st;
    PvShifter pvL, pvR;
    int B = 1025;
    std::vector<float> mag[2], prev[2], env[2], tmp, frozenMag[2], phase[2], shim[2], hist[2], rnd, acc[2];
    std::vector<std::complex<float>> ring[2];
    std::vector<int> scram;
    int ringIdx = 0, histIdx = 0, frame = 0, arpStep = 0, lastCC = -1;
    bool captured = false;
    float ccSmooth = 0;
    double lfo = 0;

    void prepare (double s, int) override
    {
        sr = s;
        const int N = sr > 60000 ? 4096 : 2048;
        st.prepare (N); B = st.bins();
        pvL.prepare (N); pvR.prepare (N);
        for (int c = 0; c < 2; ++c)
        {
            mag[c].assign ((size_t) B, 0); prev[c].assign ((size_t) B, 0); env[c].assign ((size_t) B, 0); frozenMag[c].assign ((size_t) B, 0);
            phase[c].assign ((size_t) B, 0); shim[c].assign ((size_t) B, 0); hist[c].assign ((size_t) B * 9, 0); acc[c].assign ((size_t) B, 0);
            ring[c].assign ((size_t) B * kFrames, {});
        }
        tmp.assign ((size_t) B, 0); rnd.assign ((size_t) B, 0); scram.assign ((size_t) B, 0);
        reset();
    }
    void reset() override
    {
        st.reset(); pvL.reset(); pvR.reset();
        for (int c = 0; c < 2; ++c)
        {
            std::fill (prev[c].begin(), prev[c].end(), 0.0f); std::fill (shim[c].begin(), shim[c].end(), 0.0f);
            std::fill (hist[c].begin(), hist[c].end(), 0.0f); std::fill (ring[c].begin(), ring[c].end(), std::complex<float>{});
            std::fill (phase[c].begin(), phase[c].end(), 0.0f);
        }
        rng.seed (0x5EC7ull);
        for (int k = 0; k < B; ++k) { rnd[(size_t) k] = rng.uni(); scram[(size_t) k] = k; }
        ringIdx = histIdx = frame = arpStep = 0; captured = false; ccSmooth = 0; lastCC = -1; lfo = 0;
    }
    float binHz (int k) const { return (float) k * (float) sr / (float) st.N; }
    float normDb (float m) const { return gainToDb (m / ((float) st.N * 0.25f)); }

    void frameFx (std::complex<float>* sL, std::complex<float>* sR, std::complex<float>* sc, int t, const float* k, Ctx& c)
    {
        std::complex<float>* S[2] = { sL, sR };
        const float hopSec = (float) st.hop / (float) sr;
        ++frame;
        for (int ch = 0; ch < 2; ++ch) for (int b = 0; b < B; ++b) mag[ch][(size_t) b] = std::abs (S[ch][b]);
        auto setMag = [&] (int ch, int b, float m) { const float o = mag[ch][(size_t) b]; S[ch][b] = o > 1e-12f ? S[ch][b] * (m / o) : std::polar (m, rng.uni() * kTwoPi); };
        switch (t)
        {
            case 0:
            {
                const bool fr = k[0] > 0.5f;
                if (! fr) captured = false;
                if (fr && ! captured) { for (int ch = 0; ch < 2; ++ch) { frozenMag[ch] = mag[ch]; for (int b = 0; b < B; ++b) phase[ch][(size_t) b] = std::arg (S[ch][b]); } captured = true; }
                if (! captured) break;
                const float bl = k[1] * 0.01f, dr = k[2] * 0.01f;
                for (int ch = 0; ch < 2; ++ch)
                    for (int b = 0; b < B; ++b)
                    {
                        phase[ch][(size_t) b] += kTwoPi * (float) b * (float) st.hop / (float) st.N + rng.bi() * dr * kPi;
                        const auto fz = std::polar (frozenMag[ch][(size_t) b], phase[ch][(size_t) b]);
                        S[ch][b] = S[ch][b] * (1 - bl) + fz * bl;
                    }
                break;
            }
            case 1:
            {
                const float a = std::min (0.98f, k[0] * 0.0098f);
                for (int ch = 0; ch < 2; ++ch) for (int b = 0; b < B; ++b) { prev[ch][(size_t) b] = lerp (mag[ch][(size_t) b], prev[ch][(size_t) b], a); setMag (ch, b, prev[ch][(size_t) b]); }
                break;
            }
            case 2:
            {
                const float att = dbToGain (-k[1]);
                for (int ch = 0; ch < 2; ++ch) for (int b = 0; b < B; ++b) if (normDb (mag[ch][(size_t) b]) < k[0]) S[ch][b] *= att;
                break;
            }
            case 3:
            {
                const int chord = (int) std::lround (k[1]);
                const float width = 70.0f - k[2] * 0.6f, res = k[0] * 0.01f;
                for (int b = 1; b < B; ++b)
                {
                    const float m = hzToMidi (binHz (b));
                    float best = 99;
                    for (int d = -1; d <= 1; ++d)
                    {
                        const int nt = (int) std::lround (m) + d;
                        const int pc = ((nt - c.key) % 12 + 12) % 12;
                        bool ok = chord == 0 ? Scales::inScale (nt, c.key, c.scale) : chord == 1 ? (pc == 0 || pc == 4 || pc == 7) : chord == 2 ? (pc == 0 || pc == 7) : pc == 0;
                        if (ok) best = std::min (best, std::fabs (m - (float) nt) * 100.0f);
                    }
                    const float mask = std::exp (-(best / width) * (best / width));
                    const float g = lerp (1.0f, mask * 2.0f, res);
                    sL[b] *= g; sR[b] *= g;
                }
                break;
            }
            case 4:
            {
                const int tgt = (int) std::lround (k[1]); const float mo = k[0] * 0.01f;
                const float root = midiToHz (36.0f + (float) c.key);
                for (int b = 1; b < B; ++b)
                {
                    float tm;
                    if (tgt == 0 && sc != nullptr) tm = std::abs (sc[b]);
                    else if (tgt == 2) { const float h = binHz (b) / root; tm = (std::fabs (h - std::round (h)) < 0.08f ? 1.0f / std::max (1.0f, std::round (h)) : 0.0f) * (float) st.N * 0.1f; }
                    else tm = (float) st.N * 0.02f / std::sqrt ((float) b);
                    for (int ch = 0; ch < 2; ++ch) setMag (ch, b, std::exp (lerp (std::log (mag[ch][(size_t) b] + 1e-9f), std::log (tm + 1e-9f), mo)));
                }
                break;
            }
            case 5:
            {
                lfo += k[1] * hopSec;
                const float w = k[0] * 0.01f;
                for (int b = 1; b < B; ++b)
                {
                    const float p = w * std::sin (std::log2 ((float) b) * 2.7f + kTwoPi * (float) lfo);
                    float gl, gr; panGains (p, gl, gr);
                    const auto m = (sL[b] + sR[b]) * 0.5f;
                    sL[b] = lerp (1.0f, 0.0f, 0.0f) * m * gl; sR[b] = m * gr;
                }
                break;
            }
            case 7:
            {
                const int maxF = std::min (kFrames - 1, (int) (k[0] * 0.001f / hopSec));
                const float fb = k[1] * 0.01f, sl = k[2] * 0.01f;
                ringIdx = (ringIdx + 1) % kFrames;
                for (int b = 0; b < B; ++b)
                {
                    const float x = (float) b / (float) B;
                    const float rel = sl >= 0 ? lerp (1.0f, x, sl) : lerp (1.0f, 1.0f - x, -sl);
                    const int d = std::max (1, (int) (rel * maxF));
                    const int ri = ((ringIdx - d) % kFrames + kFrames) % kFrames;
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const auto del = ring[ch][(size_t) ri * (size_t) B + (size_t) b];
                        ring[ch][(size_t) ringIdx * (size_t) B + (size_t) b] = S[ch][b] + del * fb;
                        S[ch][b] = del;
                    }
                }
                break;
            }
            case 8:
            {
                const float att = dbToGain (-k[2]);
                const bool pass = k[0] <= k[1];
                const float lo = std::min (k[0], k[1]), hi = std::max (k[0], k[1]);
                for (int b = 0; b < B; ++b)
                {
                    const bool in = binHz (b) >= lo && binHz (b) <= hi;
                    if (in != pass) { sL[b] *= att; sR[b] *= att; }
                }
                break;
            }
            case 9: case 10: case 24:
            {
                const int w = t == 10 ? std::max (2, (int) (24 - k[1] * 0.2f)) : std::max (2, st.N / 256);
                for (int ch = 0; ch < 2; ++ch)
                {
                    PvShifter::smooth (mag[ch], env[ch], tmp, B, w);
                    for (int b = 1; b < B; ++b)
                    {
                        const float m = mag[ch][(size_t) b], e = env[ch][(size_t) b] + 1e-9f;
                        if (t == 9) setMag (ch, b, m * std::pow (m / e, k[0] * 0.01f));
                        else if (t == 10)
                        {
                            const float over = gainToDb (m / e);
                            const float wgt = std::exp (-std::pow (std::log2 (binHz (b) / k[2]) / 1.5f, 2.0f));
                            const float cut = clampf (over - 3.0f, 0.0f, k[0]) * wgt;
                            S[ch][b] *= dbToGain (-cut);
                        }
                        else
                        {
                            const float wr = 1.0f + k[0] * 0.004f, sh = stToRatio (k[1]);
                            const float src = std::pow ((float) b / (float) B, wr) * (float) B / sh;
                            const int si = std::min (B - 1, std::max (0, (int) src));
                            setMag (ch, b, m / e * env[ch][(size_t) si]);
                        }
                    }
                }
                break;
            }
            case 11:
            {
                for (int b = 1; b < B; ++b) { const float g = dbToGain (k[0] / 5.0f * std::log2 (binHz (b) / k[1])); sL[b] *= g; sR[b] *= g; }
                break;
            }
            case 12:
            {
                const int kmax = std::min (B - 1, (int) (k[1] / (float) sr * (float) st.N));
                const float a = k[0] * 0.01f;
                for (int ch = 0; ch < 2; ++ch)
                {
                    for (int b = 0; b < B; ++b) tmp[(size_t) b] = mag[ch][(size_t) b];
                    for (int b = 1; b < kmax; ++b) setMag (ch, b, lerp (tmp[(size_t) b], tmp[(size_t) (kmax - b)], a));
                }
                break;
            }
            case 13:
            {
                const double div = divBeats ((int) std::lround (k[0]));
                const double posB = c.playing ? c.ppq : c.samplesSinceStart * c.bpm / 60.0 / sr;
                arpStep = (int) std::floor (posB / div);
                const int np = std::max (2, (int) std::lround (k[1]));
                const float f0 = c.pitchHz > 50 ? c.pitchHz : 200.0f;
                const int h = 1 + (arpStep % np);
                const float centre = f0 * (float) h, bw = f0 * (0.2f + k[2] * 0.008f);
                for (int b = 1; b < B; ++b) { const float g = std::fabs (binHz (b) - centre) < bw ? 1.5f : 0.03f; sL[b] *= g; sR[b] *= g; }
                break;
            }
            case 14:
            {
                const float r = stToRatio (k[2]), am = k[0] * 0.01f, dec = k[1] * 0.01f;
                for (int ch = 0; ch < 2; ++ch)
                {
                    for (int b = B - 1; b > 0; --b)
                    {
                        const int s = (int) ((float) b / r);
                        const float src = s > 0 ? shim[ch][(size_t) s] * dec + mag[ch][(size_t) s] * am : 0.0f;
                        tmp[(size_t) b] = src;
                    }
                    for (int b = 1; b < B; ++b) { shim[ch][(size_t) b] = tmp[(size_t) b]; S[ch][b] += std::polar (tmp[(size_t) b], rng.uni() * kTwoPi) * 0.5f; }
                }
                break;
            }
            case 15:
            {
                histIdx = (histIdx + 1) % 9;
                for (int ch = 0; ch < 2; ++ch)
                {
                    for (int b = 0; b < B; ++b) hist[ch][(size_t) b * 9 + (size_t) histIdx] = mag[ch][(size_t) b];
                    for (int b = 0; b < B; ++b)
                    {
                        float hv[9]; for (int i = 0; i < 9; ++i) hv[i] = hist[ch][(size_t) b * 9 + (size_t) i];
                        std::nth_element (hv, hv + 4, hv + 9);
                        const float H = hv[4];
                        float pv[17]; int cnt = 0;
                        for (int d = -8; d <= 8; ++d) { const int bb = b + d; if (bb >= 0 && bb < B) pv[cnt++] = mag[ch][(size_t) bb]; }
                        std::nth_element (pv, pv + cnt / 2, pv + cnt);
                        const float P = pv[cnt / 2];
                        const float mh = H * H / (H * H + P * P + 1e-18f);
                        S[ch][b] *= mh * k[0] * 0.01f + (1 - mh) * k[1] * 0.01f;
                    }
                }
                break;
            }
            case 16:
            {
                if (sc == nullptr) break;
                for (int b = 0; b < B; ++b)
                {
                    const float s = std::abs (sc[b]);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const float rel = s / (mag[ch][(size_t) b] + s + 1e-9f);
                        const float g = dbToGain (-k[0] * std::pow (rel, 2.0f - k[1] * 0.018f));
                        S[ch][b] *= g;
                    }
                }
                break;
            }
            case 17:
            {
                const int above = (int) (k[1] / (float) sr * (float) st.N);
                for (int ch = 0; ch < 2; ++ch) for (int b = std::max (2, above); b < B; ++b) S[ch][b] += std::polar (mag[ch][(size_t) (b / 2)] * k[0] * 0.012f, std::arg (S[ch][b / 2]) * 2.0f);
                break;
            }
            case 18:
            {
                const float thr = dbToGain (k[0]), sm = k[1] * 0.01f;
                for (int ch = 0; ch < 2; ++ch)
                    for (int b = 1; b < B - 1; ++b)
                    {
                        const float ref = 0.5f * (prev[ch][(size_t) b] + 0.5f * (mag[ch][(size_t) b - 1] + mag[ch][(size_t) b + 1]));
                        if (mag[ch][(size_t) b] < ref * thr) setMag (ch, b, ref * (0.6f + 0.4f * sm));
                        prev[ch][(size_t) b] = lerp (mag[ch][(size_t) b], prev[ch][(size_t) b], 0.5f);
                    }
                break;
            }
            case 19:
            {
                lfo += k[1] * hopSec;
                for (int b = 1; b < B; ++b)
                {
                    const float p = k[0] * 0.01f * 1.5f * std::sin (kTwoPi * ((float) lfo + rnd[(size_t) b]));
                    sL[b] *= std::polar (1.0f, p); sR[b] *= std::polar (1.0f, -p);
                }
                break;
            }
            case 20:
            {
                const int every = std::max (1, (int) (1.0f / (k[2] * hopSec)));
                if (frame % every == 0)
                {
                    const int range = std::max (1, (int) std::lround (k[1]));
                    for (int b = 0; b < B; ++b) scram[(size_t) b] = (rng.uni() * 100.0f < k[0]) ? std::min (B - 1, std::max (0, b + (int) (rng.bi() * range))) : b;
                }
                for (int ch = 0; ch < 2; ++ch)
                {
                    for (int b = 0; b < B; ++b) ring[ch][(size_t) b] = S[ch][b];
                    for (int b = 0; b < B; ++b) S[ch][b] = ring[ch][(size_t) scram[(size_t) b]];
                }
                break;
            }
            case 21:
            {
                const float am = k[0] * 0.01f, sm = k[1] * 0.01f;
                for (int ch = 0; ch < 2; ++ch)
                {
                    std::fill (acc[ch].begin(), acc[ch].end(), 0.0f);
                    for (int b = 1; b < B; ++b)
                    {
                        const int nt = Scales::nearest (hzToMidi (binHz (b)), c.key, c.scale);
                        const int tb = std::min (B - 1, (int) std::lround (midiToHz ((float) nt) / (float) sr * (float) st.N));
                        acc[ch][(size_t) tb] += mag[ch][(size_t) b];
                        if (tb > 0) acc[ch][(size_t) tb - 1] += mag[ch][(size_t) b] * sm * 0.5f;
                        if (tb < B - 1) acc[ch][(size_t) tb + 1] += mag[ch][(size_t) b] * sm * 0.5f;
                    }
                    for (int b = 1; b < B; ++b) setMag (ch, b, lerp (mag[ch][(size_t) b], acc[ch][(size_t) b] * 0.7f, am));
                }
                break;
            }
            case 22:
            {
                double num = 0, den = 0;
                for (int b = 1; b < B; ++b) { num += mag[0][(size_t) b] * binHz (b); den += mag[0][(size_t) b]; }
                const float cen = den > 1e-6 ? (float) (num / den) : 0.0f;
                const float norm = clampf (std::log2 (std::max (cen, 100.0f) / 100.0f) / 6.0f, 0.0f, 1.0f) * k[2] * 0.01f;
                const float a = std::exp (-hopSec * 1000.0f / k[1]);
                ccSmooth = norm + a * (ccSmooth - norm);
                const int v = (int) std::lround (ccSmooth * 127.0f);
                if (v != lastCC && c.midiOut != nullptr) { c.midiOut->add (c.chunkOffset, 0xB0, (uint8_t) clampf (std::round (k[0]), 0, 127), (uint8_t) v); lastCC = v; }
                break;
            }
            case 23:
            {
                const int bw = std::max (1, (int) std::lround (k[1]));
                const float w = k[0] * 0.01f;
                for (int b = 1; b < B; ++b) { const bool even = ((b / bw) & 1) == 0; sL[b] *= even ? 1 + w : 1 - w; sR[b] *= even ? 1 - w : 1 + w; }
                break;
            }
            default: break;
        }
    }

    void process (float* L, float* R, int n, int t, const float* k, Ctx& c) override
    {
        if (t == 6)
        {
            const float r = stToRatio (k[0] + k[1] * 0.01f);
            for (int i = 0; i < n; ++i) { L[i] = pvL.process (L[i], r, 1.0f, 0.0f); R[i] = pvR.process (R[i], r, 1.0f, 0.0f); }
            return;
        }
        const bool hasSc = c.scL != nullptr;
        for (int i = 0; i < n; ++i)
        {
            const float sc = hasSc ? 0.5f * (c.scL[i] + c.scR[i]) : 0.0f;
            st.process (L[i], R[i], sc, hasSc, [&] (std::complex<float>* a, std::complex<float>* b, std::complex<float>* s, int) { frameFx (a, b, s, t, k, c); });
        }
    }
};
} // namespace vf
