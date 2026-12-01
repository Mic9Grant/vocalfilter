// © 2026 Danvion Michael Grant — all rights reserved
// Vocal Filter — module interface
#pragma once
#include "Engines.h"

namespace vf
{
struct Module
{
    virtual ~Module() = default;
    virtual void prepare (double sr, int maxChunk) = 0;
    virtual void reset() = 0;
    // k[0..2] = knob values in real units (see FxCatalog). Processes in place. Output = fully wet signal.
    virtual void process (float* L, float* R, int n, int type, const float* k, Ctx& c) = 0;
    virtual bool needsPitch (int /*type*/) const { return false; }
    double sr = 48000.0;
    Rng rng;
};

// pitch-correction helper shared by tuner types
struct Corrector
{
    float ratio = 1.0f;
    inline float target (const Ctx& c, float targetMidi)
    {
        if (! c.voiced || c.pitchHz <= 0) return 1.0f;
        return stToRatio (clampf (targetMidi - hzToMidi (c.pitchHz), -12.0f, 12.0f));
    }
    inline float step (float tgt, float coef) { ratio = tgt + coef * (ratio - tgt); return ratio; }
};

inline float grainWinFor (const Ctx& c, double sr)
{
    const float per = c.pitchHz > 50 ? (float) (sr / c.pitchHz) : (float) (sr * 0.02);
    return clampf (per * 2.0f, (float) (sr * 0.008), (float) (sr * 0.045));
}
inline void panGains (float pan, float& gl, float& gr) // pan -1..1, constant power
{
    const float a = (clampf (pan, -1, 1) + 1.0f) * 0.25f * kPi;
    gl = std::cos (a) * 1.41421356f; gr = std::sin (a) * 1.41421356f;
    gl = std::min (gl, 1.0f); gr = std::min (gr, 1.0f);
}
} // namespace vf
