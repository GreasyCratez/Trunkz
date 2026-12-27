// trunkz_params.h - Trunkz's parameter list.
//
// SPDX-License-Identifier: MIT
//
// PARAMETER ORDER IS FROZEN once released (saved projects, the skin and Q-Links depend on it). Only ever append.
// Order: 0 = Level (ours, harmless), the control plate in panel order (TREBLE / BASS, SPEED / INTENSITY, VOLUME,
// VIBRATO), Engage (the power switch), CIRCUIT, then our deck controls, then the eight BENT parameters.

#pragma once

namespace trkp {

enum P
{
    kLevel,                                                        // 0: output trim, dB
    kTreble, kBass, kSpeed, kIntensity, kVolume, kVibrato,         // the control plate
    kEngage, kCircuit,
    kBark, kMids, kSparkle, kWidth, kShape, kCabinet, kSync, kDivision, kKey, kNoise, kMix,   // ours
    kBHop, kBStuck, kBLoose, kBAudio, kBMains, kBStarve, kBCaps, kBend,                        // BENT
    kNumParams
};

constexpr int kNumDivs = 10;
constexpr const char* kDivName[kNumDivs] = { "2/1", "1/1", "1/2", "1/4D", "1/4", "1/4T", "1/8D", "1/8", "1/8T", "1/16" };
constexpr double kDivQuarters[kNumDivs] = { 8.0, 4.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.25 };

}  // namespace trkp
