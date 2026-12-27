// Trunkz.cpp - the preamp of a suitcase electric piano, with its stereo "vibrato", for standalone MPCs.
//
// SPDX-License-Identifier: MIT
//
// The DSP (and the signal-flow picture) lives in src/trunkz_engine.h, the parameter list in src/trunkz_params.h.
// This file only maps parameters and the MPC's transport to the engine.
//
// Threads: no worker threads, no host calls of our own (the one exception is gc_preset_report.h's short report
// after a preset pick). prepare() / reset() may come from the UI thread, so they only leave a note.
// The two lamps on the page stand still (they show that VIBRATO is on): nothing is sent to the host to move them.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "trunkz_engine.h"
#include "trunkz_params.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

using namespace trkp;

class Trunkz : public mpc::Plugin
{
public:
    Trunkz() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        auto knob = [&](const char* id, const char* name, float def) {
            addParam(floatParam(id, name, 0.0f, 100.0f, def, "", 1));
        };
        addParam(floatParam("level", "Level", -24.0f, 12.0f, 0.0f, "", 1));
        // the control plate
        knob("treble", "Treble", 50.0f);
        knob("bass", "Bass", 50.0f);
        knob("speed", "Speed", 58.0f);
        knob("intensity", "Intensity", 60.0f);
        knob("volume", "Volume", 70.0f);
        addParam(boolParam("vibrato", "Vibrato", true));
        addParam(boolParam("engage", "Engage", true));
        addParam(choiceParam("circuit", "Circuit", { "Lamp", "Slide", "Mono" }, 0));
        // ours
        knob("bark", "Bark", 25.0f);
        addParam(floatParam("mids", "Mids", -100.0f, 100.0f, 0.0f, "", 0));
        knob("sparkle", "Sparkle", 0.0f);
        knob("width", "Width", 100.0f);
        knob("shape", "Shape", 0.0f);
        knob("cabinet", "Cabinet", 0.0f);
        addParam(boolParam("sync", "Sync", false));
        addParam(choiceParam("division", "Division", std::vector<std::string>(kDivName, kDivName + kNumDivs), 4));
        addParam(boolParam("key", "Key", false));
        knob("noise", "Noise", 0.0f);
        knob("mix", "Mix", 100.0f);
        // BENT: every one is inert while Bend is down
        knob("b_hop", "Hop", 0.0f);
        knob("b_stuck", "Stuck Cell", 0.0f);
        knob("b_loose", "Loose Bulb", 0.0f);
        knob("b_audio", "Audio Lamp", 0.0f);
        knob("b_mains", "Mains", 0.0f);
        knob("b_starve", "Starve", 0.0f);
        addParam(choiceParam("b_caps", "Caps", { "STOCK", "TINY", "HUGE" }, 0));
        addParam(boolParam("b_bend", "Bend", false));
        if (numParams() != kNumParams) mpc::log("Trunkz: parameter count mismatch");
        addPrograms();
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        pendingFs_.store(sampleRate > 1000.0 ? sampleRate : 48000.0, std::memory_order_release);
    }

    void reset() override { resetPending_.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override
    {
        mpc::ScopedDenormalsOff noDenormals;
        const double newFs = pendingFs_.exchange(0.0, std::memory_order_acq_rel);
        if (newFs > 0.0) { engine_.prepare(newFs); resetPending_.store(false); ready_ = true; }
        if (!ready_) { engine_.prepare(ctx.sampleRate); ready_ = true; }
        if (resetPending_.exchange(false, std::memory_order_acq_rel)) engine_.reset();

        trunkz::Settings s;
        s.treble = get(kTreble) * 0.01f;
        s.bass = get(kBass) * 0.01f;
        s.speedHz = speedHz(get(kSpeed));
        s.intensity = get(kIntensity) * 0.01f;
        s.volume = volumeGain(get(kVolume));
        s.level = std::pow(10.0f, get(kLevel) * 0.05f);        // once per block
        s.vibrato = getBool(kVibrato);
        s.engage = getBool(kEngage);
        s.circuit = getInt(kCircuit);
        s.bark = get(kBark) * 0.01f;
        s.mids = get(kMids) * 0.01f;
        s.sparkle = get(kSparkle) * 0.01f;
        s.width = get(kWidth) * 0.01f;
        s.shape = get(kShape) * 0.01f;
        s.cabinet = get(kCabinet) * 0.01f;
        s.sync = getBool(kSync);
        const int d = getInt(kDivision);
        s.divQuarters = kDivQuarters[d < 0 ? 0 : (d >= kNumDivs ? kNumDivs - 1 : d)];
        const mpc::Transport& t = ctx.transport;
        if (t.valid && t.tempoValid) s.bpm = t.bpm;
        s.playing = t.valid && t.playing && t.ppqValid;
        s.ppq = t.ppqPos;
        s.key = getBool(kKey);
        s.noise = get(kNoise) * 0.01f;
        s.mix = get(kMix) * 0.01f;
        s.bend = getBool(kBend);
        s.hop = get(kBHop) * 0.01f;
        s.stuck = get(kBStuck) * 0.01f;
        s.loose = get(kBLoose) * 0.01f;
        s.audioLamp = get(kBAudio) * 0.01f;
        s.mains = get(kBMains) * 0.01f;
        s.starve = get(kBStarve) * 0.01f;
        s.caps = getInt(kBCaps);

        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        engine_.process(s, inL, inR, outL, outR, ctx.numFrames);
    }

    static float speedHz(float v) { return std::pow(12.0f, v * 0.01f); }                   // 1 .. 12 Hz
    static float volumeGain(float v) { return (v / 70.0f) * (v / 70.0f); }                 // 70 = unity
    static float toneDb(float v, float maxDb) { return (v * 0.02f - 1.0f) * maxDb; }

    bool formatValue(int index, float v, std::string& out) override
    {
        char buf[32];
        const int iv = (int)std::lround(v);
        switch (index)
        {
            case kLevel: std::snprintf(buf, sizeof buf, "%+.1f dB", (double)v); break;
            case kSpeed: std::snprintf(buf, sizeof buf, "%.2f Hz", (double)speedHz(v)); break;
            case kTreble: case kBass: case kIntensity: case kVolume: std::snprintf(buf, sizeof buf, "%.1f", (double)v * 0.1); break;
            case kBark: case kSparkle: case kWidth: case kCabinet: case kMix: std::snprintf(buf, sizeof buf, "%d %%", iv); break;
            case kMids: std::snprintf(buf, sizeof buf, "%+.1f dB", (double)v * 0.07); break;
            case kShape:
                if (iv <= 0) { out = "Round"; return true; }
                if (iv >= 100) { out = "Square"; return true; }
                std::snprintf(buf, sizeof buf, "%d %%", iv); break;
            case kNoise: case kBHop: case kBStuck: case kBLoose: case kBAudio: case kBMains: case kBStarve:
                if (iv <= 0) { out = "Off"; return true; }
                std::snprintf(buf, sizeof buf, "%d %%", iv); break;
            default: return false;
        }
        out = buf;
        return true;
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Trunkz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('T', 'r', 'k', 'z');   // == "uid" in plugin.json
        i.version = 1000;
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.wantsMidi = false;
        i.tailSamples = 0;
        return i;
    }

    void addPrograms()
    {
        std::vector<float> def((size_t)numParams());
        for (int i = 0; i < numParams(); ++i) def[(size_t)i] = param(i).def;
        struct KV { int p; float v; };
        auto prog = [&](const char* name, std::initializer_list<KV> kv) {
            std::vector<float> v = def;
            for (const KV& x : kv) v[(size_t)x.p] = x.v;
            addProgram(name, v);
        };
        prog("Init", {});
        prog("Late Night Ballad", { { kSpeed, 46 }, { kIntensity, 55 }, { kTreble, 38 }, { kBass, 62 }, { kBark, 15 } });
        prog("Seventies Soul", { { kSpeed, 62 }, { kIntensity, 75 }, { kBark, 40 }, { kBass, 58 }, { kTreble, 58 }, { kCabinet, 70 } });
        prog("Fusion Bark", { { kSpeed, 55 }, { kIntensity, 45 }, { kBark, 75 }, { kMids, 40 }, { kTreble, 60 }, { kLevel, -3 } });
        prog("Glass Eighties", { { kCircuit, 1 }, { kSparkle, 80 }, { kBark, 12 }, { kBass, 56 }, { kSpeed, 40 }, { kIntensity, 45 } });
        prog("Hard Panned Slide", { { kCircuit, 1 }, { kSpeed, 68 }, { kIntensity, 100 }, { kShape, 35 }, { kTreble, 58 } });
        prog("Mono Sixties", { { kCircuit, 2 }, { kSpeed, 70 }, { kIntensity, 75 }, { kBark, 35 }, { kCabinet, 100 } });
        prog("Pad Carousel", { { kSpeed, 18 }, { kIntensity, 90 }, { kBark, 10 }, { kTreble, 45 }, { kSparkle, 25 } });
        prog("Synced Quarters", { { kSync, 1 }, { kDivision, 4 }, { kIntensity, 80 }, { kShape, 20 } });
        prog("Drum Chopper", { { kSync, 1 }, { kDivision, 7 }, { kIntensity, 90 }, { kShape, 90 }, { kBark, 45 }, { kMids, -30 }, { kBass, 65 } });
        prog("Every Hit Starts Left", { { kKey, 1 }, { kSpeed, 52 }, { kIntensity, 85 }, { kBark, 30 } });
        prog("Amp Room Guitar", { { kBark, 55 }, { kCabinet, 100 }, { kSpeed, 66 }, { kIntensity, 50 }, { kMids, 25 }, { kWidth, 60 }, { kLevel, -1.5f } });
        prog("Just The Preamp", { { kVibrato, 0 }, { kBark, 35 }, { kBass, 60 }, { kTreble, 62 }, { kSparkle, 30 } });
        prog("Attic Trunk", { { kCircuit, 2 }, { kBark, 50 }, { kNoise, 45 }, { kTreble, 30 }, { kCabinet, 100 }, { kSpeed, 40 }, { kIntensity, 55 }, { kLevel, -1.5f } });
        prog("Bent: Kangaroo Hop", { { kBend, 1 }, { kBHop, 80 }, { kSpeed, 42 }, { kIntensity, 90 } });
        prog("Bent: Loose Bulb", { { kBend, 1 }, { kBLoose, 80 }, { kBMains, 30 }, { kSpeed, 50 }, { kIntensity, 80 } });
        prog("Bent: Stuck Side", { { kBend, 1 }, { kBStuck, 85 }, { kBAudio, 60 }, { kSpeed, 55 }, { kIntensity, 95 }, { kLevel, 2 } });
        prog("Bent: Flat Battery", { { kBend, 1 }, { kBStarve, 85 }, { kBCaps, 2 }, { kBMains, 35 }, { kBark, 45 }, { kLevel, -6 } });
        prog("Porch Shimmer", { { kSpeed, 35 }, { kIntensity, 40 }, { kSparkle, 55 }, { kTreble, 58 }, { kWidth, 70 } });
        prog("Deep Night Pulse", { { kSpeed, 28 }, { kIntensity, 100 }, { kShape, 55 }, { kBass, 64 }, { kTreble, 36 }, { kBark, 20 } });
        prog("Dirty Stage Grand", { { kBark, 85 }, { kIntensity, 40 }, { kSpeed, 60 }, { kCabinet, 80 }, { kMids, 20 }, { kLevel, -4 } });
    }

    trunkz::Engine engine_;
    std::atomic<double> pendingFs_{ 0.0 };
    std::atomic<bool> resetPending_{ false };
    bool ready_ = false;
};

GC_PLUGIN_ENTRY(Trunkz)
