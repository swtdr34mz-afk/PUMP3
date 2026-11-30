/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
#include "Pump.h"
#include <algorithm>
#include <climits>
#include <cmath>

namespace pump
{
namespace
{
constexpr double PI = 3.14159265358979323846;
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
const char *NOTE_NAMES[kNotes] = {"1/64", "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2", "1 BAR"};
const double NOTE_BEATS[kNotes] = {0.0625, 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75, 1.0, 2.0, 4.0};
} // namespace

const char *sourceName(int s)
{
    static const char *n[kSources] = {"MIDI", "AUDIO", "GRID"};
    return n[std::clamp(s, 0, kSources - 1)];
}
const char *targetName(int t)
{
    static const char *n[kTargets] = {"VOLUME", "EXPRESSION", "CUTOFF", "CC"};
    return n[std::clamp(t, 0, kTargets - 1)];
}
const char *shapeName(int s)
{
    static const char *n[kShapes] = {"PUMP", "SMOOTH", "LINEAR", "GATE", "BOUNCE"};
    return n[std::clamp(s, 0, kShapes - 1)];
}
int targetCC(int target, int custom)
{
    switch (target) {
    case TG_VOLUME: return 7;
    case TG_EXPRESSION: return 11;
    case TG_CUTOFF: return 74;
    default: return std::clamp(custom, 0, 127);
    }
}
const char *noteName(int i) { return NOTE_NAMES[std::clamp(i, 0, kNotes - 1)]; }
double noteBeats(int i) { return NOTE_BEATS[std::clamp(i, 0, kNotes - 1)]; }
double releaseMs(float pos) { return 10.0 * std::pow(150.0, (double)clampf(pos, 0.0f, 1.0f)); }
int releaseNote(float pos) { return std::clamp((int)std::lround(clampf(pos, 0.0f, 1.0f) * (kNotes - 1)), 0, kNotes - 1); }

/* ================================================================================== the curves === */
float shapeAt(int shape, float tension, float x)
{
    x = clampf(x, 0.0f, 1.0f);
    /* the tension bends time: + stays down longer before it comes back, - lets go sooner */
    const float k = std::exp2(clampf(tension, -1.0f, 1.0f) * 1.6f);
    const float w = std::pow(x, k);
    switch (shape) {
    case SH_SMOOTH: return 0.5f + 0.5f * (float)std::cos(PI * w);                  /* a breath: slow out, slow back */
    case SH_LINEAR: return 1.0f - w;
    case SH_GATE: return w < 0.9f ? 1.0f : (1.0f - w) / 0.1f;                       /* down, held, back at once */
    case SH_BOUNCE: return std::pow(1.0f - w, 2.2f) - 0.22f * (float)std::sin(PI * w) * w;   /* back with a small push over */
    default: return std::pow(1.0f - w, 2.2f);                                       /* PUMP: the classic sidechain */
    }
}

float amountAt(const Lane &l, double t, double relMs, float a0, float peak)
{
    if (t < 0.0)
        return a0;
    const double att = std::max(0.3, (double)l.attackMs);
    if (t < att) {
        float x = (float)(t / att);
        float c = l.shape == SH_SMOOTH ? x * x * (3.0f - 2.0f * x) : 1.0f - (1.0f - x) * (1.0f - x);
        return a0 + (peak - a0) * c;
    }
    t -= att;
    if (t < l.holdMs)
        return peak;
    t -= l.holdMs;
    if (t < relMs)
        return peak * shapeAt(l.shape, l.tension, (float)(t / relMs));
    return 0.0f;
}

float valueFor(const Lane &l, float amount, float master)
{
    const float d = clampf(l.depth * master, 0.0f, 1.0f) * amount;
    const float rest = (float)std::clamp(l.rest, 0, 127);
    float v = l.mode == MD_LIFT ? rest + (127.0f - rest) * d : rest * (1.0f - d);
    return clampf(v, 0.0f, 127.0f);
}

/* ================================================================================ the detector === */
void Detector::prepare(double sampleRate)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    att = 1.0f - (float)std::exp(-1.0 / (0.0004 * sr));
    rel = 1.0f - (float)std::exp(-1.0 / (0.05 * sr));
    minGap = (int)(0.06 * sr);
    comp = (int)(0.0015 * sr);   /* (the filter and the envelope hear it a little late) */
    coeffs();
    reset();
}

void Detector::set(float thresholdDb, float focusHz)
{
    thr = std::pow(10.0f, clampf(thresholdDb, -60.0f, 0.0f) / 20.0f);
    rearm = thr * 0.5f;
    if (std::fabs(focusHz - focus) > 0.5f) {
        focus = clampf(focusHz, 30.0f, 1000.0f);
        coeffs();
    }
}

void Detector::coeffs()
{
    const double w = 2.0 * PI * std::min((double)focus, sr * 0.45) / sr, cw = std::cos(w), al = std::sin(w) / (2.0 * 0.7071);
    const double a0 = 1.0 + al;
    b0 = (float)((1.0 - cw) * 0.5 / a0);
    b1 = (float)((1.0 - cw) / a0);
    b2 = b0;
    a1 = (float)(-2.0 * cw / a0);
    a2 = (float)((1.0 - al) / a0);
}

void Detector::reset()
{
    z1 = z2 = env = 0.0f;
    armed = true;
    since = 1 << 30;
    level = -90.0f;
}

int Detector::process(const float *mono, int n, int *offs, int max)
{
    int found = 0;
    float peak = 0.0f;
    for (int i = 0; i < n; ++i) {
        const float x = mono[i];
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        const float r = std::fabs(y);
        env += (r > env ? att : rel) * (r - env);
        peak = std::max(peak, env);
        ++since;
        if (armed && env > thr && since > minGap) {
            if (found < max)
                offs[found++] = std::max(0, i - comp);
            armed = false;
            since = 0;
        } else if (!armed && env < rearm)
            armed = true;
    }
    if (!std::isfinite(z1) || !std::isfinite(z2) || !std::isfinite(env))
        reset();
    level = peak > 1.0e-5f ? 20.0f * std::log10(peak) : -100.0f;
    return found;
}

/* =================================================================================== the clock === */
void Clock::tick(int64_t at)
{
    if (lastTick >= 0) {
        const double gap = (double)(at - lastTick);
        if (gap > 0.0 && gap < sr * 0.25) {   /* (slower than 10 BPM: a restart, not a tempo) */
            gaps[(size_t)gi] = gap;
            gi = (gi + 1) % 24;
            ng = std::min(ng + 1, 24);
            double s = 0.0;
            for (int i = 0; i < ng; ++i)
                s += gaps[(size_t)i];
            spt = s / ng;
            tempo = sr * 60.0 / (spt * 24.0);
        }
    }
    lastTick = at;
    if (running)
        ++ticks;
}

void Clock::start(int64_t at)
{
    running = true;
    ticks = -1;   /* (the first tick after Start is the beat's start) */
    lastTick = at;
}

bool Clock::live(int64_t now) const { return running && lastTick >= 0 && (double)(now - lastTick) < sr * 0.5; }

double Clock::ppqAt(int64_t at) const
{
    if (!running || lastTick < 0 || ticks < 0)
        return 0.0;
    const double frac = std::clamp((double)(at - lastTick) / spt, 0.0, 1.0);
    return ((double)ticks + frac) / 24.0;
}

/* ================================================================================== the engine === */
void Engine::prepare(double sampleRate)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    for (auto &s : st)
        s.queue.reserve(32);
    kicks.reserve(64);
    reset();
}

void Engine::reset()
{
    for (auto &s : st) {
        s.queue.clear();
        s.trig = -1;
        s.a0 = 0.0f;
        s.nextEval = t0;
        s.sent = -1;
        s.predicted.fill(-1);
    }
    lastHit.fill(INT64_MIN / 2);
    nextStep = INT64_MIN;
}

double Engine::relMs(const Lane &l) const
{
    if (l.sync)
        return noteBeats(releaseNote(l.release)) * 60000.0 / (tr.bpm > 1.0 ? tr.bpm : 120.0);
    return releaseMs(l.release);
}

float Engine::amount(int i, int64_t at) const
{
    const State &s = st[(size_t)i];
    if (s.trig < 0)
        return 0.0f;
    return amountAt(lanes[(size_t)i], (double)(at - s.trig) * 1000.0 / sr, relMs(lanes[(size_t)i]), s.a0, s.peak);
}

void Engine::push(int i, int64_t at, float vel)
{
    auto &q = st[(size_t)i].queue;
    at = std::max(at, t0);
    if (q.size() >= 24)
        q.erase(q.begin());
    auto it = std::upper_bound(q.begin(), q.end(), at, [](int64_t a, const Fire &f) { return a < f.at; });
    q.insert(it, {at, vel});
}

void Engine::trigger(int i, int64_t at, float vel)
{
    State &s = st[(size_t)i];
    const Lane &l = lanes[(size_t)i];
    s.a0 = amount(i, at);   /* (a kick while it is still down: from where it is, no jump) */
    s.peak = 1.0f - clampf(l.velo, 0.0f, 1.0f) * (1.0f - clampf(vel, 0.0f, 1.0f));
    s.trig = at;
}

void Engine::beginBlock(int numSamples, const Transport &t)
{
    n = std::max(0, numSamples);
    tr = t;
    kicks.clear();
    schedule();
}

/* GRID: the steps of the pattern; PREDICT: the steps a kick fell on in the last bar - both a little ahead of time,
 * so the lanes that play early can start before the kick */
void Engine::schedule()
{
    if (!tr.beat) {
        nextStep = INT64_MIN;
        lastPpq = -1e9;
        return;
    }
    const double spb = samplesPerBeat();
    if (nextStep == INT64_MIN || std::fabs(tr.ppq - lastPpq) > 0.26)
        nextStep = (int64_t)std::ceil(tr.ppq * 4.0 - 1e-6);   /* (a start, or the DAW jumped: from here on) */
    const int64_t horizon = t0 + n + (int64_t)msToS(kMaxEarlyMs + 20.0);
    const bool grid = kick.source == SRC_GRID, pred = !grid && kick.predict;
    for (int guard = 0; guard < 64; ++guard) {
        const int64_t at = t0 + (int64_t)std::llround(((double)nextStep / 4.0 - tr.ppq) * spb);
        if (at >= horizon)
            break;
        const int s = (int)(((nextStep % kSteps) + kSteps) % kSteps);
        if (grid && kick.grid[(size_t)s]) {
            for (int i = 0; i < kLanes; ++i)
                if (lanes[(size_t)i].on)
                    push(i, at + (int64_t)msToS(lanes[(size_t)i].timingMs), 1.0f);
            if (at >= t0 && at < t0 + n)
                ++kicksSeen;
            else
                gridPending.push_back(at);
        } else if (pred && lastHit[(size_t)s] == nextStep - kSteps) {
            for (int i = 0; i < kLanes; ++i) {
                const Lane &l = lanes[(size_t)i];
                if (!l.on || l.timingMs >= 0.0f)
                    continue;
                push(i, at + (int64_t)msToS(l.timingMs), lastVel);
                State &st_ = st[(size_t)i];
                st_.predicted[(size_t)st_.pi] = at;
                st_.pi = (st_.pi + 1) % 4;
            }
        }
        ++nextStep;
    }
    lastPpq = tr.ppq + (double)n / spb;
}

void Engine::hit(int offset, float velocity)
{
    if (kicks.size() < 64)
        kicks.push_back({std::clamp(offset, 0, std::max(0, n - 1)), clampf(velocity, 0.0f, 1.0f)});
}

int Engine::predictedSteps() const
{
    if (!tr.beat || kick.source == SRC_GRID || !kick.predict)
        return 0;
    const int64_t cur = (int64_t)std::floor(tr.ppq * 4.0);
    int m = 0;
    for (int s = 0; s < kSteps; ++s)
        if (lastHit[(size_t)s] >= cur - kSteps)
            m |= 1 << s;
    return m;
}

int Engine::follow(int channel, int cc, int value)
{
    for (int i = 0; i < kLanes; ++i) {
        Lane &l = lanes[(size_t)i];
        if (!l.on || l.channel != channel || l.ccNumber() != cc)
            continue;
        const State &s = st[(size_t)i];
        for (int k = 0; k < 6; ++k)
            if (s.echoV[(size_t)k] == value && (double)(t0 - s.echoAt[(size_t)k]) < sr * 0.35)
                return -1;   /* (our own CC coming back through the device's MIDI thru) */
        l.rest = std::clamp(value, 0, 127);
        return i;
    }
    return -1;
}

void Engine::run(std::vector<Event> &out)
{
    const int64_t end = t0 + n;
    /* the kicks heard: PREDICT learns from them; every lane on starts its curve (or already has, if it was early) */
    for (auto &k : kicks) {
        const int64_t at = t0 + k.first;
        ++kicksSeen;
        lastVel = k.second;
        if (tr.beat) {
            const double p = tr.ppq + (double)k.first / samplesPerBeat();
            const int64_t step = (int64_t)std::llround(p * 4.0);
            lastHit[(size_t)(((step % kSteps) + kSteps) % kSteps)] = step;
        }
        for (int i = 0; i < kLanes; ++i) {
            const Lane &l = lanes[(size_t)i];
            if (!l.on)
                continue;
            if (l.timingMs >= 0.0f) {
                push(i, at + (int64_t)msToS(l.timingMs), k.second);
                continue;
            }
            bool early = false;
            for (auto p : st[(size_t)i].predicted)
                if (p >= 0 && std::fabs((double)(p - at)) <= msToS(kMatchMs))
                    early = true;
            if (!early)
                push(i, at, k.second);   /* (nobody saw it coming: now) */
        }
    }
    /* GRID steps scheduled earlier that sound in this block (for the KICK lamp) */
    for (size_t g = 0; g < gridPending.size();) {
        if (gridPending[g] < end) {
            ++kicksSeen;
            gridPending.erase(gridPending.begin() + (long)g);
        } else
            ++g;
    }
    if (!tr.beat)
        gridPending.clear();

    for (int i = 0; i < kLanes; ++i) {
        const Lane &l = lanes[(size_t)i];
        State &s = st[(size_t)i];
        const int cc = l.ccNumber();
        if (!l.on) {
            /* a lane switched off: its device back at rest, once, then quiet */
            if (s.wasOn && s.sent >= 0 && s.sent != l.rest)
                out.push_back({i, 0, l.channel, cc, l.rest});
            s.wasOn = false;
            s.queue.clear();
            s.trig = -1;
            s.sent = -1;
            now[(size_t)i] = (float)l.rest;
            continue;
        }
        s.wasOn = true;
        if (cc != s.lastCC || l.channel != s.lastCh) {
            /* (another CC or channel: the old one back at rest, the new one sent from scratch) */
            if (s.sent >= 0 && s.lastCC >= 0 && s.sent != l.rest)
                out.push_back({i, 0, s.lastCh, s.lastCC, l.rest});
            s.sent = -1;
            s.lastCC = cc;
            s.lastCh = l.channel;
        }
        int same = 0;
        if (rate == RATE_DIN)
            for (const auto &o : lanes)
                same += o.on && o.port == l.port ? 1 : 0;
        const int64_t interval = std::max<int64_t>(1, (int64_t)msToS(rate == RATE_DIN ? std::max(1.0, 1.1 * same) : 1.0));
        if (s.nextEval < t0)
            s.nextEval = t0;
        for (int guard = 0; guard < 100000; ++guard) {
            const int64_t nf = s.queue.empty() ? INT64_MAX : s.queue.front().at;
            const int64_t e = s.nextEval;
            if (nf < end && nf <= e) {
                const float v = s.queue.front().vel;
                s.queue.erase(s.queue.begin());
                if (!bypass)
                    trigger(i, nf, v);
                s.nextEval = nf + std::max<int64_t>(1, (int64_t)msToS(0.25));   /* (the first step of the dip, right away) */
                continue;
            }
            if (e >= end)
                break;
            const float a = bypass ? 0.0f : amount(i, e);
            const int v = (int)std::lround(valueFor(l, a, master));
            if (v != s.sent) {
                out.push_back({i, (int)(e - t0), l.channel, cc, v});
                s.sent = v;
                s.echoV[(size_t)s.ei] = v;
                s.echoAt[(size_t)s.ei] = e;
                s.ei = (s.ei + 1) % 6;
            }
            s.nextEval = e + interval;
        }
        if (s.trig >= 0 && amount(i, end - 1) == 0.0f && (double)(end - s.trig) > msToS(5000.0))
            s.trig = -1;   /* (long done: at rest) */
        now[(size_t)i] = bypass ? (float)l.rest : valueFor(l, amount(i, end - 1), master);
    }
    t0 = end;
}
} // namespace pump
