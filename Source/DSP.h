#pragma once
// VoxStack – DSP building blocks (header only, no allocations in process calls)

#include <cmath>
#include <vector>
#include <array>
#include <algorithm>
#include <cstdint>

namespace vox
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) noexcept     { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept      { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float timeCoeff (float ms, double sr) noexcept
{
    return ms <= 0.0f ? 0.0f : (float) std::exp (-1.0 / (ms * 0.001 * sr));
}

//==============================================================================
// Static compressor curve: returns gain reduction in dB (>= 0)
inline float compCurve (float inDb, float thr, float ratio, float knee) noexcept
{
    const float slope = 1.0f - 1.0f / std::max (ratio, 1.0f);
    const float over  = inDb - thr;
    if (knee <= 0.01f)
        return over > 0.0f ? over * slope : 0.0f;
    if (2.0f * over <= -knee)
        return 0.0f;
    if (2.0f * over < knee)
    {
        const float t = over + knee * 0.5f;
        return slope * t * t / (2.0f * knee);
    }
    return over * slope;
}

//==============================================================================
// RBJ biquad, transposed direct form II
struct Biquad
{
    enum Type { LP, HP, BP, Peak, LowShelf, HighShelf };

    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    void reset() noexcept { z1 = z2 = 0; }

    inline float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void set (Type t, double sr, double f, double q, double gainDb = 0.0) noexcept
    {
        f = std::min (std::max (f, 10.0), sr * 0.49);
        q = std::max (q, 0.05);
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double w  = 2.0 * kPi * f / sr;
        const double cw = std::cos (w), sw = std::sin (w);
        const double al = sw / (2.0 * q);
        double B0 = 1, B1 = 0, B2 = 0, A0 = 1, A1 = 0, A2 = 0;

        switch (t)
        {
            case LP:  B0 = (1 - cw) * 0.5; B1 = 1 - cw; B2 = B0; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
            case HP:  B0 = (1 + cw) * 0.5; B1 = -(1 + cw); B2 = B0; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
            case BP:  B0 = al; B1 = 0; B2 = -al; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
            case Peak:
                B0 = 1 + al * A; B1 = -2 * cw; B2 = 1 - al * A;
                A0 = 1 + al / A; A1 = -2 * cw; A2 = 1 - al / A; break;
            case LowShelf:
            {
                const double s = 2.0 * std::sqrt (A) * al;
                B0 = A * ((A + 1) - (A - 1) * cw + s);
                B1 = 2 * A * ((A - 1) - (A + 1) * cw);
                B2 = A * ((A + 1) - (A - 1) * cw - s);
                A0 = (A + 1) + (A - 1) * cw + s;
                A1 = -2 * ((A - 1) + (A + 1) * cw);
                A2 = (A + 1) + (A - 1) * cw - s;
                break;
            }
            case HighShelf:
            {
                const double s = 2.0 * std::sqrt (A) * al;
                B0 = A * ((A + 1) + (A - 1) * cw + s);
                B1 = -2 * A * ((A - 1) + (A + 1) * cw);
                B2 = A * ((A + 1) + (A - 1) * cw - s);
                A0 = (A + 1) - (A - 1) * cw + s;
                A1 = 2 * ((A - 1) - (A + 1) * cw);
                A2 = (A + 1) - (A - 1) * cw - s;
                break;
            }
        }
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }
};

//==============================================================================
// Noise gate / expander with hysteresis + hold (stereo linked, external detector)
struct Gate
{
    double sr = 48000;
    Biquad keyHP;
    float env = 0, gain = 1;
    int holdLeft = 0;
    bool open = true;

    float thrDb = -50, rangeDb = 18, rangeGain = 0.125f;
    float attC = 0, relC = 0, envRelC = 0;
    int holdSamples = 0;

    void prepare (double s) { sr = s; keyHP.set (Biquad::HP, sr, 120.0, 0.707); reset(); }
    void reset() { keyHP.reset(); env = 0; gain = 1; holdLeft = 0; open = true; }

    void setParams (float thr, float range, float attMs, float holdMs, float relMs)
    {
        thrDb = thr; rangeDb = range; rangeGain = dbToGain (-range);
        attC = timeCoeff (attMs, sr);
        relC = timeCoeff (relMs, sr);
        envRelC = timeCoeff (15.0f, sr);
        holdSamples = (int) (holdMs * 0.001 * sr);
    }

    inline float process (float key) noexcept
    {
        const float x = std::abs (keyHP.process (key));
        env = x > env ? x : x + envRelC * (env - x);
        const float envDb = gainToDb (env);

        if (envDb > thrDb)               { open = true; holdLeft = holdSamples; }
        else if (envDb < thrDb - 4.0f)   { if (holdLeft > 0) --holdLeft; else open = false; }

        const float target = open ? 1.0f : rangeGain;
        const float c = target > gain ? attC : relC;
        gain = target + c * (gain - target);
        return gain;
    }

};

//==============================================================================
// Split-band / wideband de-esser
struct DeEsser
{
    double sr = 48000;
    Biquad detHP1, detHP2;
    std::array<Biquad, 2> split;
    float env = 0;
    float attC = 0, relC = 0;
    float thr = -28, range = 8;
    float lastGr = 0;

    void prepare (double s) { sr = s; attC = timeCoeff (0.3f, sr); relC = timeCoeff (60.0f, sr); reset(); }
    void reset() { detHP1.reset(); detHP2.reset(); for (auto& b : split) b.reset(); env = 0; lastGr = 0; }

    void setParams (float freq, float t, float r)
    {
        thr = t; range = r;
        detHP1.set (Biquad::HP, sr, freq * 0.85, 0.707);
        detHP2.set (Biquad::Peak, sr, freq * 1.2, 0.9, 4.0);
        for (auto& b : split) b.set (Biquad::LP, sr, freq, 0.707);
    }

    // returns gain for the sibilant band
    inline float detect (float mid) noexcept
    {
        const float d = std::abs (detHP2.process (detHP1.process (mid)));
        const float c = d > env ? attC : relC;
        env = d + c * (env - d);
        const float gr = std::min (range, compCurve (gainToDb (env), thr, 5.0f, 6.0f));
        lastGr = gr;
        return dbToGain (-gr);
    }

    // split-mode helper: returns low band, high = x - low
    inline float low (int ch, float x) noexcept { return split[(size_t) ch].process (x); }
};

//==============================================================================
// Opto-style program dependent leveler (one knob)
struct Leveler
{
    double sr = 48000;
    float ms = 0, grDb = 0, charge = 0;
    float detC = 0, attC = 0, chargeC = 0;
    float thr = -20;

    void prepare (double s)
    {
        sr = s;
        detC = timeCoeff (4.0f, sr);
        attC = timeCoeff (10.0f, sr);
        chargeC = timeCoeff (1500.0f, sr);
        reset();
    }
    void reset() { ms = 0; grDb = 0; charge = 0; }
    void setAmount (float amount01) { thr = -6.0f - amount01 * 36.0f; }

    inline float process (float det) noexcept
    {
        ms = det * det + detC * (ms - det * det);
        const float lvl = 10.0f * std::log10 (ms + 1.0e-12f) + 3.0f;
        const float target = compCurve (lvl, thr, 3.0f, 10.0f);

        if (target > grDb)
            grDb = target + attC * (grDb - target);
        else
        {
            const float relMs = 60.0f + 1400.0f * charge;
            const float c = (float) std::exp (-1.0 / (relMs * 0.001 * sr));
            grDb = target + c * (grDb - target);
        }
        const float ch = std::min (1.0f, grDb / 8.0f);
        charge = ch + chargeC * (charge - ch);
        return dbToGain (-grDb);
    }
};

//==============================================================================
// VCA glue compressor (feed forward, log domain smoothing)
struct GlueComp
{
    double sr = 48000;
    float grDb = 0;
    float thr = -18, ratio = 3, knee = 6, attC = 0, relC = 0;

    void prepare (double s) { sr = s; reset(); }
    void reset() { grDb = 0; }
    void setParams (float t, float r, float a, float rel, float k)
    {
        thr = t; ratio = r; knee = k;
        attC = timeCoeff (a, sr); relC = timeCoeff (rel, sr);
    }
    inline float process (float detAbs) noexcept
    {
        const float target = compCurve (gainToDb (detAbs), thr, ratio, knee);
        const float c = target > grDb ? attC : relC;
        grDb = target + c * (grDb - target);
        return dbToGain (-grDb);
    }
};

//==============================================================================
// Lead-vocal sidechain ducker: broadband dip + dynamic presence "pocket"
struct Ducker
{
    double sr = 48000;
    Biquad keyHP;
    std::array<Biquad, 2> bell;
    float env = 0, grB = 0, grP = 0;
    float envAtt = 0, envRel = 0, attC = 0, relC = 0;
    float thr = -35, depth = 4, pocket = 4, freq = 2500;
    int counter = 0;
    float lastScDb = -120.0f;

    void prepare (double s)
    {
        sr = s; keyHP.set (Biquad::HP, sr, 150.0, 0.707);
        envAtt = timeCoeff (1.0f, sr); envRel = timeCoeff (40.0f, sr);
        reset();
    }
    void reset() { keyHP.reset(); for (auto& b : bell) b.reset(); env = 0; grB = grP = 0; counter = 0; }
    void setParams (float t, float d, float p, float f, float a, float r)
    {
        thr = t; depth = d; pocket = p; freq = f;
        attC = timeCoeff (a, sr); relC = timeCoeff (r, sr);
    }

    // call once per sample with sidechain mono; returns broadband gain, updates bell coefficients
    inline float process (float sc) noexcept
    {
        const float x = std::abs (keyHP.process (sc));
        env = x > env ? x + envAtt * (env - x) : x + envRel * (env - x);
        lastScDb = gainToDb (env);
        const float amt = std::min (1.0f, std::max (0.0f, (lastScDb - thr) / 10.0f));

        const float tB = depth * amt, tP = pocket * amt;
        grB = tB + (tB > grB ? attC : relC) * (grB - tB);
        grP = tP + (tP > grP ? attC : relC) * (grP - tP);

        if (--counter <= 0)
        {
            counter = 16;
            for (auto& b : bell) b.set (Biquad::Peak, sr, freq, 1.1, -grP);
        }
        return dbToGain (-grB);
    }
    inline float bellProcess (int ch, float x) noexcept { return bell[(size_t) ch].process (x); }
};

//==============================================================================
// Small deterministic RNG (xorshift) – realtime safe
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 1) : s (seed ? seed : 1u) {}
    inline float next() noexcept   // -1..1
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) ((double) s / 4294967295.0) * 2.0f - 1.0f;
    }
};

//==============================================================================
// Stacker: up to 4 synthetic double voices (dual-tap pitch shift + drifting delay)
struct Stacker
{
    static constexpr int maxVoices = 4;

    struct Voice
    {
        float phase = 0;
        float driftD = 0, driftC = 0, tgtD = 0, tgtC = 0;
        int   driftCounter = 0;
        Rng   rng { 1 };
        Biquad tone, hp;
    };

    double sr = 48000;
    std::vector<float> buf;
    int mask = 0, w = 0;
    std::array<Voice, maxVoices> v;
    float driftSmooth = 0;

    // per-voice layout
    static constexpr float panPos[maxVoices]   = { -1.0f, 1.0f, -0.55f, 0.55f };
    static constexpr float detSign[maxVoices]  = { 1.0f, -1.0f, -0.65f, 0.7f };
    static constexpr float delayMul[maxVoices] = { 1.0f, 1.45f, 0.62f, 1.85f };

    void prepare (double s)
    {
        sr = s;
        int size = 1;
        while (size < (int) (sr * 0.35)) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        driftSmooth = timeCoeff (180.0f, sr);
        for (int i = 0; i < maxVoices; ++i)
        {
            v[(size_t) i].rng = Rng (0x1234567u * (uint32_t) (i + 1) + 77u);
            v[(size_t) i].phase = 0.25f * (float) i;
            v[(size_t) i].hp.set (Biquad::HP, sr, 110.0, 0.707);
        }
        reset();
    }

    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        w = 0;
        for (auto& x : v) { x.tone.reset(); x.hp.reset(); x.driftD = x.driftC = x.tgtD = x.tgtC = 0; x.driftCounter = 0; }
    }

    void setTone (float hz) { for (auto& x : v) x.tone.set (Biquad::LP, sr, hz, 0.6); }

    inline float read (float d) const noexcept
    {
        const int id = (int) d;
        const float f = d - (float) id;
        const int i0 = w - id - 1;
        const float xm1 = buf[(size_t) ((i0 - 1) & mask)];
        const float x0  = buf[(size_t) (i0 & mask)];
        const float x1  = buf[(size_t) ((i0 + 1) & mask)];
        const float x2  = buf[(size_t) ((i0 + 2) & mask)];
        const float t = 1.0f - f;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    // mono in, adds voices to outL/outR
    inline void process (float in, float& outL, float& outR, int numVoices,
                         float detuneCents, float delayMs, float spread, float vary,
                         float voiceGain) noexcept
    {
        buf[(size_t) w] = in;

        const float W = (float) (0.030 * sr);              // pitch-shift window
        const float msToS = (float) (sr * 0.001);

        for (int k = 0; k < numVoices; ++k)
        {
            auto& vc = v[(size_t) k];

            if (--vc.driftCounter <= 0)
            {
                vc.driftCounter = (int) (sr * (0.12 + 0.25 * (0.5 + 0.5 * vc.rng.next())));
                vc.tgtD = vc.rng.next();
                vc.tgtC = vc.rng.next();
            }
            vc.driftD = vc.tgtD + driftSmooth * (vc.driftD - vc.tgtD);
            vc.driftC = vc.tgtC + driftSmooth * (vc.driftC - vc.tgtC);

            const float cents = detuneCents * detSign[k] + vary * 7.0f * vc.driftC;
            const float ratio = std::exp2 (cents / 1200.0f);

            vc.phase += (1.0f - ratio) / W;
            vc.phase -= std::floor (vc.phase);

            const float base = 2.0f + msToS * (1.0f + delayMs * delayMul[k] + vary * 4.0f * (0.5f + 0.5f * vc.driftD));
            float p2 = vc.phase + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;

            const float s1 = std::sin ((float) kPi * vc.phase);
            const float g1 = s1 * s1;
            const float s = g1 * read (base + vc.phase * W) + (1.0f - g1) * read (base + p2 * W);

            const float y = vc.tone.process (vc.hp.process (s)) * voiceGain;
            const float ang = (spread * panPos[k] + 1.0f) * (float) kPi * 0.25f;
            outL += y * std::cos (ang);
            outR += y * std::sin (ang);
        }
        w = (w + 1) & mask;
    }
};

//==============================================================================
struct DcBlocker
{
    float x1 = 0, y1 = 0, R = 0.999f;
    void prepare (double sr) { R = (float) (1.0 - 2.0 * kPi * 12.0 / sr); reset(); }
    void reset() { x1 = y1 = 0; }
    inline float process (float x) noexcept { const float y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
};

//==============================================================================
struct IntDelay
{
    std::vector<float> buf; int w = 0, d = 0;
    void prepare (int delaySamples) { d = std::max (0, delaySamples); buf.assign ((size_t) d + 1, 0.0f); w = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline float process (float x) noexcept
    {
        if (d == 0) return x;
        buf[(size_t) w] = x;
        int r = w - d; if (r < 0) r += (int) buf.size();
        w = (w + 1) % (int) buf.size();
        return buf[(size_t) r];
    }
};

} // namespace vox
