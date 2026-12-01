// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — engine unit test (no JUCE): every effect type, every preset, timing, determinism, CPU
#include "../Source/dsp/VocalEngine.h"
#include <cstdio>
#include <chrono>
#include <string>

using namespace vf;
static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

// synthetic "vocal": band-limited saw with vibrato, syllable envelope, breath noise and sibilant bursts
static void makeVoice (std::vector<float>& L, std::vector<float>& R, double sr, int n, uint64_t seed = 7)
{
    Rng rng; rng.seed (seed);
    L.assign ((size_t) n, 0); R.assign ((size_t) n, 0);
    double ph = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double note = 57.0 + 2.0 * std::floor (std::fmod (t * 2.0, 4.0)) + 0.3 * std::sin (2 * 3.14159 * 5.5 * t);
        const double f = 440.0 * std::pow (2.0, (note - 69.0) / 12.0);
        ph += f / sr; ph -= std::floor (ph);
        float s = 0;
        for (int h = 1; h < 20 && f * h < sr * 0.45; ++h) s += (float) (std::sin (2 * 3.14159265 * ph * h) / h);
        const double syl = std::fmod (t, 0.5);
        float env = (float) (syl < 0.4 ? std::min (1.0, syl / 0.02) * std::min (1.0, (0.4 - syl) / 0.05) : 0.0);
        float sib = (syl > 0.4 && syl < 0.45) ? rng.bi() * 0.15f : 0.0f;
        const float v = 0.25f * s * env + sib + rng.bi() * 0.002f;
        L[(size_t) i] = v; R[(size_t) i] = v;
    }
}

static double rms (const std::vector<float>& v, size_t from = 0)
{
    double s = 0; for (size_t i = from; i < v.size(); ++i) s += v[i] * v[i];
    return std::sqrt (s / std::max<size_t> (1, v.size() - from));
}

static bool runEngine (Engine& e, std::vector<float> L, std::vector<float> R, int block, std::vector<float>& outL, std::vector<float>& outR,
                       bool playing = true, double bpm = 120.0, const std::vector<float>* sc = nullptr)
{
    const double sr = 48000;
    MidiOutQueue mq;
    const int n = (int) L.size();
    for (int off = 0; off < n; off += block)
    {
        const int bn = std::min (block, n - off);
        Transport tr; tr.bpm = bpm; tr.playing = playing; tr.ppq = off / sr * bpm / 60.0;
        mq.clear();
        MidiInEvent ev[2] = { { 0, 0x90, 60, 100 }, { 0, 0x90, 64, 100 } };
        e.process (L.data() + off, R.data() + off, bn, sc ? sc->data() + off : nullptr, sc ? sc->data() + off : nullptr, tr, off == 0 ? ev : nullptr, off == 0 ? 2 : 0, &mq);
    }
    outL = L; outR = R;
    for (float x : outL) if (! std::isfinite (x)) return false;
    for (float x : outR) if (! std::isfinite (x)) return false;
    return true;
}

static void setDefaults (Engine& e, int m, int t, float mix = 1.0f)
{
    e.params[m].on = true; e.params[m].type = t; e.params[m].mix = mix;
    for (int k = 0; k < 3; ++k) e.params[m].knob[k] = realToKnob (cat::kModules[m].types[t].k[k], cat::kModules[m].types[t].k[k].def);
}

int main()
{
    const double sr = 48000;
    const int n = (int) (sr * 3.0);
    std::vector<float> L, R, oL, oR, sc;
    makeVoice (L, R, sr, n);
    // sidechain: four-on-the-floor kick
    sc.assign ((size_t) n, 0.0f);
    for (int i = 0; i < n; ++i) { const double t = std::fmod (i / sr, 0.5); sc[(size_t) i] = (float) (std::sin (2 * 3.14159 * 55 * t) * std::exp (-t * 20)); }
    const double inRms = rms (L);
    std::printf ("input rms %.4f\n", inRms);

    // 1) every type of every module, alone, at defaults
    int silent = 0, total = 0;
    double worstCpu = 0; std::string worstName;
    for (int m = 0; m < cat::kNumModules; ++m)
        for (int t = 0; t < cat::kModules[m].numTypes; ++t)
        {
            Engine e; e.prepare (sr, 512);
            setDefaults (e, m, t);
            const auto t0 = std::chrono::steady_clock::now();
            const bool ok = runEngine (e, L, R, 512, oL, oR, true, 120.0, (m == 2 || m == 9 || m == 11 || m == 12 || m == 13) ? &sc : nullptr);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double cpu = secs / 3.0 * 100.0;
            ++total;
            const double r = 0.5 * (rms (oL, (size_t) sr) + rms (oR, (size_t) sr));
            double pk = 0; for (size_t i = 0; i < oL.size(); ++i) pk = std::max (pk, (double) std::max (std::fabs (oL[i]), std::fabs (oR[i])));
            CHECK (ok, "non-finite output: %s / %s", cat::kModules[m].title, cat::kModules[m].types[t].name);
            CHECK (pk < 4.0, "runaway level %.2f: %s / %s", pk, cat::kModules[m].title, cat::kModules[m].types[t].name);
            if (r < 0.003) { ++silent; std::printf ("  quiet (rms %.5f): %s / %s\n", r, cat::kModules[m].code, cat::kModules[m].types[t].name); }
            if (cpu > worstCpu) { worstCpu = cpu; worstName = std::string (cat::kModules[m].code) + " / " + cat::kModules[m].types[t].name; }
            if (cpu > 15.0) std::printf ("  heavy CPU %.1f%%: %s / %s\n", cpu, cat::kModules[m].code, cat::kModules[m].types[t].name);
        }
    std::printf ("types tested: %d, quiet: %d, worst CPU %.1f%% of one core (%s)\n", total, silent, worstCpu, worstName.c_str());
    CHECK (total == 365, "expected 365 types, got %d", total);

    // 2) every preset chain
    for (int p = 0; p < cat::kNumPresets; ++p)
    {
        Engine e; e.prepare (sr, 512);
        const auto& pr = cat::kPresets[p];
        for (int s = 0; s < pr.numSlots; ++s)
        {
            auto& mp = e.params[pr.slots[s].module];
            mp.on = true; mp.type = pr.slots[s].type; mp.knob[0] = pr.slots[s].a; mp.knob[1] = pr.slots[s].b; mp.knob[2] = pr.slots[s].c; mp.mix = pr.slots[s].mix;
        }
        e.globals.spaceFirst = pr.spaceFirst; e.globals.limiter = pr.limiter;
        const bool ok = runEngine (e, L, R, 480, oL, oR, true, 120.0, &sc);
        CHECK (ok, "preset non-finite: %s", pr.name);
        const double r = rms (oL, (size_t) sr);
        if (r < 0.003) std::printf ("  quiet preset (rms %.5f): %s\n", r, pr.name);
    }
    std::printf ("presets tested: %d\n", cat::kNumPresets);

    // 3) determinism: same seed -> identical, different seed -> different (random glitch)
    {
        std::vector<float> aL, aR, bL, bR, cL, cR;
        auto run = [&] (uint64_t seed, std::vector<float>& ol, std::vector<float>& orr)
        {
            Engine e; e.globals.seed = seed; e.prepare (sr, 512);
            setDefaults (e, 10, 14); e.params[10].knob[0] = 1.0f;   // random glitch, 100% chance
            setDefaults (e, 8, 4);                                     // choir (random voice drift)
            runEngine (e, L, R, 256, ol, orr);
        };
        run (11, aL, aR); run (11, bL, bR); run (12, cL, cR);
        bool same = true, diff = false;
        for (size_t i = 0; i < aL.size(); ++i) { if (aL[i] != bL[i] || aR[i] != bR[i]) same = false; if (aL[i] != cL[i]) diff = true; }
        CHECK (same, "same seed must give identical output");
        CHECK (diff, "different seed should change the random glitch pattern");
        std::printf ("determinism: same=%d different-seed-differs=%d\n", same, diff);
    }

    // 4) block-size independence (chunked engine): 64 vs 517 sample host blocks give identical output
    {
        std::vector<float> aL, aR, bL, bR;
        for (int pass = 0; pass < 2; ++pass)
        {
            Engine e; e.prepare (sr, 1024);
            setDefaults (e, 5, 0); setDefaults (e, 3, 5, 0.3f);
            runEngine (e, L, R, pass == 0 ? 64 : 517, pass == 0 ? aL : bL, pass == 0 ? aR : bR);
        }
        double md = 0; for (size_t i = 0; i < aL.size(); ++i) md = std::max (md, (double) std::fabs (aL[i] - bL[i]));
        // chunks align to the host block start, so a 517 block is split differently: allow tiny smoothing differences only
        CHECK (md < 0.05, "block size changed output too much (%.4f)", md);
        std::printf ("block-size max difference: %.6f\n", md);
    }

    // 5) sample-accurate tempo sync: trance gate 1/16 at 120 BPM opens/closes on 0.125 s boundaries
    {
        Engine e; e.prepare (sr, 512);
        setDefaults (e, 10, 5);
        e.params[10].knob[0] = realToKnob (cat::kModules[10].types[5].k[0], 4); // 1/16
        e.params[10].knob[1] = realToKnob (cat::kModules[10].types[5].k[1], 0); // pattern 0: on/off alternate
        e.params[10].knob[2] = 0.0f;                                           // hard edges
        std::vector<float> cL ((size_t) sr, 0.5f), cR ((size_t) sr, 0.5f);
        runEngine (e, cL, cR, 333, oL, oR);
        const int step = (int) std::ceil (0.125 * sr - 1e-4);  // 6000 samples
        // the 2nd sixteenth (samples 6000..11999) must be gated, the 3rd open
        const double mid2 = std::fabs (oL[(size_t) (step + step / 2)]), mid3 = std::fabs (oL[(size_t) (2 * step + step / 2)]);
        // edge: within 1 ms of the boundary the gain must already be falling
        const double before = std::fabs (oL[(size_t) (step - 2)]), after = std::fabs (oL[(size_t) (step + 96)]);
        CHECK (mid2 < 0.01 && mid3 > 0.45, "gate pattern wrong (%.3f / %.3f)", mid2, mid3);
        CHECK (before > 0.45 && after < 0.05, "gate edge not at 6000 samples (%.3f -> %.3f)", before, after);
        std::printf ("tempo gate: open %.3f, closed %.3f, edge %.3f -> %.3f at sample %d\n", mid3, mid2, before, after, step);
    }

    // 6) bypass is clean: no modules on -> output equals input exactly
    {
        Engine e; e.prepare (sr, 512);
        runEngine (e, L, R, 512, oL, oR);
        double md = 0; for (size_t i = 0; i < L.size(); ++i) md = std::max (md, (double) std::fabs (oL[i] - L[i]));
        CHECK (md < 1e-6, "bypass not transparent (%.8f)", md);
        std::printf ("bypass max difference: %.9f\n", md);
    }

    // 7) pitch effects measurably do what they say (sine in, tracked pitch out)
    {
        auto measure = [&] (int m, int t, float inHz, const float* real) -> float
        {
            Engine e; e.prepare (sr, 512);
            setDefaults (e, m, t);
            if (real != nullptr) for (int k = 0; k < 3; ++k) if (real[k] > -9999) e.params[m].knob[k] = realToKnob (cat::kModules[m].types[t].k[k], real[k]);
            const int len = (int) sr * 2;
            std::vector<float> a ((size_t) len), b;
            for (int i = 0; i < len; ++i) a[(size_t) i] = 0.3f * (float) std::sin (2 * 3.14159265 * inHz * i / sr);
            b = a;
            runEngine (e, a, b, 512, oL, oR);
            PitchTracker pt; pt.prepare (sr);
            float sum = 0; int cnt = 0;
            for (int i = 0; i < len; ++i) { pt.push (oL[(size_t) i]); if (i > len / 2 && pt.voiced && (i % 512) == 0) { sum += pt.hz; ++cnt; } }
            return cnt ? sum / cnt : 0.0f;
        };
        const float octDown = measure (0, 0, 440, nullptr);
        const float noOpt[3] = { 0, 0, 440 };
        const float tuned = measure (0, 10, 452, noOpt);             // A4 + ~47 cents -> snaps to 440
        const float fp[3] = { 12, 0, 0 };
        const float up = measure (0, 12, 330, fp);                     // formant-preserving +12 st
        const float vs[3] = { 7, 0, 45 };
        const float vari = measure (0, 13, 300, vs);                   // varispeed +7 st
        std::printf ("pitch: octave-down 440->%.1f, tuner 452->%.1f, formant +12 330->%.1f, varispeed +7 300->%.1f\n", octDown, tuned, up, vari);
        CHECK (std::fabs (octDown - 220) < 4, "octave down wrong (%.1f)", octDown);
        CHECK (std::fabs (tuned - 440) < 4, "chromatic tuner did not snap (%.1f)", tuned);
        CHECK (std::fabs (up - 660) < 8, "formant-preserving shift wrong (%.1f)", up);
        CHECK (std::fabs (vari - 300 * std::pow (2.0f, 7 / 12.0f)) < 6, "varispeed wrong (%.1f)", vari);
    }

    // 8) pitch tracker accuracy on harmonic-rich tones (what the tuners and readout rely on)
    for (float f0 : { 110.0f, 220.0f, 330.0f, 587.0f })
    {
        PitchTracker pt; pt.prepare (sr);
        double ph = 0; float sum = 0; int cnt = 0;
        for (int i = 0; i < (int) sr; ++i)
        {
            ph += f0 / sr; ph -= std::floor (ph);
            float s = 0; for (int h = 1; h < 30; ++h) s += (float) (std::sin (2 * 3.14159265 * ph * h) / h);
            pt.push (0.2f * s);
            if (i > (int) sr / 4 && pt.voiced && i % 256 == 0) { sum += pt.hz; ++cnt; }
        }
        const float est = cnt ? sum / cnt : 0;
        const float cents = 1200.0f * std::log2 (std::max (est, 1.0f) / f0);
        std::printf ("tracker: %.0f Hz saw -> %.2f Hz (%+.1f cents)\n", f0, est, cents);
        CHECK (std::fabs (cents) < 10.0f, "pitch tracker off by %.1f cents at %.0f Hz", cents, f0);
    }

    std::printf (failures == 0 ? "ALL ENGINE TESTS PASSED\n" : "%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
