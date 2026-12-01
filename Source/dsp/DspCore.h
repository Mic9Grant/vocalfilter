// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — core DSP building blocks (pure C++, no JUCE dependency)
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <complex>
#include <cstring>
#include <climits>

namespace vf
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }
inline float clampf (float x, float a, float b) { return std::min (std::max (x, a), b); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float fastTanh (float x)
{
    x = clampf (x, -4.97f, 4.97f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
inline float softClip (float x) { return fastTanh (x); }
inline float hardClip (float x, float c = 1.0f) { return clampf (x, -c, c); }
inline float midiToHz (float m) { return 440.0f * std::pow (2.0f, (m - 69.0f) / 12.0f); }
inline float hzToMidi (float f) { return 69.0f + 12.0f * std::log2 (std::max (f, 1.0f) / 440.0f); }
inline float stToRatio (float st) { return std::pow (2.0f, st / 12.0f); }
inline float coefFromMs (double sr, float ms) { return ms <= 0.0f ? 0.0f : std::exp (-1.0f / (float) (sr * ms * 0.001)); }

// ---------------------------------------------------------------- random
struct Rng
{
    uint64_t s = 0x9E3779B97F4A7C15ull;
    void seed (uint64_t v) { s = v; }
    uint64_t next()
    {
        uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    float uni() { return (float) ((next() >> 40) * (1.0 / 16777216.0)); }   // [0,1)
    float bi() { return uni() * 2.0f - 1.0f; }                               // [-1,1)
};

// ---------------------------------------------------------------- biquad (RBJ, TDF-II)
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        if (! std::isfinite (z1) || ! std::isfinite (z2)) { z1 = z2 = 0; return 0.0f; }
        return y;
    }
    void setNorm (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }
    static double w0 (double sr, double f) { return 2.0 * 3.141592653589793 * std::min (std::max (f, 5.0), sr * 0.49) / sr; }
    void lowPass (double sr, double f, double q)
    {
        const double w = w0 (sr, f), c = std::cos (w), a = std::sin (w) / (2.0 * q);
        setNorm ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
    }
    void highPass (double sr, double f, double q)
    {
        const double w = w0 (sr, f), c = std::cos (w), a = std::sin (w) / (2.0 * q);
        setNorm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a);
    }
    void bandPass (double sr, double f, double q) // 0 dB peak
    {
        const double w = w0 (sr, f), c = std::cos (w), a = std::sin (w) / (2.0 * q);
        setNorm (a, 0, -a, 1 + a, -2 * c, 1 - a);
    }
    void notch (double sr, double f, double q)
    {
        const double w = w0 (sr, f), c = std::cos (w), a = std::sin (w) / (2.0 * q);
        setNorm (1, -2 * c, 1, 1 + a, -2 * c, 1 - a);
    }
    void allPass (double sr, double f, double q)
    {
        const double w = w0 (sr, f), c = std::cos (w), a = std::sin (w) / (2.0 * q);
        setNorm (1 - a, -2 * c, 1 + a, 1 + a, -2 * c, 1 - a);
    }
    void peak (double sr, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = w0 (sr, f), c = std::cos (w), a = std::sin (w) / (2.0 * q);
        setNorm (1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
    }
    void lowShelf (double sr, double f, double db, double s = 1.0)
    {
        const double A = std::pow (10.0, db / 40.0), w = w0 (sr, f), c = std::cos (w), sn = std::sin (w);
        const double a = sn / 2.0 * std::sqrt ((A + 1 / A) * (1 / s - 1) + 2), r = 2 * std::sqrt (A) * a;
        setNorm (A * ((A + 1) - (A - 1) * c + r), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - r),
                 (A + 1) + (A - 1) * c + r, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - r);
    }
    void highShelf (double sr, double f, double db, double s = 1.0)
    {
        const double A = std::pow (10.0, db / 40.0), w = w0 (sr, f), c = std::cos (w), sn = std::sin (w);
        const double a = sn / 2.0 * std::sqrt ((A + 1 / A) * (1 / s - 1) + 2), r = 2 * std::sqrt (A) * a;
        setNorm (A * ((A + 1) + (A - 1) * c + r), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - r),
                 (A + 1) - (A - 1) * c + r, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - r);
    }
    void identity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
};

// stereo pair helper
struct Biquad2
{
    Biquad l, r;
    void reset() { l.reset(); r.reset(); }
    template <typename F> void set (F&& f) { f (l); r.b0 = l.b0; r.b1 = l.b1; r.b2 = l.b2; r.a1 = l.a1; r.a2 = l.a2; }
    inline void process (float& a, float& b) { a = l.process (a); b = r.process (b); }
};

// ---------------------------------------------------------------- one pole
struct OnePole
{
    float a = 0, z = 0;
    void setLP (double sr, double f) { a = (float) std::exp (-2.0 * 3.141592653589793 * std::min (f, sr * 0.49) / sr); }
    inline float lp (float x) { z = x + a * (z - x); return z; }
    inline float hp (float x) { return x - lp (x); }
    void reset() { z = 0; }
};

// ---------------------------------------------------------------- TPT state variable filter
struct Svf
{
    float g = 0, k = 1, ic1 = 0, ic2 = 0, lp = 0, bp = 0, hp = 0;
    void set (double sr, double f, double q)
    {
        g = (float) std::tan (3.141592653589793 * std::min (std::max (f, 10.0), sr * 0.45) / sr);
        k = (float) (1.0 / std::max (q, 0.05));
    }
    inline void process (float x)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        if (! std::isfinite (ic1) || ! std::isfinite (ic2)) { ic1 = ic2 = 0; }
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    void reset() { ic1 = ic2 = 0; }
};

// ---------------------------------------------------------------- delay line (power of two ring)
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;
    void prepare (int maxSamples)
    {
        int sz = 1;
        while (sz < maxSamples + 4) sz <<= 1;
        buf.assign ((size_t) sz, 0.0f);
        mask = sz - 1; w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    int size() const { return mask + 1; }
    inline void push (float x) { w = (w + 1) & mask; buf[(size_t) w] = x; }
    inline float tap (int d) const { return buf[(size_t) ((w - d) & mask)]; }
    inline float read (float d) const   // d samples ago (0 = latest)
    {
        d = clampf (d, 0.0f, (float) (mask - 2));
        const int i = (int) d;
        const float f = d - (float) i;
        const float a = buf[(size_t) ((w - i) & mask)], b = buf[(size_t) ((w - i - 1) & mask)];
        return a + (b - a) * f;
    }
    inline float readCubic (float d) const
    {
        d = clampf (d, 1.0f, (float) (mask - 3));
        const int i = (int) d;
        const float f = d - (float) i;
        const float y0 = tap (i - 1), y1 = tap (i), y2 = tap (i + 1), y3 = tap (i + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
};

// ---------------------------------------------------------------- envelope follower
struct Env
{
    float a = 0, r = 0, v = 0;
    void set (double sr, float atkMs, float relMs) { a = coefFromMs (sr, atkMs); r = coefFromMs (sr, relMs); }
    inline float process (float x)
    {
        x = std::fabs (x);
        const float c = x > v ? a : r;
        v = x + c * (v - x);
        return v;
    }
    void reset() { v = 0; }
};

// ---------------------------------------------------------------- simple first-order allpass
struct Allpass1
{
    float a = 0, x1 = 0, y1 = 0;
    void setFreq (double sr, double f)
    {
        const double t = std::tan (3.141592653589793 * std::min (f, sr * 0.45) / sr);
        a = (float) ((t - 1) / (t + 1));
    }
    inline float process (float x) { const float y = a * x + x1 - a * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
};

// ---------------------------------------------------------------- Schroeder allpass with delay
struct DiffuserAP
{
    DelayLine d;
    float g = 0.6f;
    int len = 100;
    void prepare (int maxLen) { d.prepare (maxLen); }
    inline float process (float x)
    {
        const float del = d.tap (len - 1);
        const float v = x + g * del;
        d.push (v);
        return del - g * v;
    }
    void reset() { d.reset(); }
};

// ---------------------------------------------------------------- Hilbert transformer (Niemitalo)
struct Hilbert
{
    float a1[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
    float a2[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
    float x1[4] {}, x2[4] {}, y1[4] {}, y2[4] {};
    float px1[4] {}, px2[4] {}, py1[4] {}, py2[4] {};
    float delayed = 0;
    void reset()
    {
        for (int i = 0; i < 4; ++i) x1[i] = x2[i] = y1[i] = y2[i] = px1[i] = px2[i] = py1[i] = py2[i] = 0;
        delayed = 0;
    }
    inline void process (float x, float& re, float& im)
    {
        float s = x;
        for (int i = 0; i < 4; ++i)
        {
            const float c = a1[i] * a1[i];
            const float y = c * (s + y2[i]) - x2[i];
            x2[i] = x1[i]; x1[i] = s; y2[i] = y1[i]; y1[i] = y; s = y;
        }
        re = delayed; delayed = s;
        float t = x;
        for (int i = 0; i < 4; ++i)
        {
            const float c = a2[i] * a2[i];
            const float y = c * (t + py2[i]) - px2[i];
            px2[i] = px1[i]; px1[i] = t; py2[i] = py1[i]; py1[i] = y; t = y;
        }
        im = t;
    }
};

// frequency shifter built on the Hilbert pair
struct FreqShifter
{
    Hilbert h;
    double phase = 0;
    void reset() { h.reset(); phase = 0; }
    inline float process (float x, float hz, double sr)
    {
        float re, im;
        h.process (x, re, im);
        phase += hz / sr;
        phase -= std::floor (phase);
        const float c = std::cos ((float) phase * kTwoPi), s = std::sin ((float) phase * kTwoPi);
        return re * c - im * s;
    }
};

// ---------------------------------------------------------------- scales and keys
struct Scales
{
    static constexpr int kNum = 9;
    static const char* name (int i)
    {
        static const char* n[] = { "Chromatic", "Major", "Minor", "Harmonic Minor", "Dorian", "Mixolydian", "Major Pentatonic", "Minor Pentatonic", "Blues" };
        return n[std::min (std::max (i, 0), kNum - 1)];
    }
    static uint16_t mask (int i)
    {
        static const uint16_t m[] = {
            0xFFF,
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),
            (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),
            (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10)
        };
        return m[std::min (std::max (i, 0), kNum - 1)];
    }
    static bool inScale (int midi, int key, int scale) { return (mask (scale) >> (((midi - key) % 12 + 12) % 12)) & 1; }
    static int nearest (float midi, int key, int scale)
    {
        const int c = (int) std::lround (midi);
        for (int off = 0; off < 7; ++off)
        {
            const int up = c + off, dn = c - off;
            const bool u = inScale (up, key, scale), d = inScale (dn, key, scale);
            if (u && d) return (std::fabs ((float) up - midi) < std::fabs ((float) dn - midi)) ? up : dn;
            if (u) return up;
            if (d) return dn;
        }
        return c;
    }
    // move "steps" scale degrees from a note that is in the scale
    static int degreeStep (int midi, int steps, int key, int scale)
    {
        int n = midi;
        const int dir = steps >= 0 ? 1 : -1;
        for (int s = 0; s != steps; s += dir)
        {
            do { n += dir; } while (! inScale (n, key, scale));
        }
        return n;
    }
};

// ---------------------------------------------------------------- radix-2 complex FFT
struct Fft
{
    int n = 0, logn = 0;
    std::vector<std::complex<float>> tw;
    std::vector<int> rev;
    void prepare (int size)
    {
        n = size; logn = 0;
        while ((1 << logn) < n) ++logn;
        tw.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0f, -kTwoPi * (float) i / (float) n);
        rev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < logn; ++b) if (i & (1 << b)) r |= 1 << (logn - 1 - b);
            rev[(size_t) i] = r;
        }
    }
    void transform (std::complex<float>* d, bool inverse) const
    {
        for (int i = 0; i < n; ++i) if (i < rev[(size_t) i]) std::swap (d[i], d[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    std::complex<float> w = tw[(size_t) (j * step)];
                    if (inverse) w = std::conj (w);
                    const auto u = d[i + j], v = d[i + j + half] * w;
                    d[i + j] = u + v; d[i + j + half] = u - v;
                }
        }
        if (inverse) { const float s = 1.0f / (float) n; for (int i = 0; i < n; ++i) d[i] *= s; }
    }
};

// ---------------------------------------------------------------- MIDI-ish output queue (pure C++)
struct MidiOutEvent { int offset; uint8_t b0, b1, b2; };
struct MidiOutQueue
{
    MidiOutEvent ev[256];
    int count = 0;
    void clear() { count = 0; }
    void add (int off, uint8_t a, uint8_t b, uint8_t c) { if (count < 256) ev[count++] = { off, a, b, c }; }
};

// ---------------------------------------------------------------- shared per-chunk context
struct Ctx
{
    double sr = 48000.0;
    double bpm = 120.0;
    double ppq = 0.0;            // at chunk start
    double ppqPerSample = 0.0;
    bool playing = false;
    float pitchHz = 0.0f;        // last detected f0 (held when unvoiced)
    bool voiced = false;
    float inputDb = -120.0f;
    int key = 0, scale = 1;
    const float* scL = nullptr;
    const float* scR = nullptr;
    int midiNotes[8] {};
    float midiVel[8] {};
    int numNotes = 0;
    MidiOutQueue* midiOut = nullptr;
    int chunkOffset = 0;
    uint64_t seed = 1;
    double samplesSinceStart = 0.0;
    float* scratch = nullptr;    // >= 4 * maxChunk floats of scratch, for modules that need it
};

// beat divisions shared by sync controls (index -> beats)
inline double divBeats (int idx)
{
    static const double d[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 0.0625 };
    return d[std::min (std::max (idx, 0), 6)];
}
} // namespace vf
