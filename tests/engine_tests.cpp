/* SPDX-License-Identifier: MPL-2.0
 * PUMP3's engine tests, without JUCE:
 *   cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests */
#include "../core/Pump.h"
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <vector>

using namespace pump;

static int fails = 0;
#define CHECK(c, ...)                                                                                                      \
    do {                                                                                                                   \
        if (!(c)) {                                                                                                        \
            ++fails;                                                                                                       \
            std::printf("FAIL %s:%d  " #c "  ", __FILE__, __LINE__);                                                       \
            std::printf(__VA_ARGS__);                                                                                      \
            std::printf("\n");                                                                                             \
        }                                                                                                                  \
    } while (0)

constexpr double SR = 48000.0;
constexpr int BS = 256;

/* runs blocks; kicks at the given absolute samples; returns all events with absolute times */
struct Ev {
    int64_t at;
    Event e;
};
static std::vector<Ev> runFor(Engine &en, int blocks, const std::vector<int64_t> &kickAt, bool beat = false, double bpm = 120.0,
                              double ppq0 = 0.0)
{
    std::vector<Ev> all;
    std::vector<Event> ev;
    for (int b = 0; b < blocks; ++b) {
        const int64_t t0 = en.clock();
        Transport t;
        t.beat = beat;
        t.bpm = bpm;
        t.ppq = ppq0 + (double)t0 / (SR * 60.0 / bpm);
        en.beginBlock(BS, t);
        for (auto k : kickAt)
            if (k >= t0 && k < t0 + BS)
                en.hit((int)(k - t0), 1.0f);
        ev.clear();
        en.run(ev);
        for (auto &e : ev)
            all.push_back({t0 + e.offset, e});
    }
    return all;
}

static int64_t firstBelow(const std::vector<Ev> &v, int lane, int value, int64_t from = 0)
{
    for (auto &e : v)
        if (e.e.lane == lane && e.at >= from && e.e.value < value)
            return e.at;
    return -1;
}

int main()
{
    /* ---- the curves */
    for (int s = 0; s < kShapes; ++s) {
        CHECK(std::fabs(shapeAt(s, 0.0f, 0.0f) - 1.0f) < 1e-4f, "shape %d starts at 1", s);
        CHECK(std::fabs(shapeAt(s, 0.0f, 1.0f)) < 1e-4f, "shape %d ends at 0", s);
        for (float te : {-1.0f, 0.0f, 1.0f})
            for (int i = 0; i <= 100; ++i) {
                float v = shapeAt(s, te, i / 100.0f);
                CHECK(std::isfinite(v) && v <= 1.0001f && v >= -0.3f, "shape %d tension %.1f x %d: %f", s, te, i, v);
            }
    }
    CHECK(shapeAt(SH_PUMP, 1.0f, 0.3f) > shapeAt(SH_PUMP, 0.0f, 0.3f), "tension + stays down longer");
    CHECK(shapeAt(SH_BOUNCE, 0.0f, 0.85f) < 0.0f, "bounce pushes over");
    {
        Lane l;
        l.rest = 100;
        l.depth = 1.0f;
        CHECK(std::lround(valueFor(l, 1.0f, 1.0f)) == 0, "full duck -> 0");
        CHECK(std::lround(valueFor(l, 0.0f, 1.0f)) == 100, "at rest -> rest");
        CHECK(std::lround(valueFor(l, 1.0f, 0.5f)) == 50, "master halves it");
        l.mode = MD_LIFT;
        l.rest = 40;
        CHECK(std::lround(valueFor(l, 1.0f, 1.0f)) == 127, "lift -> 127");
        CHECK(releaseMs(0.0f) > 9.9 && releaseMs(1.0f) < 1500.1, "release range");
        CHECK(noteBeats(releaseNote(1.0f)) == 4.0, "release 1 bar");
    }

    /* ---- a MIDI kick: rest first, the dip right at the kick, back at rest afterwards */
    {
        Engine en;
        en.prepare(SR);
        for (auto &l : en.lanes)
            l.on = false;
        Lane &l = en.lanes[0];
        l.on = true;
        l.rest = 100;
        l.depth = 0.8f;
        l.sync = false;
        l.release = 0.5f;   /* ~122 ms */
        const int64_t k = 10000;
        auto v = runFor(en, 200, {k});
        CHECK(!v.empty() && v[0].at == 0 && v[0].e.value == 100 && v[0].e.cc == 7 && v[0].e.channel == 1, "rest sent first");
        int64_t dip = firstBelow(v, 0, 100);
        CHECK(dip >= k && dip < k + (int64_t)(SR * 0.002), "dips at the kick (%lld vs %lld)", (long long)dip, (long long)k);
        int lowest = 127;
        for (auto &e : v)
            lowest = std::min(lowest, e.e.value);
        CHECK(lowest <= 21 && lowest >= 19, "dips to 20 (got %d)", lowest);
        CHECK(v.back().e.value == 100, "back at rest (%d)", v.back().e.value);
        /* no CC more often than once a millisecond */
        for (size_t i = 1; i < v.size(); ++i)
            CHECK(v[i].at - v[i - 1].at >= (int64_t)(SR * 0.001) - 1 || v[i].at == v[i - 1].at, "rate");
        int64_t back = -1;
        for (auto &e : v)
            if (e.at > k && e.e.value == 100) {
                back = e.at;
                break;
            }
        double ms = (double)(back - k) * 1000.0 / SR;
        CHECK(ms > 100.0 && ms < 140.0, "release ~122 ms (%.1f)", ms);
    }

    /* ---- timing: + later; - without a beat: at once; - with PREDICT: early by the timing */
    {
        Engine en;
        en.prepare(SR);
        for (auto &l : en.lanes)
            l.on = false;
        en.lanes[0].on = true;
        en.lanes[0].timingMs = 20.0f;
        en.lanes[1].on = true;
        en.lanes[1].channel = 2;
        en.lanes[1].timingMs = -20.0f;
        const int64_t k = 24000;
        auto v = runFor(en, 300, {k});
        int64_t a = firstBelow(v, 0, 100), b = firstBelow(v, 1, 100);
        CHECK(llabs(a - (k + 960)) < 60, "late +20 ms (%lld)", (long long)(a - k));
        CHECK(b >= k && b < k + 60, "early without a beat: at once (%lld)", (long long)(b - k));
    }
    {
        /* 120 BPM: a beat is 24000 samples; kicks on every beat for two bars, PREDICT learns them */
        Engine en;
        en.prepare(SR);
        for (auto &l : en.lanes)
            l.on = false;
        en.lanes[1].on = true;
        en.lanes[1].timingMs = -20.0f;
        en.lanes[1].release = 0.0f;   /* (sync 1/64: short) */
        std::vector<int64_t> ks;
        for (int i = 0; i < 12; ++i)
            ks.push_back((int64_t)i * 24000);
        auto v = runFor(en, 1100, ks, true, 120.0);
        /* the 9th kick (third bar): its lane dips 20 ms before it */
        int64_t k9 = 8 * 24000, b = firstBelow(v, 1, 100, k9 - 3000);
        CHECK(llabs(b - (k9 - 960)) < 60, "PREDICT: early by 20 ms (%lld)", (long long)(b - k9));
        CHECK(en.predictedSteps() != 0, "steps learnt");
        /* and no second dip from the real kick right after the early one */
        int dips = 0;
        int prev = 100;
        for (auto &e : v)
            if (e.e.lane == 1 && e.at >= k9 - 3000 && e.at < k9 + 6000) {
                if (e.e.value < prev && prev == 100)
                    ++dips;
                prev = e.e.value;
            }
        CHECK(dips == 1, "one dip per kick (%d)", dips);
    }

    /* ---- GRID: a dip on every step of the pattern, early lanes early */
    {
        Engine en;
        en.prepare(SR);
        en.kick.source = SRC_GRID;
        for (auto &l : en.lanes)
            l.on = false;
        en.lanes[0].on = true;
        en.lanes[0].timingMs = -10.0f;
        en.lanes[0].release = 0.0f;
        auto v = runFor(en, 800, {}, true, 120.0);
        int dips = 0, prev = 100;
        int64_t firstDip = -1;
        for (auto &e : v) {
            if (e.e.lane == 0 && e.e.value < prev && prev == 100) {
                ++dips;
                if (firstDip < 0 && e.at > 1000)
                    firstDip = e.at;
            }
            prev = e.e.value;
        }
        /* 800 blocks = 204800 samples = 8.5 beats; four-on-the-floor: 9 kicks (the first at 0, played at once) */
        CHECK(dips == 9, "grid kicks: %d", dips);
        CHECK(llabs(firstDip - (24000 - 480)) < 40, "grid early by 10 ms (%lld)", (long long)firstDip);
    }

    /* ---- DIN rate: 8 lanes through the DAW share one cable -> each slower */
    {
        Engine en;
        en.prepare(SR);
        en.rate = RATE_DIN;
        for (int i = 0; i < kLanes; ++i)
            en.lanes[(size_t)i].channel = i + 1;
        auto v = runFor(en, 100, {5000});
        int64_t last = -100000;
        int64_t minGap = 1 << 30;
        for (auto &e : v)
            if (e.e.lane == 0 && e.at > 0) {
                minGap = std::min(minGap, e.at - last);
                last = e.at;
            }
        CHECK(minGap >= (int64_t)(SR * 0.0085), "DIN: lane 1 every ~8.8 ms (min gap %lld)", (long long)minGap);
    }

    /* ---- KNOB FOLLOW, and our own echo ignored */
    {
        Engine en;
        en.prepare(SR);
        auto v = runFor(en, 10, {});
        CHECK(en.follow(1, 7, 100) == -1, "our own 100 coming back: ignored");
        CHECK(en.follow(1, 7, 64) == 0 && en.lanes[0].rest == 64, "a knob turned: rest follows");
        CHECK(en.follow(5, 74, 64) == -1, "nothing on that CC");
    }

    /* ---- bypass: everything at rest; a lane switched off goes back to rest once */
    {
        Engine en;
        en.prepare(SR);
        en.bypass = true;
        auto v = runFor(en, 100, {2000});
        bool all = true;
        for (auto &e : v)
            all = all && e.e.value == en.lanes[(size_t)e.e.lane].rest;
        CHECK(all, "bypass: rest only");
    }

    /* ---- the detector: a kick-like burst found once, hats ignored */
    {
        Detector d;
        d.prepare(SR);
        d.set(-24.0f, 150.0f);
        std::vector<float> x(48000, 0.0f);
        for (int i = 0; i < 4000; ++i)
            x[10000 + (size_t)i] = 0.7f * std::exp(-i / 1500.0f) * (float)std::sin(2 * 3.14159 * 55.0 * i / SR);
        for (int i = 0; i < 2000; ++i)   /* a hat: loud but high */
            x[30000 + (size_t)i] = 0.5f * ((i * 7919 % 200) / 100.0f - 1.0f) * std::exp(-i / 300.0f);
        int offs[8], found = 0, at = -1;
        for (int b = 0; b + BS <= 48000; b += BS) {
            int n = d.process(x.data() + b, BS, offs, 8);
            if (n > 0 && at < 0)
                at = b + offs[0];
            found += n;
        }
        CHECK(found == 1, "one kick found (%d)", found);
        CHECK(at >= 10000 && at < 10000 + 480, "found at its start (%d)", at);
    }

    /* ---- MIDI clock: tempo and position */
    {
        Clock c;
        c.prepare(SR);
        c.start(0);
        const double spt = SR * 60.0 / 128.0 / 24.0;
        for (int i = 0; i < 48; ++i)
            c.tick((int64_t)std::llround(spt * i));
        CHECK(std::fabs(c.bpm() - 128.0) < 0.2, "clock 128 BPM (%.2f)", c.bpm());
        CHECK(std::fabs(c.ppqAt((int64_t)std::llround(spt * 47)) - 47.0 / 24.0) < 0.01, "clock position");
        CHECK(c.live((int64_t)(spt * 48)), "clock live");
    }

    std::printf(fails ? "%d FAILED\n" : "all engine tests passed\n", fails);
    return fails ? 1 : 0;
}
