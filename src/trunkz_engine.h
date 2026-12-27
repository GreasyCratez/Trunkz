// trunkz_engine.h - the Trunkz DSP: the preamp of a suitcase electric piano and its two-lamp stereo "vibrato".
//
// SPDX-License-Identifier: MIT
//
// SIGNAL FLOW (per channel)
//   in -> preamp (soft, asymmetric, antiderivative anti-aliased; BARK) -> BASS shelf -> TREBLE shelf -> MIDS peak
//      -> SPARKLE (bell + high shelf) -> the circuit's own high-pass / low-pass / top lift
//      -> movement gain (one lamp and photocell per side) -> CABINET (amount) -> VOLUME, Level -> hiss -> Mix
//      -> soft ceiling -> Engage crossfade (off = the input, bit exact)
//   movement: LFO -> lamp drive (side R gets the other half of the wave) -> filament temperature (thermal lag)
//             -> light -> photocell (fast to light, slow to dark) -> gain = 1 - Intensity * shade
//
// CIRCUIT
//   0 Lamp   the 80 W discrete preamp: warm, two lamps 180 degrees apart, the two sides add up to a steady level
//   1 Slide  the 100 W op-amp preamp: cleaner and brighter, each side only uses half of the wave, so the level dips
//   2 Mono   the first version: one square-ish tremolo on both sides, thin and a little dirty
//
// The lamp and photocell numbers are our own model (docs/DESIGN.md); the thinking comes from our own Vibez engine.
// Realtime: no allocation anywhere; transcendentals only at control rate (every 16 samples).

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace trunkz {

constexpr int kCtrl = 16;
constexpr double kPi = 3.141592653589793;

struct Settings
{
    float treble = 0.5f, bass = 0.5f;   // 0..1, 0.5 = flat
    float speedHz = 4.4f;
    float intensity = 0.6f;             // 0..1
    float volume = 1.0f;                // gain
    float level = 1.0f;                 // gain
    bool vibrato = true;
    bool engage = true;
    int circuit = 0;                    // 0 Lamp, 1 Slide, 2 Mono
    float bark = 0.2f;                  // 0..1
    float mids = 0.0f;                  // -1..1
    float sparkle = 0.0f;               // 0..1
    float width = 1.0f;                 // 0 = both sides follow the left lamp, 1 = ping-pong
    float shape = 0.0f;                 // 0 round .. 1 square
    float cabinet = 0.0f;               // 0..1
    bool sync = false;
    double divQuarters = 1.0;
    double bpm = 120.0;
    bool playing = false;
    double ppq = 0.0;                   // song position at the first sample of the block
    bool key = false;                   // a hit restarts the movement
    float noise = 0.0f;                 // 0..1
    float mix = 1.0f;                   // 0..1
    // BENT (all inert unless bend)
    bool bend = false;
    float hop = 0, stuck = 0, loose = 0, audioLamp = 0, mains = 0, starve = 0;
    int caps = 0;                       // 0 stock, 1 tiny, 2 huge
};

// what a circuit is made of: every number glides when CIRCUIT changes, so nothing clicks
enum { cGain, cBias, cHp, cLp, cBassHz, cBassDb, cTrebHz, cTrebDb, cTopDb, cNum };
constexpr float kCircuit[3][cNum] = {
    // gain  bias   hp Hz  lp Hz   bass Hz dB   treble Hz dB  top dB
    { 1.00f, 0.28f,  25.f, 11500.f,  90.f, 14.f, 2500.f, 13.f,  0.0f },
    { 0.55f, 0.05f,  18.f, 17000.f,  85.f, 15.f, 3000.f, 15.f,  2.5f },
    { 1.50f, 0.48f, 120.f,  5500.f, 100.f, 12.f, 2200.f, 12.f, -1.0f },
};

// filament and photocell time constants in seconds, per circuit: heat, cool, cell to light, cell to dark (our model)
constexpr double kTimes[3][4] = { { 0.006, 0.016, 0.002, 0.060 }, { 0.003, 0.005, 0.002, 0.009 }, { 0.0, 0.0, 0.0, 0.0 } };
constexpr double kShadeK = 1.0, kCellGamma = 1.4, kMaxDepth = 0.96;
// Lamp: the two cells are wired against each other, which takes out most of what they do in common (our model)
constexpr double kBalance = 0.35;

// ---- a trapezoidal state-variable filter (safe to retune while running) ----------------------------------------------
struct Coef { float a1 = 0, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0; };
struct State
{
    float c1 = 0, c2 = 0;
    float run(const Coef& c, float x)
    {
        const float v3 = x - c2;
        const float v1 = c.a1 * c1 + c.a2 * v3;
        const float v2 = c2 + c.a2 * c1 + c.a3 * v3;
        c1 = 2.0f * v1 - c1;
        c2 = 2.0f * v2 - c2;
        return c.m0 * x + c.m1 * v1 + c.m2 * v2;
    }
};
enum Kind { kLow, kHigh, kBell, kLowShelf, kHighShelf };
inline Coef design(Kind kind, double fs, double hz, double q, double db)
{
    const double A = std::pow(10.0, db / 40.0);
    double g = std::tan(kPi * std::min(hz, 0.45 * fs) / fs);
    double k = 1.0 / q;
    if (kind == kLowShelf) g /= std::sqrt(A);
    if (kind == kHighShelf) g *= std::sqrt(A);
    if (kind == kBell) k = 1.0 / (q * A);
    Coef c;
    c.a1 = (float)(1.0 / (1.0 + g * (g + k)));
    c.a2 = (float)(g * c.a1);
    c.a3 = (float)(g * c.a2);
    switch (kind)
    {
        case kLow: c.m0 = 0; c.m1 = 0; c.m2 = 1; break;
        case kHigh: c.m0 = 1; c.m1 = (float)-k; c.m2 = -1; break;
        case kBell: c.m0 = 1; c.m1 = (float)(k * (A * A - 1.0)); c.m2 = 0; break;
        case kLowShelf: c.m0 = 1; c.m1 = (float)(k * (A - 1.0)); c.m2 = (float)(A * A - 1.0); break;
        case kHighShelf: c.m0 = (float)(A * A); c.m1 = (float)(k * (1.0 - A) * A); c.m2 = (float)(1.0 - A * A); break;
    }
    return c;
}

// one side's filament and photocell
struct Lamp
{
    double temp = 0.0, cell = 0.0;
};

class Engine
{
public:
    void prepare(double sampleRate)
    {
        fs_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
        smooth_ = (float)(1.0 - std::exp(-kCtrl / (0.015 * fs_)));
        engStep_ = (float)(1.0 / (0.008 * fs_));
        reset();
    }

    void reset()
    {
        for (auto& l : lamp_) l = Lamp{};
        for (auto& ch : ch_) ch = Chan{};
        phase_ = 0.0; offset_ = 0.0; mainsPh_ = 0.0; flick_ = 0.0; flickTarget_ = 0.0; flickLeft_ = 0;
        fast_ = slow_ = peak_ = 0.0f; hold_ = 0; count_ = 0; first_ = true; rng_ = 0x2468ace1u; monoL_ = 0.0; soft_[0] = soft_[1] = 1.0; gliding_ = false;
        engGain_ = -1.0f; gain_[0] = gain_[1] = 1.0f; dGain_[0] = dGain_[1] = 0.0f; hiss_[0] = hiss_[1] = 0.0f; humPh_ = 0.0f;
    }

    // inL / inR and outL / outR may be the same buffers
    void process(const Settings& s, const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        if (engGain_ < 0.0f) engGain_ = s.engage ? 1.0f : 0.0f;
        int done = 0;
        while (done < n)
        {
            if (count_ <= 0)
            {
                control(s, done);
                count_ = kCtrl;
            }
            const int m = std::min(count_, n - done);
            run(s, inL + done, inR + done, outL + done, outR + done, m);
            count_ -= m;
            done += m;
        }
    }

    // ----- for the tests -----------------------------------------------------------------------------------------
    float moveGain(int side) const { return gain_[side]; }
    double lfoHz() const { return curHz_; }
    double lfoPhase() const { return phase_; }

private:
    enum { sGain, sBias, sHp, sLp, sBassHz, sBassDb, sTrebHz, sTrebDb, sTopDb,
           sBassK, sTrebK, sMids, sSpark, sCab, sOut, sMix, sDepth, sWidth, sNoise, sShape, sNum };
    enum { fBass, fTreb, fMids, fBell, fAir, fHp, fLp, fTop, kNumEq };
    enum { fCabHp, fCabBump, fCabDip, fCabPres, fCabLp1, fCabLp2, kNumCab };

    struct Chan
    {
        State eq[kNumEq], cab[kNumCab];
        float u1 = 0.0f, f1 = 0.0f;      // the preamp's anti-derivative memory (f1 = 0: not yet at rest)
        float dcx = 0.0f, dcy = 0.0f;
    };

    float rnd()
    {
        rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
        return (float)(rng_ >> 8) * (1.0f / 16777216.0f);
    }

    static Coef slope(const Coef& a, const Coef& b)
    {
        const float k = 1.0f / (float)kCtrl;
        return { (b.a1 - a.a1) * k, (b.a2 - a.a2) * k, (b.a3 - a.a3) * k, (b.m0 - a.m0) * k, (b.m1 - a.m1) * k, (b.m2 - a.m2) * k };
    }

    static float clamp01(float v) { return v > 0.0f ? (v < 1.0f ? v : 1.0f) : 0.0f; }

    void control(const Settings& s, int offset)
    {
        const double dt = kCtrl / fs_;
        const bool bent = s.bend;
        const int circ = s.circuit < 0 ? 0 : (s.circuit > 2 ? 2 : s.circuit);

        // ---- smoothed controls ---------------------------------------------------------------------------------
        float tg[sNum];
        for (int i = 0; i < cNum; ++i) tg[i] = kCircuit[circ][i];
        const float bark = clamp01(s.bark);
        tg[sBassK] = clamp01(s.bass) * 2.0f - 1.0f;
        tg[sTrebK] = clamp01(s.treble) * 2.0f - 1.0f;
        tg[sMids] = std::max(-1.0f, std::min(1.0f, s.mids)) * 7.0f;
        tg[sSpark] = clamp01(s.sparkle);
        tg[sCab] = clamp01(s.cabinet);
        tg[sOut] = s.volume * s.level;
        tg[sMix] = clamp01(s.mix);
        tg[sDepth] = s.vibrato ? clamp01(s.intensity) : 0.0f;
        tg[sWidth] = clamp01(s.width);
        tg[sNoise] = clamp01(s.noise);
        tg[sShape] = clamp01(s.shape);
        // BARK: how hard the preamp is driven
        tg[sGain] *= 0.30f + 7.0f * bark * bark;
        if (bent && s.starve > 0.0f) { tg[sBias] += 0.9f * s.starve; tg[sGain] *= 1.0f + 2.0f * s.starve; }
        for (int i = 0; i < sNum; ++i)
        {
            const float prev = first_ ? tg[i] : smEnd_[i];
            smEnd_[i] = first_ ? tg[i] : prev + (tg[i] - prev) * smooth_;
            if (std::fabs(smEnd_[i] - tg[i]) < 1e-5f * (1.0f + std::fabs(tg[i]))) smEnd_[i] = tg[i];
            sm_[i] = prev;
            dsm_[i] = (smEnd_[i] - prev) / (float)kCtrl;
        }

        // ---- filters: redesigned only when something they depend on moved ------------------------------------
        const float cs = bent && s.caps == 1 ? 3.0f : (bent && s.caps == 2 ? 0.34f : 1.0f);
        const float key[9] = { smEnd_[sHp] * cs, smEnd_[sLp] * (bent && s.caps == 2 ? 0.45f : 1.0f), smEnd_[sBassHz] * cs,
                               smEnd_[sBassDb] * smEnd_[sBassK], smEnd_[sTrebHz] * cs, smEnd_[sTrebDb] * smEnd_[sTrebK],
                               smEnd_[sTopDb], smEnd_[sMids], smEnd_[sSpark] };
        bool moved = first_;
        for (int i = 0; i < 9; ++i) if (key[i] != eqKey_[i]) { moved = true; eqKey_[i] = key[i]; }
        if (moved)
        {
            Coef was[kNumEq];
            for (int i = 0; i < kNumEq; ++i) was[i] = eq_[i];
            eq_[fHp] = design(kHigh, fs_, key[0], 0.707, 0.0);
            eq_[fLp] = design(kLow, fs_, key[1], 0.62, 0.0);
            eq_[fBass] = design(kLowShelf, fs_, key[2], 0.62, key[3]);
            eq_[fTreb] = design(kHighShelf, fs_, key[4], 0.62, key[5]);
            eq_[fTop] = design(kHighShelf, fs_, 5200.0, 0.62, key[6]);
            eq_[fMids] = design(kBell, fs_, 700.0 * cs, 0.7, key[7]);
            eq_[fBell] = design(kBell, fs_, 2900.0 * cs, 0.9, 6.5 * key[8]);
            eq_[fAir] = design(kHighShelf, fs_, 6200.0 * cs, 0.707, 7.0 * key[8]);
            // from the old filter to the new one over the next kCtrl samples
            for (int i = 0; i < kNumEq; ++i)
            {
                if (first_) { eqNow_[i] = eq_[i]; was[i] = eq_[i]; }
                eqStep_[i] = slope(eqNow_[i], eq_[i]);
            }
            gliding_ = true;
        }
        else if (gliding_)
        {
            for (int i = 0; i < kNumEq; ++i) { eqNow_[i] = eq_[i]; eqStep_[i] = Coef{ 0, 0, 0, 0, 0, 0 }; }
            gliding_ = false;
        }
        if (first_)
        {
            cab_[fCabHp] = design(kHigh, fs_, 72.0, 0.8, 0.0);
            cab_[fCabBump] = design(kBell, fs_, 112.0, 1.1, 3.5);
            cab_[fCabDip] = design(kBell, fs_, 460.0, 0.9, -3.0);
            cab_[fCabPres] = design(kBell, fs_, 2300.0, 1.1, 4.0);
            cab_[fCabLp1] = design(kLow, fs_, 5200.0, 0.54, 0.0);
            cab_[fCabLp2] = design(kLow, fs_, 5600.0, 1.2, 0.0);
        }

        // ---- the LFO -----------------------------------------------------------------------------------------
        if (s.key)
        {
            const float p = peak_;
            fast_ += (p - fast_) * (p > fast_ ? 0.8f : (float)(1.0 - std::exp(-dt / 0.03)));
            if (hold_ > 0) --hold_;
            else if (fast_ > 2.0f * slow_ + 0.03f)
            {
                offset_ += phase_;                            // the movement starts again from the top of its wave
                offset_ -= std::floor(offset_);
                phase_ = 0.0;
                hold_ = (int)(0.12 / dt);
            }
            slow_ += (p - slow_) * (float)(1.0 - std::exp(-dt / 0.15));
        }
        else { offset_ = 0.0; fast_ = slow_ = 0.0f; hold_ = 0; }
        peak_ = 0.0f;

        double hz = std::min(40.0, std::max(0.05, (double)s.speedHz));
        if (bent && s.audioLamp > 0.0f) hz *= 1.0 + 3.0 * s.audioLamp * std::min(1.0, (double)env_ * 4.0);
        if (s.sync)
        {
            const double bpm = s.bpm > 20.0 && s.bpm < 999.0 ? s.bpm : 120.0;
            hz = bpm / 60.0 / s.divQuarters;
            if (s.playing)
            {
                const double q = (s.ppq + offset * bpm / (60.0 * fs_)) / s.divQuarters - offset_;
                phase_ = q - std::floor(q);                    // locked to the song position
            }
            else phase_ += hz * dt;
        }
        else phase_ += hz * dt;
        phase_ -= std::floor(phase_);
        curHz_ = hz;

        // ---- BENT sources --------------------------------------------------------------------------------------
        if (bent && s.loose > 0.0f)
        {
            if (--flickLeft_ <= 0) { flickTarget_ = rnd() < 0.5f ? rnd() : 0.0; flickLeft_ = 60 + (int)(rnd() * 500.0f); }
            flick_ += (flickTarget_ - flick_) * 0.4;
        }
        else flick_ = 0.0;
        double hum = 0.0;
        if (bent && s.mains > 0.0f)
        {
            mainsPh_ += 100.0 * dt; mainsPh_ -= std::floor(mainsPh_);
            hum = std::sin(2.0 * kPi * mainsPh_) * s.mains;
        }

        // ---- the wave, the two lamps and cells -----------------------------------------------------------------
        const double shape = smEnd_[sShape];
        double w = std::cos(2.0 * kPi * phase_);
        if (circ == 2) w = std::tanh(3.5 * w) / std::tanh(3.5);       // the first version was square-ish to begin with
        if (shape > 0.0005)
        {
            const double k = 1.0 + 7.0 * shape;
            w = std::tanh(k * w) / std::tanh(k) * shape + w * (1.0 - shape);
        }
        if (bent && s.hop > 0.0f)                                     // a second, faster wave: the light bounces
            w = w * (1.0 - 0.7 * s.hop) + 0.9 * s.hop * std::cos(2.0 * kPi * 3.0 * phase_);
        double shade[2];
        for (int side = 0; side < 2; ++side)
        {
            const double sw = side ? -w : w;
            Lamp& l = lamp_[side];
            if (circ == 2)
            {
                if (side == 0)
                {
                    monoL_ += (0.5 + 0.5 * w - monoL_) * (1.0 - std::exp(-dt / 0.003));     // slewed: no click
                    l.temp = l.cell = monoL_;
                    shade[0] = monoL_;
                }
                else { l = lamp_[0]; shade[1] = shade[0]; }
            }
            else
            {
                double p = circ == 0 ? 0.5 + 0.5 * sw : std::max(0.0, sw);
                if (bent) p *= (1.0 - 0.9 * s.loose * flick_ * (side ? 0.3 : 1.0)) * (1.0 - 0.35 * s.starve);
                const double* t = kTimes[circ];
                l.temp += (p - l.temp) * (1.0 - std::exp(-dt / (p > l.temp ? t[0] : t[1])));
                double light = l.temp;
                if (bent) light = std::max(0.0, light * (1.0 + 0.9 * hum));
                double on = t[2], off = t[3];
                if (bent && side == 1 && s.stuck > 0.0f) { on *= 1.0 + 30.0 * s.stuck; off *= 1.0 + 40.0 * s.stuck; }
                l.cell += (light - l.cell) * (1.0 - std::exp(-dt / (light > l.cell ? on : off)));
                const double G = std::pow(std::max(0.0, std::min(1.5, l.cell)), kCellGamma);
                shade[side] = G * (1.0 + kShadeK) / (G + kShadeK);
            }
        }

        // ---- gains, level-steadied ------------------------------------------------------------------------------
        if (circ == 0)
        {
            const double common = kBalance * 0.5 * (shade[0] + shade[1] - 1.0);
            for (double& v : shade) v = std::max(0.0, std::min(1.0, v - common));
        }
        const double depth = smEnd_[sDepth], I = kMaxDepth * depth * (2.0 - depth);
        double make;
        if (circ == 1) make = std::pow(1.0 / (1.0 - 0.64 * I + 0.25 * I * I), 0.35);       // the dip stays, gently
        else if (circ == 2) make = 1.0 / std::sqrt(1.0 - I + 0.47 * I * I);
        else make = 1.0 / std::sqrt((1.0 - 0.58 * I) * (1.0 - 0.58 * I) + 0.07 * I * I);
        const double gl = (1.0 - I * shade[0]) * make;
        double gr = (1.0 - I * shade[1]) * make;
        gr = gl + (gr - gl) * smEnd_[sWidth];
        // a short glide (4 ms), so switching the circuit never steps the level
        const double aim[2] = { gl, gr };
        float want[2];
        for (int c = 0; c < 2; ++c)
        {
            if (first_) soft_[c] = aim[c];
            soft_[c] += (aim[c] - soft_[c]) * (1.0 - std::exp(-dt / 0.004));
            want[c] = (float)soft_[c];
        }
        for (int c = 0; c < 2; ++c)
        {
            if (first_) gain_[c] = want[c];
            dGain_[c] = (want[c] - gain_[c]) / (float)kCtrl;
        }
        first_ = false;
    }

    void run(const Settings& s, const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const bool bent = s.bend;
        const float engTarget = s.engage ? 1.0f : 0.0f;
        for (int j = 0; j < n; ++j)
        {
            float v[sNum];
            for (int i = 0; i < sNum; ++i) { v[i] = sm_[i]; sm_[i] += dsm_[i]; }
            if (engGain_ < engTarget) engGain_ = std::min(engTarget, engGain_ + engStep_);
            else if (engGain_ > engTarget) engGain_ = std::max(engTarget, engGain_ - engStep_);
            const float in[2] = { inL[j], inR[j] };
            float out[2];
            const float b = v[sBias];
            const float root = std::sqrt(1.0f + b * b);
            const float sb = b / root;
            const float g = v[sGain];
            const float unity = root * root * root / g;                       // 1 / (g * s'(b))
            const float make = 1.0f + 0.04f * g * g / (1.0f + 0.03f * g * g);  // a little make-up: the knee takes loud notes down
            const float noise = v[sNoise] * v[sNoise];
            humPh_ += (float)(120.0 / fs_); if (humPh_ >= 1.0f) humPh_ -= 1.0f;
            for (int i = 0; i < kNumEq; ++i)
            {
                Coef& c_ = eqNow_[i]; const Coef& d_ = eqStep_[i];
                c_.a1 += d_.a1; c_.a2 += d_.a2; c_.a3 += d_.a3; c_.m0 += d_.m0; c_.m1 += d_.m1; c_.m2 += d_.m2;
            }
            for (int c = 0; c < 2; ++c)
            {
                Chan& st = ch_[c];
                float x = in[c];
                if (!(x > -32.0f && x < 32.0f)) x = 0.0f;                     // NaN / runaway guard
                // preamp: first-order antiderivative anti-aliasing of u/sqrt(1+u^2), F = sqrt(1+u^2)
                const float u = x * g + b;
                const float f = std::sqrt(1.0f + u * u);
                if (st.f1 <= 0.0f) { st.u1 = b; st.f1 = root; }
                const float y = (u + st.u1) / (f + st.f1) - sb;
                st.u1 = u; st.f1 = f;
                const float raw = y * unity * make;
                st.dcy = raw - st.dcx + 0.999f * st.dcy;                      // about 7 Hz
                st.dcx = raw;
                float w = st.dcy;
                for (int i = 0; i < kNumEq; ++i) w = st.eq[i].run(eqNow_[i], w);
                w *= gain_[c];
                float cb = w;
                for (int i = 0; i < kNumCab; ++i) cb = st.cab[i].run(cab_[i], cb);
                w += (cb * 0.98f - w) * v[sCab];
                w *= v[sOut];
                if (noise > 0.0f)
                {
                    hiss_[c] += 0.55f * ((rnd() - 0.5f) - hiss_[c]);
                    const float t = humPh_ * 2.0f - 1.0f;
                    const float humw = 4.0f * t * (1.0f - std::fabs(t));
                    w += noise * (0.012f * hiss_[c] + 0.0025f * humw);
                }
                float wet = x + (w - x) * v[sMix];
                // nothing leaves above -1.4 dBFS
                const float a = std::fabs(wet);
                if (a > 0.72f) wet = std::copysign(0.72f + 0.14f * (a - 0.72f) / (a - 0.72f + 0.14f), wet);
                out[c] = engGain_ <= 0.0f ? in[c] : x + (wet - x) * engGain_;
            }
            gain_[0] += dGain_[0]; gain_[1] += dGain_[1];
            const float m = std::max(std::fabs(in[0]), std::fabs(in[1]));
            if (m == m && m < 8.0f)
            {
                peak_ = std::max(peak_, m);
                if (bent) env_ += (m - env_) * (m > env_ ? 0.002f : 0.0002f);
            }
            outL[j] = out[0];
            outR[j] = out[1];
        }
    }

    double fs_ = 48000.0, phase_ = 0.0, offset_ = 0.0, curHz_ = 1.0, mainsPh_ = 0.0, flick_ = 0.0, flickTarget_ = 0.0, monoL_ = 0.0;
    double soft_[2] = { 1, 1 };
    int flickLeft_ = 0, count_ = 0, hold_ = 0;
    bool first_ = true;
    uint32_t rng_ = 0x2468ace1u;
    Lamp lamp_[2];
    Chan ch_[2];
    Coef eq_[kNumEq], cab_[kNumCab], eqNow_[kNumEq], eqStep_[kNumEq];
    bool gliding_ = false;
    float eqKey_[9] = {};
    float sm_[sNum] = {}, dsm_[sNum] = {}, smEnd_[sNum] = {};
    float gain_[2] = { 1, 1 }, dGain_[2] = {}, hiss_[2] = {}, humPh_ = 0.0f;
    float env_ = 0.0f, fast_ = 0.0f, slow_ = 0.0f, peak_ = 0.0f;
    float smooth_ = 0.1f, engStep_ = 0.003f, engGain_ = -1.0f;
};

}  // namespace trunkz
