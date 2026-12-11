// Vibe FX - drive, chorus, hall reverb and tape delay in one insert slot.
//
//     IN -> DRIVE -> CHORUS -> (dry) ------------------+
//                               +-> REVERB x send ----+
//                               +-> DELAY  x send ----+--> OUT
//
// Drive and chorus are a series front-end. Reverb and delay are parallel sends off the post-chorus
// signal, each with its own send level, summed back with the dry. The four DSP cores (plain C, in
// src/dsp/) run on interleaved stereo float; this file adapts them to the MPC Plugin SDK.
//
// SPDX-License-Identifier: MIT

#include "mpc_plugin.h"
#include "dsp/tempo.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

// The cores are C. Compile them into this translation unit (the SDK build only takes src/*.cpp);
// each one is self-contained, so nothing needs to be exported.
#include "dsp/sat_c.c"
#include "dsp/chorus_c.c"
#include "dsp/reverb_c.c"
#include "dsp/delay_tape_c.c"

namespace {

enum Params
{
    kDrive = 0, kChorusRate, kChorusDepth, kChorusMix,
    kReverbDecay, kReverbDamping, kReverbHipass, kReverbPredelay, kReverbSend,
    kDelayTime, kDelayFeedback, kDelayTone, kDelaySend, kDelayDiv,
    kNumParams
};

// The one-pole HP in both cores has coef = 1 - v*0.98, i.e. a cutoff that is linear in v, so the
// useful range bunches into the first 15% of the knob. Map the knob to a log frequency instead
// (25 Hz .. 2500 Hz) and invert back to the core's v.
float hpWarp(float u, float sr)
{
    if (u <= 0.001f) return 0.0f;
    const float fc = 25.0f * std::pow(100.0f, u);
    const float v = fc * 6.2831853f / (0.98f * sr);
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// Feedback knob 0..100 -> core coefficient. The tape soft-clip in the feedback has 1.5x small-signal
// gain, so the coefficient is capped at 0.66 (loop gain ~0.99, under the 0.667 self-oscillation
// threshold): long tails, but the delay always decays when the input stops.
float feedbackCurve(float percent)
{
    const float c = (percent / 100.0f) * 0.66f;
    return c < 0.0f ? 0.0f : (c > 0.66f ? 0.66f : c);
}

// beats per repeat for the Division choices: 1/16, 1/8, 1/8., 1/4, 1/4., 1/2, 1
constexpr float kDivBeats[7] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f };

constexpr int kChunk = 128;   // process in chunks of at most this many frames (scratch buffers are fixed)

} // namespace

class VibeFx : public mpc::Plugin
{
public:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Vibe FX";
        i.vendor = "nachtaktiv303";
        i.uniqueId = MPC_FOURCC('M', 't', 'F', 'x');   // == "uid" in plugin.json
        i.version = 1100;
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.tailSamples = 0;   // unknown: depends on reverb decay and delay feedback
        return i;
    }

    VibeFx() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        // Order and ids are frozen from here on; append new parameters at the end only.
        addParam(floatParam("drive",          "Drive",    0.0f, 100.0f,  0.0f, "%", 0));
        addParam(floatParam("chorusRate",     "Rate",     0.1f,   3.0f,  0.5f, "Hz", 2));
        addParam(floatParam("chorusDepth",    "Depth",    0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("chorusMix",      "Chorus",   0.0f, 100.0f,  0.0f, "%", 0));
        addParam(floatParam("reverbDecay",    "Decay",    0.0f, 100.0f, 60.0f, "%", 0));
        addParam(floatParam("reverbDamping",  "Damping",  0.0f, 100.0f, 15.0f, "%", 0));
        addParam(floatParam("reverbHipass",   "Hi-Pass",  0.0f, 100.0f, 12.0f, "%", 0));
        addParam(floatParam("reverbPredelay", "Predelay", 0.0f, 100.0f,  0.0f, "ms", 0));
        addParam(floatParam("reverbSend",     "Rev Send", 0.0f, 100.0f,  0.0f, "%", 0));
        addParam(logParam  ("delayTime",      "Time",    10.0f, 2000.0f, 300.0f, "ms", 0));
        addParam(floatParam("delayFeedback",  "Feedback", 0.0f, 100.0f, 40.0f, "%", 0));
        addParam(floatParam("delayTone",      "Tone",  -100.0f, 100.0f,  0.0f, "", 0));   // <0 dark (LP), >0 feedback HP
        addParam(floatParam("delaySend",      "Dly Send", 0.0f, 100.0f,  0.0f, "%", 0));
        addParam(choiceParam("delayDiv",      "Division", {"Free", "1/16", "1/8", "1/8.", "1/4", "1/4.", "1/2", "1"}, 3));
        if (numParams() != kNumParams) mpc::log("VibeFx: parameter count mismatch");
    }

    ~VibeFx() override { destroyCores(); }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        destroyCores();
        sr_ = (float)sampleRate;
        sat_ = sat_create(sr_);
        chorus_ = chorus_create(sr_);
        reverb_ = reverb_create((int)sampleRate);
        delay_ = delay_create((int)sampleRate);
        if (!sat_ || !chorus_ || !reverb_ || !delay_) { destroyCores(); return; }

        // reverb and delay are parallel sends: the cores output pure wet, we scale the mix here.
        reverb_set_dry(reverb_, 0.0f);
        reverb_set_wet(reverb_, 1.0f);
        delay_set_head_bump(delay_, 0.0f);   // safety: no 60 Hz feedback boost
        invalidateCache();
    }

    void reset() override
    {
        if (delay_) delay_flush(delay_);
        invalidateCache();
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];

        if (!sat_)   // allocation failed: pass the input through rather than make noise
        {
            if (outL != inL) std::memcpy(outL, inL, sizeof(float) * (size_t)ctx.numFrames);
            if (outR != inR) std::memcpy(outR, inR, sizeof(float) * (size_t)ctx.numFrames);
            return;
        }

        applyParams(ctx.transport.bpm);
        const float revSend = get(kReverbSend) * 0.01f;
        const float dlySend = get(kDelaySend) * 0.01f;

        for (int pos = 0; pos < ctx.numFrames; pos += kChunk)
        {
            const int n = ctx.numFrames - pos < kChunk ? ctx.numFrames - pos : kChunk;
            float buf[kChunk * 2], tmp[kChunk * 2], rv[kChunk * 2], dl[kChunk * 2];
            for (int i = 0; i < n; ++i) { buf[2 * i] = inL[pos + i]; buf[2 * i + 1] = inR[pos + i]; }

            sat_process(sat_, buf, n);                 // DRIVE (in place)
            chorus_process(chorus_, buf, tmp, n);      // CHORUS: buf -> tmp
            std::memcpy(buf, tmp, sizeof(float) * (size_t)n * 2);

            reverb_process(reverb_, buf, rv, n);       // parallel wet reverb
            delay_process(delay_, buf, dl, n);         // parallel wet delay

            for (int i = 0; i < n; ++i)
            {
                outL[pos + i] = buf[2 * i]     + revSend * rv[2 * i]     + dlySend * dl[2 * i];
                outR[pos + i] = buf[2 * i + 1] + revSend * rv[2 * i + 1] + dlySend * dl[2 * i + 1];
            }
        }
    }

private:
    void destroyCores()
    {
        if (sat_)    { sat_free(sat_);       sat_ = nullptr; }
        if (chorus_) { chorus_free(chorus_); chorus_ = nullptr; }
        if (reverb_) { reverb_free(reverb_); reverb_ = nullptr; }
        if (delay_)  { delay_free(delay_);   delay_ = nullptr; }
    }

    void invalidateCache() { for (float& c : cache_) c = std::nanf(""); delayMs_ = -1.0f; }

    // Push a parameter into its core only when it changed (the setters can recompute coefficients).
    bool changed(int index, float value)
    {
        if (cache_[index] == value) return false;   // NaN never compares equal, so the first call always applies
        cache_[index] = value;
        return true;
    }

    void applyParams(double bpm)
    {
        float v;
        if (changed(kDrive, v = get(kDrive) * 0.01f)) sat_set_amount(sat_, v);
        if (changed(kChorusRate, v = get(kChorusRate))) chorus_set_rate(chorus_, v);
        if (changed(kChorusDepth, v = get(kChorusDepth) * 0.01f)) chorus_set_depth(chorus_, v);
        if (changed(kChorusMix, v = get(kChorusMix) * 0.01f)) chorus_set_wet(chorus_, v);
        if (changed(kReverbDecay, v = get(kReverbDecay) * 0.01f)) reverb_set_decay(reverb_, v);
        if (changed(kReverbDamping, v = get(kReverbDamping) * 0.01f)) reverb_set_damping(reverb_, v);
        if (changed(kReverbHipass, v = get(kReverbHipass) * 0.01f)) reverb_set_hipass(reverb_, hpWarp(v, sr_));
        if (changed(kReverbPredelay, v = get(kReverbPredelay))) reverb_set_predelay(reverb_, v);
        if (changed(kDelayFeedback, v = get(kDelayFeedback))) delay_set_feedback(delay_, feedbackCurve(v));
        if (changed(kDelayTone, v = (get(kDelayTone) + 100.0f) * 0.005f))   // 0..1, 0.5 = neutral
        {
            if (v < 0.5f) { delay_set_tone(delay_, v * 2.0f); delay_set_hipass(delay_, 0.0f); }
            else          { delay_set_tone(delay_, 1.0f);     delay_set_hipass(delay_, hpWarp((v - 0.5f) * 2.0f, sr_)); }
        }

        // delay time: tempo-synced from the host BPM, or the free ms value
        const int division = getInt(kDelayDiv);   // 0 = free (the Time knob), 1..7 = tempo divisions
        float ms = division > 0
            ? mpc::dsp::beatsToSeconds(kDivBeats[division - 1], bpm) * 1000.0f
            : get(kDelayTime);
        ms = ms < 10.0f ? 10.0f : (ms > 2000.0f ? 2000.0f : ms);
        if (std::fabs(ms - delayMs_) > 0.01f) { delay_set_time_ms(delay_, ms); delayMs_ = ms; }
    }

    void* sat_ = nullptr;
    void* chorus_ = nullptr;
    FDNReverb* reverb_ = nullptr;
    Delay* delay_ = nullptr;
    float sr_ = 44100.0f;
    float cache_[kNumParams];
    float delayMs_ = -1.0f;
};

MPC_PLUGIN_ENTRY(VibeFx)
