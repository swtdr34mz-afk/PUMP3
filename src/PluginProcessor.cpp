/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "Links.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

using namespace pump;

namespace
{
const char *ROLE[kLanes] = {"BASS", "PAD", "LEAD", "KEYS", "ARP", "FX", "DRONE", "VOX"};

juce::String noteText(int n)
{
    if (n < 0)
        return "ANY";
    static const char *names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return juce::String(n) + " " + names[n % 12] + juce::String(n / 12 - 2);
}
} // namespace

/* ============================================================================ the parameters === */
juce::AudioProcessorValueTreeState::ParameterLayout Pump3Processor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [](float v, int) { return String((int)std::lround(v)) + " %"; };
    auto ms = [](float v, int) { return std::fabs(v) < 10.0f ? String(v, 1) + " ms" : String((int)std::lround(v)) + " ms"; };
    auto range = [](float a, float b, float centre) {
        NormalisableRange<float> r(a, b);
        r.setSkewForCentre(centre);
        return r;
    };
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"amount", 1}, "Amount", NormalisableRange<float>(0.0f, 100.0f), 100.0f,
                                                AudioParameterFloatAttributes().withStringFromValueFunction(pct)));
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass", 1}, "Bypass", false));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"source", 1}, "Kick Source", StringArray{"MIDI", "AUDIO", "GRID"}, 0));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"note", 1}, "Kick Note", -1, 127, 36,
                                              AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return noteText(v); })));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"kickch", 1}, "Kick Channel", 0, 16, 0,
                                              AudioParameterIntAttributes().withStringFromValueFunction(
                                                  [](int v, int) { return v == 0 ? String("ANY") : "CH " + String(v); })));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"threshold", 1}, "Threshold", NormalisableRange<float>(-48.0f, 0.0f), -24.0f,
                                                AudioParameterFloatAttributes().withStringFromValueFunction(
                                                    [](float v, int) { return String(v, 1) + " dB"; })));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"focus", 1}, "Focus", range(40.0f, 400.0f, 130.0f), 150.0f,
                                                AudioParameterFloatAttributes().withStringFromValueFunction(
                                                    [](float v, int) { return String((int)std::lround(v)) + " Hz"; })));
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"predict", 1}, "Predict", true));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"bpm", 1}, "Own Tempo", NormalisableRange<float>(60.0f, 200.0f, 0.1f), 124.0f,
                                                AudioParameterFloatAttributes().withStringFromValueFunction(
                                                    [](float v, int) { return String(v, 1) + " BPM"; })));
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"run", 1}, "Own Clock Run", false));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"rate", 1}, "CC Rate", StringArray{"FAST", "DIN"}, 0));
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"follow", 1}, "Knob Follow", true));
    Kick def;
    for (int s = 0; s < kSteps; ++s)
        l.add(std::make_unique<AudioParameterBool>(ParameterID{"step" + String(s + 1), 1}, "Grid Step " + String(s + 1), def.grid[(size_t)s]));

    const auto &f = factoryPresets()[0];
    for (int i = 0; i < kLanes; ++i) {
        const String n = "L" + String(i + 1) + " ";
        const auto &s = f.lanes[(size_t)i];
        l.add(std::make_unique<AudioParameterBool>(ParameterID{lid(i, "on"), 1}, n + "On", i < 4));
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{lid(i, "target"), 1}, n + "Target", StringArray{"VOLUME", "EXPRESSION", "CUTOFF", "CC"}, s.target));
        l.add(std::make_unique<AudioParameterInt>(ParameterID{lid(i, "cc"), 1}, n + "CC Number", 0, 127, 1));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{lid(i, "depth"), 1}, n + "Depth", NormalisableRange<float>(0.0f, 100.0f), s.depth * 100.0f,
                                                    AudioParameterFloatAttributes().withStringFromValueFunction(pct)));
        l.add(std::make_unique<AudioParameterInt>(ParameterID{lid(i, "rest"), 1}, n + "Rest", 0, 127, 100));
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{lid(i, "mode"), 1}, n + "Mode", StringArray{"DUCK", "LIFT"}, s.mode));
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{lid(i, "shape"), 1}, n + "Shape", StringArray{"PUMP", "SMOOTH", "LINEAR", "GATE", "BOUNCE"}, s.shape));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{lid(i, "tension"), 1}, n + "Tension", NormalisableRange<float>(-100.0f, 100.0f), s.tension * 100.0f,
                                                    AudioParameterFloatAttributes().withStringFromValueFunction(
                                                        [](float v, int) { return (v > 0.5f ? "+" : "") + String((int)std::lround(v)); })));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{lid(i, "attack"), 1}, n + "Attack", range(0.0f, 50.0f, 6.0f), s.attackMs,
                                                    AudioParameterFloatAttributes().withStringFromValueFunction(ms)));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{lid(i, "hold"), 1}, n + "Hold", range(0.0f, 250.0f, 40.0f), s.holdMs,
                                                    AudioParameterFloatAttributes().withStringFromValueFunction(ms)));
        l.add(std::make_unique<AudioParameterBool>(ParameterID{lid(i, "sync"), 1}, n + "Sync", s.sync));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{lid(i, "release"), 1}, n + "Release", NormalisableRange<float>(0.0f, 1.0f), s.release,
                                                    AudioParameterFloatAttributes().withStringFromValueFunction([this, i](float v, int) {
                                                        auto *sp = params.getRawParameterValue(lid(i, "sync"));
                                                        if (sp != nullptr && sp->load() > 0.5f)
                                                            return String(noteName(releaseNote(v)));
                                                        double m = releaseMs(v);
                                                        return m < 1000.0 ? String((int)std::lround(m)) + " ms" : String(m / 1000.0, 2) + " s";
                                                    })));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{lid(i, "timing"), 1}, n + "Timing", NormalisableRange<float>(-50.0f, 100.0f, 0.1f), 0.0f,
                                                    AudioParameterFloatAttributes().withStringFromValueFunction(
                                                        [](float v, int) { return (v > 0.05f ? "+" : "") + String(v, 1) + " ms"; })));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{lid(i, "velo"), 1}, n + "Velocity", NormalisableRange<float>(0.0f, 100.0f), s.velo * 100.0f,
                                                    AudioParameterFloatAttributes().withStringFromValueFunction(pct)));
    }
    return l;
}

Pump3Processor::Pump3Processor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                         .withInput("Kick", juce::AudioChannelSet::stereo(), false)),
      params(*this, nullptr, "PARAMS", layout())
{
    auto r = [this](const juce::String &id) { return params.getRawParameterValue(id); };
    raw.amount = r("amount"), raw.bypass = r("bypass"), raw.source = r("source"), raw.note = r("note"), raw.kickch = r("kickch");
    raw.threshold = r("threshold"), raw.focus = r("focus"), raw.predict = r("predict"), raw.bpm = r("bpm"), raw.run = r("run");
    raw.rate = r("rate"), raw.follow = r("follow");
    for (int s = 0; s < kSteps; ++s)
        raw.step[(size_t)s] = r("step" + juce::String(s + 1));
    for (int i = 0; i < kLanes; ++i) {
        auto &L = raw.lane[(size_t)i];
        L.on = r(lid(i, "on")), L.target = r(lid(i, "target")), L.cc = r(lid(i, "cc")), L.depth = r(lid(i, "depth"));
        L.rest = r(lid(i, "rest")), L.mode = r(lid(i, "mode")), L.shape = r(lid(i, "shape")), L.tension = r(lid(i, "tension"));
        L.attack = r(lid(i, "attack")), L.hold = r(lid(i, "hold")), L.sync = r(lid(i, "sync")), L.release = r(lid(i, "release"));
        L.timing = r(lid(i, "timing")), L.velo = r(lid(i, "velo"));
    }
    for (int i = 0; i < kLanes; ++i) {
        rig[(size_t)i].name = ROLE[i];
        channel[(size_t)i] = i + 1;
        slot[(size_t)i] = 0;
        restPending[(size_t)i] = -1;
        laneNow[(size_t)i] = 100.0f;
        cur[(size_t)i] = 100.0f;
    }
    for (auto &h : hist)
        for (auto &v : h)
            v = 100.0f;
    for (auto &k : histKick)
        k = false;
    currentName = factoryPresets()[0].name;
    loaded = factoryPresets()[0];
    loadUserPresets();
    setupRemote();
    startTimerHz(15);
}

Pump3Processor::~Pump3Processor()
{
    stopTimer();
    direct.close();
}

void Pump3Processor::setupRemote()
{
    using K = swtd::remote::Kind;
    remote.addParam("amount", "AMOUNT", "PUMP", K::fader);
    remote.addParam("bypass", "BYPASS", "PUMP", K::toggle);
    remote.addParam("source", "KICK FROM", "PUMP", K::choice);
    for (int i = 0; i < kLanes; ++i)
        remote.addParam(lid(i, "on"), juce::String(ROLE[i]), "LANES", K::toggle);
    for (int i = 0; i < kLanes; ++i)
        remote.addParam(lid(i, "depth"), juce::String(ROLE[i]), "DEPTH", K::knob);
    remote.setPresetHooks([this](int d) { stepPreset(d); }, [this] { return currentName; });
    remote.setStatusGetter([this] {
        static const char *from[4] = {"NO BEAT", "DAW", "MIDI CLOCK", "OWN CLOCK"};
        return currentName + " - " + juce::String(bpmNow.load(), 1) + " BPM - " + from[juce::jlimit(0, 3, beatFrom.load())];
    });
    remote.start();
}

bool Pump3Processor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), o = layouts.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo())
        return false;
    if (in != o)
        return false;
    if (layouts.inputBuses.size() > 1) {
        const auto sc = layouts.getChannelSet(true, 1);
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void Pump3Processor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    engine.prepare(sr);
    detector.prepare(sr);
    clock.prepare(sr);
    events.reserve(8192);
    mono.assign((size_t)juce::jmax(1024, samplesPerBlock), 0.0f);
    out.ensureSize(16384);
    resetPending = true;
}

void Pump3Processor::setParam(const juce::String &id, float plain)
{
    if (auto *p = param(id)) {
        swtd::gestureBegin(p);
        p->setValueNotifyingHost(p->convertTo0to1(plain));
        swtd::gestureEnd(p);
    }
}

juce::String Pump3Processor::laneText(int lane, const char *what)
{
    auto *p = param(lid(lane, what));
    return p ? p->getCurrentValueAsText() : juce::String();
}

void Pump3Processor::settingsToEngine(double bpm)
{
    juce::ignoreUnused(bpm);
    engine.master = raw.amount->load() / 100.0f;
    engine.bypass = raw.bypass->load() > 0.5f;
    engine.rate = raw.rate->load() > 0.5f ? RATE_DIN : RATE_FAST;
    Kick &k = engine.kick;
    k.source = juce::jlimit(0, kSources - 1, (int)raw.source->load());
    k.note = (int)raw.note->load();
    k.channel = (int)raw.kickch->load();
    k.thresholdDb = raw.threshold->load();
    k.focusHz = raw.focus->load();
    k.predict = raw.predict->load() > 0.5f;
    for (int s = 0; s < kSteps; ++s)
        k.grid[(size_t)s] = raw.step[(size_t)s]->load() > 0.5f;
    for (int i = 0; i < kLanes; ++i) {
        Lane &l = engine.lanes[(size_t)i];
        const auto &L = raw.lane[(size_t)i];
        l.on = L.on->load() > 0.5f;
        l.target = (int)L.target->load();
        l.cc = (int)L.cc->load();
        l.channel = channel[(size_t)i].load();
        l.port = slot[(size_t)i].load();
        const int rp = restPending[(size_t)i].load();
        l.rest = rp >= 0 ? rp : (int)L.rest->load();
        l.depth = L.depth->load() / 100.0f;
        l.mode = (int)L.mode->load();
        l.shape = (int)L.shape->load();
        l.tension = L.tension->load() / 100.0f;
        l.attackMs = L.attack->load();
        l.holdMs = L.hold->load();
        l.sync = L.sync->load() > 0.5f;
        l.release = L.release->load();
        l.timingMs = L.timing->load();
        l.velo = L.velo->load() / 100.0f;
    }
}

/* ============================================================================ the block === */
void Pump3Processor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    if (n <= 0)
        return;
    /* (the audio passes untouched; outputs beyond the inputs are silent) */
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear(c, 0, n);
    if (resetPending) {
        engine.reset();
        resetPending = false;
    }
    const double blockMs = juce::Time::getMillisecondCounterHiRes();
    const int64_t t0 = engine.clock();

    /* ---- the beat: the DAW, MIDI clock, or the own clock */
    Transport t;
    int from = 0;
    double hostBpm = 0.0;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm())
                hostBpm = *b;
            if (pos->getIsPlaying() && pos->getPpqPosition() && hostBpm > 1.0) {
                t.beat = true;
                t.ppq = *pos->getPpqPosition();
                t.bpm = hostBpm;
                from = 1;
            }
        }
    for (const auto m : midi) {
        const auto &msg = m.getMessage();
        const int64_t at = t0 + m.samplePosition;
        if (msg.isMidiClock())
            clock.tick(at);
        else if (msg.isMidiStart())
            clock.start(at);
        else if (msg.isMidiContinue())
            clock.cont(at);
        else if (msg.isMidiStop())
            clock.stop();
        else if (msg.isSongPositionPointer())
            clock.songPosition(msg.getSongPositionPointerMidiBeat());
    }
    if (!t.beat && clock.live(t0)) {
        t.beat = true;
        t.ppq = clock.ppqAt(t0);
        t.bpm = clock.bpm();
        from = 2;
    }
    const double ownBpm = raw.bpm->load();
    if (!t.beat && raw.run->load() > 0.5f) {
        t.beat = true;
        t.ppq = ownPpq;
        t.bpm = ownBpm;
        ownPpq += (double)n / (sr * 60.0 / ownBpm);
        from = 3;
    } else if (raw.run->load() < 0.5f)
        ownPpq = 0.0;
    if (!t.beat)
        t.bpm = hostBpm > 1.0 ? hostBpm : (clock.bpm() > 1.0 && from == 2 ? clock.bpm() : ownBpm);
    bpmNow = t.bpm;
    ppqNow = t.ppq;
    beatFrom = from;

    settingsToEngine(t.bpm);
    engine.beginBlock(n, t);

    /* ---- the kicks: MIDI notes (and LEARN, and KNOB FOLLOW), or the kick's audio */
    const Kick &k = engine.kick;
    const bool follow = raw.follow->load() > 0.5f;
    for (const auto m : midi) {
        const auto &msg = m.getMessage();
        if (msg.isNoteOn()) {
            midiIn++;
            if (learning.load()) {
                learning = false;
                learnt = msg.getNoteNumber();
            }
            if (k.source == SRC_MIDI && (k.note < 0 || msg.getNoteNumber() == k.note) && (k.channel == 0 || msg.getChannel() == k.channel))
                engine.hit(m.samplePosition, msg.getFloatVelocity());
        } else if (msg.isController() && follow) {
            const int lane = engine.follow(msg.getChannel(), msg.getControllerNumber(), msg.getControllerValue());
            if (lane >= 0)
                restPending[(size_t)lane] = msg.getControllerValue();
        }
    }
    if (k.source == SRC_AUDIO) {
        detector.set(k.thresholdDb, k.focusHz);
        auto *sc = getBus(true, 1);
        const bool side = sc != nullptr && sc->isEnabled() && sc->getNumberOfChannels() > 0;
        auto in = side ? getBusBuffer(buffer, true, 1) : getBusBuffer(buffer, true, 0);
        if ((int)mono.size() < n)
            mono.resize((size_t)n);   /* (only if the host breaks its promise of the block size) */
        const int ch = in.getNumChannels();
        for (int i = 0; i < n; ++i) {
            float s = 0.0f;
            for (int c = 0; c < ch; ++c)
                s += in.getSample(c, i);
            mono[(size_t)i] = ch > 0 ? s / (float)ch : 0.0f;
        }
        int offs[16];
        const int found = detector.process(mono.data(), n, offs, 16);
        for (int i = 0; i < found; ++i)
            engine.hit(offs[i], 1.0f);
        levelDb = detector.levelDb();
    } else
        levelDb = -100.0f;

    events.clear();
    engine.run(events);
    std::sort(events.begin(), events.end(), [](const Event &a, const Event &b) { return a.offset != b.offset ? a.offset < b.offset : a.lane < b.lane; });

    /* ---- out: what came in passes on (the kick's notes reach the drum machine), the curves join it */
    out.clear();
    for (const auto m : midi)
        out.addEvent(m.getMessage(), m.samplePosition);
    const double msPerSample = 1000.0 / sr, late = (double)n * msPerSample;
    for (const auto &e : events) {
        const auto msg = juce::MidiMessage::controllerEvent(e.channel, e.cc, e.value);
        const int s = engine.lanes[(size_t)e.lane].port;
        if (s > 0)
            direct.push(s, blockMs + late + e.offset * msPerSample, msg.getRawData()[0], msg.getRawData()[1], msg.getRawData()[2]);
        else
            out.addEvent(msg, e.offset);
    }
    midi.swapWith(out);

    /* ---- for the panel: every lane's value 200 times a second, and where the kicks fell */
    const double every = sr / 200.0;
    size_t ei = 0;
    const int seen = engine.kicksSeen;
    bool markKick = seen != lastKicks;
    lastKicks = seen;
    kicks = seen;
    for (double p = every - histAcc; p < (double)n; p += every) {
        while (ei < events.size() && events[ei].offset <= (int)p) {
            cur[(size_t)events[ei].lane] = (float)events[ei].value;
            ++ei;
        }
        const int w = (histPos.load() + 1) % kHist;
        for (int i = 0; i < kLanes; ++i)
            hist[(size_t)i][(size_t)w] = engine.lanes[(size_t)i].on ? cur[(size_t)i] : -1.0f;
        histKick[(size_t)w] = markKick;
        markKick = false;
        histPos = w;
    }
    for (; ei < events.size(); ++ei)
        cur[(size_t)events[ei].lane] = (float)events[ei].value;
    histAcc = std::fmod(histAcc + (double)n, every);
    for (int i = 0; i < kLanes; ++i)
        laneNow[(size_t)i] = engine.now[(size_t)i];
    predicted = engine.predictedSteps();
}

/* ============================================================================ message thread === */
void Pump3Processor::messageThreadWork()
{
    /* KNOB FOLLOW: the knob turned on the device becomes the lane's REST */
    for (int i = 0; i < kLanes; ++i) {
        const int v = restPending[(size_t)i].load();
        if (v < 0)
            continue;
        if ((int)value(lid(i, "rest")) != v)
            setParam(lid(i, "rest"), (float)v);
        else
            restPending[(size_t)i] = -1;
    }
    const int ln = learnt.exchange(-1);
    if (ln >= 0)
        setParam("note", (float)ln);
    /* ports that could not be opened: tried again now and then (a cable plugged in, the DAW let go) */
    if (++retryCount >= 45) {
        retryCount = 0;
        if (!direct.failed.isEmpty())
            rigChanged(true);
    }
}

void Pump3Processor::setChannel(int lane, int ch)
{
    channel[(size_t)lane] = juce::jlimit(1, 16, ch);
}

void Pump3Processor::setPort(int lane, const juce::String &port)
{
    rig[(size_t)lane].port = port;
    rigChanged();
}

void Pump3Processor::rigChanged(bool retry)
{
    juce::StringArray ports;
    for (auto &r : rig)
        ports.add(r.port);
    direct.use(ports, retry);
    for (int i = 0; i < kLanes; ++i)
        slot[(size_t)i] = direct.slotOf(rig[(size_t)i].port);
}

juce::String Pump3Processor::applySync0p()
{
    auto lat = link::sync0pLatencies();
    if (lat.isEmpty())
        return "No SYNC0P measurements found. Measure your rig in SYNC0P first.";
    juce::StringArray ports;
    for (auto &l : lat)
        ports.add(l.port);
    double kickLat = 0.0;
    juce::String note;
    if ((int)value("source") != SRC_AUDIO) {
        const int ki = link::match(ports, kickDevice);
        if (ki >= 0)
            kickLat = lat[ki].latencyMs;
        else
            note = " (kick from the DAW)";
    }
    int done = 0;
    for (int i = 0; i < kLanes; ++i) {
        const int m = link::match(ports, rig[(size_t)i].port, rig[(size_t)i].name);
        if (m < 0)
            continue;
        const double tms = juce::jlimit(-50.0, 100.0, kickLat - lat[m].latencyMs);
        setParam(lid(i, "timing"), (float)(std::round(tms * 10.0) / 10.0));
        ++done;
    }
    if (done == 0)
        return "SYNC0P knows none of these lanes. Name them like your MIDI ports, or pick their port.";
    return "SYNC0P: " + juce::String(done) + (done == 1 ? " lane" : " lanes") + " timed" + note + ".";
}

/* ============================================================================ presets === */
juce::File Pump3Processor::presetFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("SWTD AUDIO").getChildFile("PUMP3 Presets");
}

void Pump3Processor::loadUserPresets()
{
    userPresets.clear();
    auto files = presetFolder().findChildFiles(juce::File::findFiles, false, "*.pump3");
    files.sort();
    for (auto &f : files)
        if (auto x = juce::XmlDocument::parse(f)) {
            Preset p;
            if (fromXml(*x, p))
                userPresets.push_back(p);
        }
}

int Pump3Processor::getNumPrograms() { return (int)factoryPresets().size() + (int)userPresets.size(); }

const juce::String Pump3Processor::getProgramName(int i)
{
    const int nf = (int)factoryPresets().size();
    if (i >= 0 && i < nf)
        return factoryPresets()[(size_t)i].name;
    if (i >= nf && i < getNumPrograms())
        return userPresets[(size_t)(i - nf)].name;
    return {};
}

void Pump3Processor::setCurrentProgram(int i)
{
    const int nf = (int)factoryPresets().size();
    if (i < 0 || i >= getNumPrograms())
        return;
    current = i;
    const Preset &p = i < nf ? factoryPresets()[(size_t)i] : userPresets[(size_t)(i - nf)];
    applyPreset(p, p.name);
}

void Pump3Processor::stepPreset(int d)
{
    const int n = getNumPrograms();
    if (n > 0)
        setCurrentProgram(((current + d) % n + n) % n);
}

void Pump3Processor::applyPreset(const Preset &p, const juce::String &name)
{
    for (int i = 0; i < kLanes; ++i) {
        const auto &s = p.lanes[(size_t)i];
        setParam(lid(i, "target"), (float)s.target);
        setParam(lid(i, "cc"), (float)s.cc);
        setParam(lid(i, "depth"), s.depth * 100.0f);
        setParam(lid(i, "mode"), (float)s.mode);
        setParam(lid(i, "shape"), (float)s.shape);
        setParam(lid(i, "tension"), s.tension * 100.0f);
        setParam(lid(i, "attack"), s.attackMs);
        setParam(lid(i, "hold"), s.holdMs);
        setParam(lid(i, "sync"), s.sync ? 1.0f : 0.0f);
        setParam(lid(i, "release"), s.release);
        setParam(lid(i, "velo"), s.velo * 100.0f);
    }
    for (int s = 0; s < kSteps; ++s)
        setParam("step" + juce::String(s + 1), p.grid[(size_t)s] ? 1.0f : 0.0f);
    currentName = name;
    loaded = currentSound();
}

Preset Pump3Processor::currentSound()
{
    Preset p;
    p.name = currentName;
    for (int i = 0; i < kLanes; ++i) {
        auto &s = p.lanes[(size_t)i];
        s.target = (int)value(lid(i, "target"));
        s.cc = (int)value(lid(i, "cc"));
        s.depth = value(lid(i, "depth")) / 100.0f;
        s.mode = (int)value(lid(i, "mode"));
        s.shape = (int)value(lid(i, "shape"));
        s.tension = value(lid(i, "tension")) / 100.0f;
        s.attackMs = value(lid(i, "attack"));
        s.holdMs = value(lid(i, "hold"));
        s.sync = value(lid(i, "sync")) > 0.5f;
        s.release = value(lid(i, "release"));
        s.velo = value(lid(i, "velo")) / 100.0f;
    }
    for (int s = 0; s < kSteps; ++s)
        p.grid[(size_t)s] = value("step" + juce::String(s + 1)) > 0.5f;
    return p;
}

bool Pump3Processor::edited()
{
    auto a = toXml(currentSound()), b = toXml(loaded);
    a.setAttribute("name", "");
    b.setAttribute("name", "");
    return !a.isEquivalentTo(&b, true);
}

bool Pump3Processor::saveUserPreset(const juce::String &nameIn)
{
    auto name = nameIn.trim().toUpperCase().substring(0, 28);
    if (name.isEmpty())
        return false;
    auto folder = presetFolder();
    folder.createDirectory();
    Preset p = currentSound();
    p.name = name;
    auto file = folder.getChildFile(juce::File::createLegalFileName(name) + ".pump3");
    if (!toXml(p).writeTo(file))
        return false;
    loadUserPresets();
    currentName = name;
    loaded = p;
    for (int i = 0; i < getNumPrograms(); ++i)
        if (i >= (int)factoryPresets().size() && getProgramName(i) == name)
            current = i;
    return true;
}

int Pump3Processor::importFolder(const juce::File &folder)
{
    int n = 0;
    auto dest = presetFolder();
    dest.createDirectory();
    for (auto &f : folder.findChildFiles(juce::File::findFiles, true, "*.pump3"))
        if (auto x = juce::XmlDocument::parse(f)) {
            Preset p;
            if (fromXml(*x, p) && f.copyFileTo(dest.getChildFile(f.getFileName())))
                ++n;
        }
    loadUserPresets();
    return n;
}

/* ============================================================================ the state === */
void Pump3Processor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = params.copyState();
    juce::ValueTree r("RIG");
    for (int i = 0; i < kLanes; ++i) {
        juce::ValueTree l("LANE");
        l.setProperty("name", rig[(size_t)i].name, nullptr);
        l.setProperty("port", rig[(size_t)i].port, nullptr);
        l.setProperty("channel", channel[(size_t)i].load(), nullptr);
        r.appendChild(l, nullptr);
    }
    r.setProperty("kickDevice", kickDevice, nullptr);
    r.setProperty("preset", currentName, nullptr);
    r.setProperty("program", current, nullptr);
    r.setProperty("loaded", toXml(loaded).toString(juce::XmlElement::TextFormat().singleLine()), nullptr);
    r.setProperty("uiScale", uiScaleSet ? (double)uiScale.load() : 0.0, nullptr);
    state.removeChild(state.getChildWithName("RIG"), nullptr);
    state.appendChild(r, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void Pump3Processor::setStateInformation(const void *data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(params.state.getType()))
        return;
    auto state = juce::ValueTree::fromXml(*xml);
    auto r = state.getChildWithName("RIG");
    if (r.isValid()) {
        for (int i = 0; i < kLanes && i < r.getNumChildren(); ++i) {
            auto l = r.getChild(i);
            rig[(size_t)i].name = l.getProperty("name", ROLE[i]).toString();
            rig[(size_t)i].port = l.getProperty("port", "").toString();
            channel[(size_t)i] = juce::jlimit(1, 16, (int)l.getProperty("channel", i + 1));
        }
        kickDevice = r.getProperty("kickDevice", "").toString();
        currentName = r.getProperty("preset", currentName).toString();
        current = juce::jlimit(0, juce::jmax(0, getNumPrograms() - 1), (int)r.getProperty("program", 0));
        if (auto lx = juce::XmlDocument::parse(r.getProperty("loaded", "").toString()))
            fromXml(*lx, loaded);
        const double s = r.getProperty("uiScale", 0.0);
        if (s > 0.1) {
            uiScale = (float)s;
            uiScaleSet = true;
        }
    }
    params.replaceState(state);
    /* (replaceState leaves a parameter alone when its saved value equals its current one after rounding - an on / off
     * parameter at 0.7 stays at 0.7 though 1 was saved: every one set to exactly what was saved) */
    for (auto *ap : getParameters())
        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(ap)) {
            auto pt = state.getChildWithProperty("id", rp->getParameterID());
            if (!pt.isValid() || !pt.hasProperty("value"))
                continue;
            const float want = rp->convertTo0to1((float)(double)pt.getProperty("value"));
            if (std::fabs(rp->getValue() - want) > 1.0e-6f)
                rp->setValueNotifyingHost(want);
        }
    for (auto &p : restPending)
        p = -1;
    rigChanged();
    resetPending = true;
}

juce::AudioProcessorEditor *Pump3Processor::createEditor() { return new Pump3Editor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new Pump3Processor(); }
