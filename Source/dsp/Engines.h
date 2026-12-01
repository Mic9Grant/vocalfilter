// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — reusable engines: shifters, pitch tracker, STFT, vocoder, LPC, FDN, compressor, convolution
#pragma once
#include "DspCore.h"
#include <atomic>
#include <memory>

namespace vf
{
// ================================================================ grain pitch shifter (formant-linked)
struct GrainShifter
{
    DelayLine buf;
    float phase = 0;
    void prepare (double sr, float maxWinMs = 120.0f) { buf.prepare ((int) (sr * maxWinMs * 0.001) + 8); phase = 0; }
    void reset() { buf.reset(); phase = 0; }
    inline void push (float x) { buf.push (x); }
    inline float read (float ratio, float win, float extra = 0.0f)
    {
        phase += (1.0f - ratio) / win;
        phase -= std::floor (phase);
        float p2 = phase + 0.5f; p2 -= std::floor (p2);
        const float s1 = std::sin (kPi * phase), s2 = std::sin (kPi * p2);
        return buf.read (phase * win + 2.0f + extra) * s1 * s1 + buf.read (p2 * win + 2.0f + extra) * s2 * s2;
    }
    inline float process (float x, float ratio, float win) { push (x); return read (ratio, win); }
};

// many read heads on one buffer (doublers, choirs, harmonies)
struct MultiShifter
{
    static constexpr int kMax = 32;
    DelayLine buf;
    float phase[kMax] {};
    void prepare (double sr) { buf.prepare ((int) (sr * 0.25) + 8); reset(); }
    void reset() { buf.reset(); for (int i = 0; i < kMax; ++i) phase[i] = (float) i / kMax; }
    inline void push (float x) { buf.push (x); }
    inline float voice (int i, float ratio, float win, float delay)
    {
        float& ph = phase[i];
        ph += (1.0f - ratio) / win;
        ph -= std::floor (ph);
        float p2 = ph + 0.5f; p2 -= std::floor (p2);
        const float s1 = std::sin (kPi * ph), s2 = std::sin (kPi * p2);
        return buf.read (ph * win + 2.0f + delay) * s1 * s1 + buf.read (p2 * win + 2.0f + delay) * s2 * s2;
    }
};

// ================================================================ YIN pitch tracker on a decimated stream
struct PitchTracker
{
    int dec = 4, W = 256, tauMax = 200, tauMin = 12, hopDec = 64;
    double fsd = 12000;
    std::vector<float> ring, frame, diff;
    int wpos = 0, decCount = 0, hopCount = 0;
    float acc = 0, hz = 0, conf = 0, rms = 0;
    bool voiced = false;
    Biquad aa1, aa2;   // anti-alias before decimation
    void prepare (double sr)
    {
        dec = std::max (1, (int) std::lround (sr / 12000.0));
        aa1.lowPass (sr, sr / dec * 0.4, 0.54); aa2.lowPass (sr, sr / dec * 0.4, 1.31);
        fsd = sr / dec;
        W = (int) (fsd * 0.022);
        tauMax = (int) (fsd / 60.0);
        tauMin = (int) (fsd / 1100.0);
        hopDec = std::max (16, (int) (fsd * 0.005));
        ring.assign (2048, 0.0f); frame.assign ((size_t) (W + tauMax + 2), 0.0f); diff.assign ((size_t) tauMax + 2, 0.0f);
        wpos = decCount = hopCount = 0; acc = 0; hz = 0; conf = 0; voiced = false;
    }
    void reset() { std::fill (ring.begin(), ring.end(), 0.0f); wpos = decCount = hopCount = 0; acc = 0; voiced = false; aa1.reset(); aa2.reset(); }
    inline void push (float x)
    {
        x = aa2.process (aa1.process (x));
        if (++decCount < dec) return;
        ring[(size_t) wpos] = x; decCount = 0;
        wpos = (wpos + 1) & 2047;
        if (++hopCount >= hopDec) { hopCount = 0; analyse(); }
    }
    void analyse()
    {
        const int len = W + tauMax;
        double e = 0;
        for (int i = 0; i < len; ++i)
        {
            frame[(size_t) i] = ring[(size_t) ((wpos - len + i) & 2047)];
            e += frame[(size_t) i] * frame[(size_t) i];
        }
        rms = (float) std::sqrt (e / len);
        if (rms < 0.003f) { voiced = false; conf = 0; return; }
        diff[0] = 1.0f;
        float running = 0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float s = 0;
            for (int i = 0; i < W; ++i) { const float d = frame[(size_t) i] - frame[(size_t) (i + tau)]; s += d * d; }
            running += s;
            diff[(size_t) tau] = running > 0 ? s * (float) tau / running : 1.0f;
        }
        int best = -1;
        for (int tau = std::max (2, tauMin); tau < tauMax; ++tau)
            if (diff[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                best = tau; break;
            }
        if (best < 0) { voiced = false; conf = 0; return; }
        const float a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const float den = a - 2 * b + c;
        const float t = (float) best + (std::fabs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.0f);
        hz = (float) (fsd / t);
        conf = 1.0f - b;
        voiced = true;
    }
};

// ================================================================ STFT (75% overlap, Hann analysis + synthesis)
struct Stft
{
    int N = 2048, hop = 512, pos = 0;
    Fft fft;
    std::vector<float> win, inBuf, outBuf;
    std::vector<std::complex<float>> spec;
    void prepare (int size)
    {
        N = size; hop = N / 4; pos = 0;
        fft.prepare (N);
        win.resize ((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);
        inBuf.assign ((size_t) N, 0.0f); outBuf.assign ((size_t) N * 2, 0.0f); spec.assign ((size_t) N, {});
    }
    void reset() { std::fill (inBuf.begin(), inBuf.end(), 0.0f); std::fill (outBuf.begin(), outBuf.end(), 0.0f); pos = 0; }
    int bins() const { return N / 2 + 1; }
    template <typename F> inline float process (float x, F&& onFrame)
    {
        // shift-register style: inBuf holds the last N samples, outBuf accumulates overlap-add
        const float y = outBuf[(size_t) pos];
        inBuf[(size_t) (N - hop + pos)] = x;
        if (++pos >= hop)
        {
            pos = 0;
            for (int i = 0; i < N; ++i) spec[(size_t) i] = { inBuf[(size_t) i] * win[(size_t) i], 0.0f };
            fft.transform (spec.data(), false);
            onFrame (spec.data(), bins());
            for (int k = 1; k < N / 2; ++k) spec[(size_t) (N - k)] = std::conj (spec[(size_t) k]);
            spec[0] = { spec[0].real(), 0 }; spec[(size_t) N / 2] = { spec[(size_t) N / 2].real(), 0 };
            fft.transform (spec.data(), true);
            const float g = 2.0f / 3.0f;  // Hann^2 at 75% overlap sums to 1.5
            for (int i = 0; i < N; ++i) outBuf[(size_t) i] = (i + hop < N ? outBuf[(size_t) (i + hop)] : 0.0f) + spec[(size_t) i].real() * win[(size_t) i] * g;
            std::memmove (inBuf.data(), inBuf.data() + hop, sizeof (float) * (size_t) (N - hop));
        }
        return y;
    }
};

// phase-vocoder pitch shifter with spectral-envelope (formant) preservation
struct PvShifter
{
    Stft stft;
    std::vector<float> lastPhase, sumPhase, mag, freq, env, nMag, nFreq, tmp;
    void prepare (int N = 2048)
    {
        stft.prepare (N);
        const size_t b = (size_t) stft.bins();
        lastPhase.assign (b, 0); sumPhase.assign (b, 0); mag.assign (b, 0); freq.assign (b, 0);
        env.assign (b, 0); nMag.assign (b, 0); nFreq.assign (b, 0); tmp.assign (b, 0);
    }
    void reset() { stft.reset(); std::fill (lastPhase.begin(), lastPhase.end(), 0.0f); std::fill (sumPhase.begin(), sumPhase.end(), 0.0f); }
    static void smooth (const std::vector<float>& in, std::vector<float>& out, std::vector<float>& t, int B, int w)
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            const auto& src = pass == 0 ? in : t;
            auto& dst = pass == 0 ? t : out;
            float s = 0; int cnt = 0;
            for (int k = 0; k < std::min (w, B); ++k) { s += src[(size_t) k]; ++cnt; }
            for (int k = 0; k < B; ++k)
            {
                if (k + w < B) { s += src[(size_t) (k + w)]; ++cnt; }
                if (k - w - 1 >= 0) { s -= src[(size_t) (k - w - 1)]; --cnt; }
                dst[(size_t) k] = s / (float) std::max (cnt, 1);
            }
        }
    }
    // ratio = pitch ratio; formantRatio = envelope shift ratio (1 = preserved); preserve = 0..1
    inline float process (float x, float ratio, float formantRatio, float preserve)
    {
        return stft.process (x, [&] (std::complex<float>* s, int B)
        {
            const int N = stft.N, hop = stft.hop;
            const float expct = kTwoPi * (float) hop / (float) N;
            for (int k = 0; k < B; ++k)
            {
                mag[(size_t) k] = std::abs (s[k]);
                const float ph = std::arg (s[k]);
                float d = ph - lastPhase[(size_t) k] - (float) k * expct;
                lastPhase[(size_t) k] = ph;
                d -= kTwoPi * std::round (d / kTwoPi);
                freq[(size_t) k] = (float) k + d / expct;
            }
            smooth (mag, env, tmp, B, std::max (2, N / 256));
            std::fill (nMag.begin(), nMag.end(), 0.0f);
            std::fill (nFreq.begin(), nFreq.end(), 0.0f);
            for (int k = 0; k < B; ++k)
            {
                const int nk = (int) std::lround ((float) k * ratio);
                if (nk <= 0 || nk >= B) continue;
                float m = mag[(size_t) k];
                if (preserve > 0.0f)
                {
                    const float e0 = env[(size_t) k] + 1e-9f;
                    const int ek = std::min (B - 1, std::max (0, (int) std::lround ((float) nk / formantRatio)));
                    m = lerp (m, m / e0 * env[(size_t) ek], preserve);
                }
                if (m > nMag[(size_t) nk]) nFreq[(size_t) nk] = freq[(size_t) k] * ratio;
                nMag[(size_t) nk] += m;
            }
            for (int k = 0; k < B; ++k)
            {
                sumPhase[(size_t) k] += nFreq[(size_t) k] * expct;
                sumPhase[(size_t) k] -= kTwoPi * std::floor (sumPhase[(size_t) k] / kTwoPi);
                s[k] = std::polar (nMag[(size_t) k], sumPhase[(size_t) k]);
            }
        });
    }
};

// ================================================================ band-limited oscillator bank (PolyBLEP saws)
struct PolyOsc
{
    double ph[8] {};
    inline static float blep (double t, double dt)
    {
        if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }
    // shape 0 saw, 1 pulse
    inline float tick (const float* hz, int n, double sr, int shape = 0, float pw = 0.5f)
    {
        float out = 0;
        for (int i = 0; i < n && i < 8; ++i)
        {
            const double dt = std::min (0.45, hz[i] / sr);
            ph[i] += dt; if (ph[i] >= 1.0) ph[i] -= 1.0;
            float s = (float) (2.0 * ph[i] - 1.0) - blep (ph[i], dt);
            if (shape == 1)
            {
                double p2 = ph[i] + pw; if (p2 >= 1.0) p2 -= 1.0;
                const float s2 = (float) (2.0 * p2 - 1.0) - blep (p2, dt);
                s = s - s2;
            }
            out += s;
        }
        return n > 0 ? out / std::sqrt ((float) n) : 0.0f;
    }
    void reset() { for (auto& p : ph) p = 0; }
};

// ================================================================ channel vocoder
struct Vocoder
{
    static constexpr int kMax = 64;
    Biquad m1[kMax], m2[kMax], c1[kMax], c2[kMax];
    Env env[kMax];
    float gain[kMax] {};
    int bands = 16;
    double sr = 48000;
    float lastShift = 999, lastRel = -1; int lastBands = -1;
    void prepare (double s) { sr = s; lastBands = -1; }
    void configure (int nb, float formantSt, float relMs)
    {
        nb = std::min (std::max (nb, 4), kMax);
        if (nb == lastBands && std::fabs (formantSt - lastShift) < 0.01f && std::fabs (relMs - lastRel) < 0.1f) return;
        lastBands = nb; lastShift = formantSt; lastRel = relMs; bands = nb;
        const double lo = 80.0, hi = std::min (12000.0, sr * 0.45);
        const double q = std::max (2.0, nb / 3.0);
        const double fr = std::pow (2.0, formantSt / 12.0);
        for (int b = 0; b < nb; ++b)
        {
            const double f = lo * std::pow (hi / lo, (b + 0.5) / nb);
            m1[b].bandPass (sr, f, q); m2[b] = m1[b];
            c1[b].bandPass (sr, std::min (f * fr, sr * 0.45), q); c2[b] = c1[b];
            env[b].set (sr, 2.0f, relMs);
            gain[b] = (float) std::sqrt (q) * 1.2f;
        }
    }
    void reset() { for (int b = 0; b < kMax; ++b) { m1[b].reset(); m2[b].reset(); c1[b].reset(); c2[b].reset(); env[b].reset(); } }
    inline float process (float mod, float car)
    {
        float out = 0;
        for (int b = 0; b < bands; ++b)
        {
            const float e = env[b].process (m2[b].process (m1[b].process (mod)));
            out += c2[b].process (c1[b].process (car)) * e * gain[b];
        }
        return out * 4.0f / std::sqrt ((float) bands);
    }
};

// ================================================================ LPC analysis + lattice resynthesis
struct Lpc
{
    static constexpr int P = 24;
    int N = 1024, hop = 480, count = 0;
    DelayLine hist;
    std::vector<float> w, frame;
    double r[P + 1] {}, a[P + 1] {}, k[P + 1] {};
    float kCur[P] {}, kTgt[P] {}, bst[P + 1] {};
    float gainCur = 0, gainTgt = 0;
    void prepare (double sr)
    {
        N = 1024; hop = (int) (sr * 0.01);
        hist.prepare (N + 4);
        w.resize ((size_t) N); frame.resize ((size_t) N);
        for (int i = 0; i < N; ++i) w[(size_t) i] = 0.54f - 0.46f * std::cos (kTwoPi * (float) i / (float) (N - 1));
        reset();
    }
    void reset() { hist.reset(); count = 0; for (int i = 0; i < P; ++i) kCur[i] = kTgt[i] = 0; for (auto& b : bst) b = 0; gainCur = gainTgt = 0; }
    void analyse (int quantBits)
    {
        for (int i = 0; i < N; ++i) frame[(size_t) i] = hist.tap (N - 1 - i) * w[(size_t) i];
        // pre-emphasis
        for (int i = N - 1; i > 0; --i) frame[(size_t) i] -= 0.9f * frame[(size_t) i - 1];
        for (int l = 0; l <= P; ++l)
        {
            double s = 0;
            for (int i = l; i < N; ++i) s += (double) frame[(size_t) i] * frame[(size_t) (i - l)];
            r[l] = s;
        }
        r[0] *= 1.0001; r[0] += 1e-9;
        double e = r[0];
        for (int i = 0; i <= P; ++i) a[i] = 0;
        a[0] = 1;
        for (int i = 1; i <= P; ++i)
        {
            double acc = r[i];
            for (int j = 1; j < i; ++j) acc += a[j] * r[i - j];
            const double ki = -acc / e;
            k[i] = ki;
            double tmp[P + 1];
            for (int j = 0; j <= P; ++j) tmp[j] = a[j];
            for (int j = 1; j < i; ++j) a[j] = tmp[j] + ki * tmp[i - j];
            a[i] = ki;
            e *= (1 - ki * ki);
            if (e <= 0) { e = 1e-12; break; }
        }
        for (int i = 0; i < P; ++i)
        {
            float kv = (float) clampf ((float) k[i + 1], -0.995f, 0.995f);
            if (quantBits > 0) { const float q = (float) (1 << quantBits); kv = std::round (kv * q) / q; }
            kTgt[i] = kv;
        }
        gainTgt = (float) std::sqrt (std::max (e, 0.0) / N) * 2.2f;
    }
    inline void pushInput (float x, int quantBits = 0)
    {
        hist.push (x);
        if (++count >= hop) { count = 0; analyse (quantBits); }
    }
    // all-pole lattice filter driven by excitation
    inline float synth (float exc, float smooth = 0.995f)
    {
        gainCur = gainTgt + smooth * (gainCur - gainTgt);
        float f = exc * gainCur;
        for (int i = P - 1; i >= 0; --i)
        {
            kCur[i] = kTgt[i] + smooth * (kCur[i] - kTgt[i]);
            f = f - kCur[i] * bst[i];
            bst[i + 1] = bst[i] + kCur[i] * f;
        }
        bst[0] = f;
        if (! std::isfinite (f)) { for (auto& b : bst) b = 0; return 0.0f; }
        // de-emphasis
        deemph = f + 0.9f * deemph;
        return deemph;
    }
    float deemph = 0;
};

// ================================================================ 8-line feedback delay network reverb
struct Fdn
{
    static constexpr int L = 8;
    DelayLine line[L];
    OnePole damp[L];
    DelayLine pre;
    DiffuserAP diff[4];
    float base[L] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.1f, 59.3f, 67.9f, 73.1f };
    float len[L] {}, g[L] {};
    double sr = 48000, lfo = 0;
    float size = 1, modDepth = 0, modRate = 0.5f, decay = 2, dampHz = 8000, preMs = 0;
    bool freeze = false;
    float fb[L] {};
    void prepare (double s)
    {
        sr = s;
        for (int i = 0; i < L; ++i) line[i].prepare ((int) (sr * 0.2) + 64);
        pre.prepare ((int) (sr * 0.5) + 8);
        const float dms[4] = { 4.7f, 3.6f, 12.7f, 9.3f };
        for (int i = 0; i < 4; ++i) { diff[i].prepare ((int) (sr * 0.02) + 8); diff[i].len = std::max (2, (int) (sr * dms[i] * 0.001)); diff[i].g = 0.62f; }
        set (2, 1, 8000, 0, 0, 0.5f, 0.75f);
        reset();
    }
    void reset() { for (int i = 0; i < L; ++i) { line[i].reset(); damp[i].reset(); fb[i] = 0; } pre.reset(); for (auto& d : diff) d.reset(); }
    void set (float decaySec, float sz, float dmpHz, float pMs, float mDepth, float mRate, float diffusion)
    {
        decay = std::max (0.05f, decaySec); size = clampf (sz, 0.05f, 2.5f); dampHz = dmpHz; preMs = pMs;
        modDepth = mDepth; modRate = mRate;
        for (int i = 0; i < L; ++i)
        {
            len[i] = base[i] * size * (float) sr * 0.001f;
            g[i] = freeze ? 1.0f : std::pow (10.0f, -3.0f * len[i] / (decay * (float) sr));
            damp[i].setLP (sr, freeze ? sr * 0.49 : dampHz);
        }
        for (auto& d : diff) d.g = clampf (diffusion, 0.0f, 0.85f);
    }
    // returns stereo wet
    inline void process (float in, float& outL, float& outR)
    {
        pre.push (freeze ? 0.0f : in);
        float x = pre.read (preMs * 0.001f * (float) sr);
        for (auto& d : diff) x = d.process (x);
        lfo += modRate / sr; if (lfo >= 1) lfo -= 1;
        float o[L];
        for (int i = 0; i < L; ++i)
        {
            const float m = modDepth * 12.0f * std::sin (kTwoPi * (float) (lfo + i * 0.125));
            o[i] = line[i].read (len[i] + m);
        }
        // Hadamard 8
        float h[L];
        for (int i = 0; i < L; ++i) h[i] = o[i];
        for (int s = 1; s < L; s <<= 1)
            for (int i = 0; i < L; i += s * 2)
                for (int j = i; j < i + s; ++j) { const float a = h[j], b = h[j + s]; h[j] = a + b; h[j + s] = a - b; }
        const float norm = 0.35355339f;
        for (int i = 0; i < L; ++i)
        {
            float v = damp[i].lp (h[i] * norm) * g[i] + ((i & 1) ? -x : x) * 0.5f;
            if (! std::isfinite (v)) v = 0;
            line[i].push (v);
        }
        outL = (o[0] + o[2] + o[4] + o[6]) * 0.5f;
        outR = (o[1] - o[3] + o[5] - o[7]) * 0.5f;
    }
};

// ================================================================ compressor / gain computer
struct Comp
{
    double sr = 48000;
    float env = 0, grDb = 0, rms = 0;
    float atk = 0, rel = 0, rmsC = 0;
    void prepare (double s) { sr = s; reset(); }
    void reset() { env = 0; grDb = 0; rms = 0; }
    void setTimes (float atkMs, float relMs, float rmsMs = 0) { atk = coefFromMs (sr, atkMs); rel = coefFromMs (sr, relMs); rmsC = coefFromMs (sr, rmsMs); }
    // returns gain-reduction (dB, <= 0) for a detector level
    static float computer (float lvlDb, float thr, float ratio, float knee)
    {
        const float over = lvlDb - thr;
        if (knee > 0 && std::fabs (over) < knee * 0.5f)
        {
            const float x = over + knee * 0.5f;
            return (1.0f / ratio - 1.0f) * x * x / (2.0f * knee);
        }
        return over > 0 ? over * (1.0f / ratio - 1.0f) : 0.0f;
    }
    inline float detect (float x, bool useRms)
    {
        if (useRms) { rms = x * x + rmsC * (rms - x * x); return gainToDb (std::sqrt (rms)); }
        return gainToDb (std::fabs (x));
    }
    // smooth the target gr in the dB domain
    inline float smooth (float targetDb, float relScale = 1.0f)
    {
        const float c = targetDb < grDb ? atk : std::pow (rel, 1.0f / std::max (relScale, 0.05f));
        grDb = targetDb + c * (grDb - targetDb);
        return grDb;
    }
};

// ================================================================ partitioned FFT convolution (stereo IR)
struct IrData
{
    int part = 512, numParts = 0;
    std::vector<std::complex<float>> H[2];   // numParts * (2*part) bins each
};

struct ConvEngine
{
    int part = 512, M = 1024;
    Fft fft;
    std::vector<float> inBlock, prevBlock, outL, outR, olL, olR;
    std::vector<std::complex<float>> X, Y, tmp;  // X ring: numParts * M
    int pos = 0, ringIdx = 0;
    IrData* ir = nullptr;
    std::atomic<IrData*> pending { nullptr };
    std::atomic<IrData*> retired { nullptr };
    int maxParts = 0;
    void prepare (double sr)
    {
        part = 512; M = 2 * part;
        fft.prepare (M);
        inBlock.assign ((size_t) part, 0); prevBlock.assign ((size_t) part, 0);
        outL.assign ((size_t) part, 0); outR.assign ((size_t) part, 0);
        maxParts = (int) (sr * 8.5 / part) + 2;
        X.assign ((size_t) maxParts * (size_t) M, {});
        Y.assign ((size_t) M, {}); tmp.assign ((size_t) M, {});
        pos = 0; ringIdx = 0;
    }
    void reset() { std::fill (X.begin(), X.end(), std::complex<float>{}); std::fill (outL.begin(), outL.end(), 0.0f); std::fill (outR.begin(), outR.end(), 0.0f); std::fill (prevBlock.begin(), prevBlock.end(), 0.0f); pos = 0; }
    static IrData* build (const float* l, const float* r, int len, const Fft& f)
    {
        auto* d = new IrData();
        d->part = f.n / 2;
        d->numParts = (len + d->part - 1) / d->part;
        std::vector<std::complex<float>> buf ((size_t) f.n);
        for (int c = 0; c < 2; ++c)
        {
            const float* src = c == 0 ? l : r;
            d->H[c].assign ((size_t) d->numParts * (size_t) f.n, {});
            for (int p = 0; p < d->numParts; ++p)
            {
                std::fill (buf.begin(), buf.end(), std::complex<float>{});
                for (int i = 0; i < d->part; ++i) { const int s = p * d->part + i; if (s < len) buf[(size_t) i] = src[s]; }
                f.transform (buf.data(), false);
                std::copy (buf.begin(), buf.end(), d->H[c].begin() + (ptrdiff_t) p * f.n);
            }
        }
        return d;
    }
    void post (IrData* d) { IrData* old = pending.exchange (d); delete old; }   // message thread
    void collect() { IrData* r = retired.exchange (nullptr); delete r; }          // message thread
    ~ConvEngine() { delete ir; delete pending.load(); delete retired.load(); }
    inline void process (float in, float& l, float& r)
    {
        if (pos == 0 && retired.load() == nullptr)   // never free memory on the audio thread
        {
            IrData* p = pending.exchange (nullptr);
            if (p != nullptr)
            {
                IrData* old = ir;
                if (p->part == part && p->numParts <= maxParts) ir = p; else old = p;
                if (old != nullptr) retired.store (old);
            }
        }
        inBlock[(size_t) pos] = in;
        l = outL[(size_t) pos]; r = outR[(size_t) pos];
        if (++pos < part) return;
        pos = 0;
        if (ir == nullptr) { std::fill (outL.begin(), outL.end(), 0.0f); std::fill (outR.begin(), outR.end(), 0.0f); return; }
        // spectrum of [prev | cur]
        for (int i = 0; i < part; ++i) { tmp[(size_t) i] = prevBlock[(size_t) i]; tmp[(size_t) (i + part)] = inBlock[(size_t) i]; }
        std::copy (inBlock.begin(), inBlock.end(), prevBlock.begin());
        fft.transform (tmp.data(), false);
        ringIdx = (ringIdx + 1) % maxParts;
        std::copy (tmp.begin(), tmp.end(), X.begin() + (ptrdiff_t) ringIdx * M);
        for (int c = 0; c < 2; ++c)
        {
            std::fill (Y.begin(), Y.end(), std::complex<float>{});
            const auto& H = ir->H[c];
            for (int p = 0; p < ir->numParts; ++p)
            {
                const int xi = ((ringIdx - p) % maxParts + maxParts) % maxParts;
                const std::complex<float>* xp = X.data() + (size_t) xi * (size_t) M;
                const std::complex<float>* hp = H.data() + (size_t) p * (size_t) M;
                for (int k = 0; k < M; ++k) Y[(size_t) k] += xp[k] * hp[k];
            }
            fft.transform (Y.data(), true);
            auto& o = c == 0 ? outL : outR;
            for (int i = 0; i < part; ++i) o[(size_t) i] = Y[(size_t) (i + part)].real();
        }
    }
};
} // namespace vf
