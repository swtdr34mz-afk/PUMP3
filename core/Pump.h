/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
/* PUMP3's engine, without JUCE: it hears the kick (a MIDI note, the kick's audio, or a step pattern on the beat),
 * and for every device (a "lane") draws a volume or filter curve and sends it as MIDI CC - so the whole hardware rig
 * pumps with the kick, without a compressor.
 *
 * Time is counted in samples from the start (int64, "absolute"). The processor calls, per block:
 *     beginBlock(n, transport)  ->  hit(offset, velocity) for each kick heard in it  ->  run(events)
 * and gets the block's CC messages, each with its lane and its sample offset.
 *
 * Timing per lane, in ms: + plays the curve later than the kick, - earlier (a slow synth gets its CC ahead of the
 * kick, so its dip lands with it). Early needs to know the kick before it comes: on GRID it always does; on MIDI and
 * AUDIO, PREDICT learns where the kicks fall in the bar (one bar is enough, the beat comes from the DAW or MIDI clock)
 * and starts those lanes early. A kick nobody predicted starts them at once. */
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace pump
{
constexpr int kLanes = 8;
constexpr int kSteps = 16;
constexpr float kMaxEarlyMs = 50.0f;     /* the most a lane can play before the kick */
constexpr float kMaxLateMs = 100.0f;
constexpr float kMatchMs = 70.0f;        /* a kick this close to a predicted one is that one */

enum Source { SRC_MIDI, SRC_AUDIO, SRC_GRID, kSources };
enum Target { TG_VOLUME, TG_EXPRESSION, TG_CUTOFF, TG_CC, kTargets };
enum Shape { SH_PUMP, SH_SMOOTH, SH_LINEAR, SH_GATE, SH_BOUNCE, kShapes };
enum Mode { MD_DUCK, MD_LIFT };
enum Rate { RATE_FAST, RATE_DIN };

const char *sourceName(int s);
const char *targetName(int t);
const char *shapeName(int s);
int targetCC(int target, int custom);

/* the release in beats when it follows the tempo: 1/64 ... 1 bar */
constexpr int kNotes = 12;
const char *noteName(int i);
double noteBeats(int i);
/* a release knob's position (0..1): ms (10..1500, skewed) or one of the note lengths */
double releaseMs(float pos);
int releaseNote(float pos);

struct Lane {
    bool on = true;
    int target = TG_VOLUME, cc = 1;
    int channel = 1;              /* 1..16 */
    int port = 0;                 /* 0: through the DAW; 1..: a direct hardware port (the processor's) */
    int rest = 100;               /* the value between kicks (0..127) */
    float depth = 0.6f;           /* 0..1 */
    int mode = MD_DUCK;
    int shape = SH_PUMP;
    float tension = 0.0f;         /* -1..1: + stays down longer, - comes back sooner */
    float attackMs = 2.0f, holdMs = 0.0f;
    bool sync = true;
    float release = 0.5f;         /* the knob (see releaseMs / releaseNote) */
    float timingMs = 0.0f;
    float velo = 0.3f;            /* how much a softer kick dips less */
    int ccNumber() const { return targetCC(target, cc); }
};

struct Kick {
    int source = SRC_MIDI;
    int note = -1;                /* -1: any note */
    int channel = 0;              /* 0: any channel */
    float thresholdDb = -24.0f;
    float focusHz = 150.0f;
    bool predict = true;
    std::array<bool, kSteps> grid{{true, false, false, false, true, false, false, false, true, false, false, false, true, false, false, false}};
};

/* the curve: how far down (or up) a lane is, t ms after its kick; peak: the kick's strength (velocity) */
float shapeAt(int shape, float tension, float x);   /* x 0..1 through the release -> 1..0 (BOUNCE below 0 at the end) */
float amountAt(const Lane &l, double t, double relMs, float a0, float peak);
/* a lane's value (0..127, float) for an amount (master: the AMOUNT knob 0..1) */
float valueFor(const Lane &l, float amount, float master);

/* the kick's audio: a low-pass on the kick's band, an envelope, a threshold with hysteresis */
class Detector
{
public:
    void prepare(double sampleRate);
    void set(float thresholdDb, float focusHz);
    /* finds the kicks in n samples; their offsets into offs (at most max); returns how many */
    int process(const float *mono, int n, int *offs, int max);
    float levelDb() const { return level; }   /* the envelope's peak in the last block */
    void reset();

private:
    double sr = 48000.0;
    float thr = 0.063f, rearm = 0.03f, focus = 150.0f;
    float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float env = 0.0f, att = 0.0f, rel = 0.0f, level = -90.0f;
    bool armed = true;
    int64_t since = 1 << 30;
    int minGap = 2400, comp = 48;
    void coeffs();
};

/* MIDI clock in (24 ticks a beat): the tempo and where in the bar it is */
class Clock
{
public:
    void prepare(double sampleRate) { sr = sampleRate; }
    void tick(int64_t at);
    void start(int64_t at);
    void cont(int64_t at) { running = true, lastTick = at; }
    void stop() { running = false; }
    void songPosition(int sixteenths) { ticks = (int64_t)sixteenths * 6; }
    /* running and ticking (a tick in the last half second) */
    bool live(int64_t now) const;
    double bpm() const { return tempo; }
    double ppqAt(int64_t at) const;

private:
    double sr = 48000.0, tempo = 120.0, spt = 1000.0;   /* samples per tick */
    int64_t ticks = 0, lastTick = -1;
    bool running = false;
    std::array<double, 24> gaps{};
    int ng = 0, gi = 0;
};

struct Transport {
    bool beat = false;            /* the beat is known: the DAW plays, MIDI clock runs, or the own clock runs */
    double ppq = 0.0;             /* the beat at the block's first sample */
    double bpm = 120.0;
};

struct Event {
    int lane;
    int offset;                   /* in the block */
    int channel, cc, value;
};

class Engine
{
public:
    std::array<Lane, kLanes> lanes;
    Kick kick;
    float master = 1.0f;
    bool bypass = false;
    int rate = RATE_FAST;

    void prepare(double sampleRate);
    void reset();                 /* everything back at rest, the CCs sent again */
    void beginBlock(int numSamples, const Transport &t);
    /* a kick heard (MIDI or AUDIO) at offset in this block */
    void hit(int offset, float velocity);
    /* the block's CC messages (appended) */
    void run(std::vector<Event> &out);
    /* a CC the device sent back (KNOB FOLLOW): its knob moved -> the lane's rest; -1 if not (or our own echo) */
    int follow(int channel, int cc, int value);

    /* for the display */
    std::array<float, kLanes> now{};        /* each lane's value now (0..127) */
    int64_t clock() const { return t0; }
    double sampleRate() const { return sr; }
    int predictedSteps() const;             /* (bit mask of the 16 steps PREDICT expects a kick on) */
    int kicksSeen = 0;

private:
    struct Fire {
        int64_t at;
        float vel;
    };
    struct State {
        std::vector<Fire> queue;            /* (sorted) */
        int64_t trig = -1;                  /* the running curve's start */
        float a0 = 0.0f, peak = 1.0f;
        int64_t nextEval = 0;
        int sent = -1;
        std::array<int64_t, 4> predicted{{-1, -1, -1, -1}};   /* kicks this lane was started early for */
        int pi = 0;
        std::array<int, 6> echoV{};
        std::array<int64_t, 6> echoAt{};
        int ei = 0;
        bool wasOn = false;
        int lastCC = -1, lastCh = -1;
    };
    double sr = 48000.0;
    int64_t t0 = 0;                         /* the block's first sample */
    int n = 0;
    Transport tr;
    double lastPpq = -1e9;
    int64_t nextStep = INT64_MIN;           /* the next 16th to schedule (GRID, PREDICT) */
    std::array<int64_t, kSteps> lastHit{};  /* the 16th each step last had a real kick on */
    std::array<State, kLanes> st;
    std::vector<std::pair<int, float>> kicks;   /* (offset, velocity) this block */
    std::vector<int64_t> gridPending;           /* (GRID steps scheduled ahead, for the KICK lamp) */
    float lastVel = 1.0f;                       /* (the last real kick's strength: PREDICT uses it) */

    double msToS(double ms) const { return ms * sr * 0.001; }
    double samplesPerBeat() const { return sr * 60.0 / (tr.bpm > 1.0 ? tr.bpm : 120.0); }
    double relMs(const Lane &l) const;
    float amount(int i, int64_t at) const;
    void push(int i, int64_t at, float vel);
    void trigger(int i, int64_t at, float vel);
    void schedule();
};
} // namespace pump
