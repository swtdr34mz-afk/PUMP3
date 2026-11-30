/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
/* PUMP3 - the processor. An audio effect that passes its audio through untouched and listens: to a MIDI note (the
 * kick), to the kick's audio (the main input, or the "Kick" side-chain when it is connected), or to its own step
 * pattern on the beat. For every device (a lane) it sends a volume or filter curve as MIDI CC: through the DAW (the
 * plugin's MIDI out, on the lane's channel) or straight to a hardware port.
 *
 * The beat comes from the DAW when it plays, else from MIDI clock coming in (BR41NROD's, a drum machine's), else from
 * PUMP3's own clock (RUN, for GRID in the standalone).
 *
 * The rig (each lane's name, channel, output, and the kick's device for SYNC0P) is kept with the project, not in the
 * presets. The sound of the pump is in parameters (automation, MIDI learn: a right click on any knob). */
#pragma once
#include "../core/Pump.h"
#include "DirectOut.h"
#include "Presets.h"
#include "SwtdRemote.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>

class Pump3Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    Pump3Processor();
    ~Pump3Processor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PUMP3"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    /* the presets: the factory's, then the user's (Documents/SWTD AUDIO/PUMP3 Presets) */
    int getNumPrograms() override;
    int getCurrentProgram() override { return current; }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    static juce::File presetFolder();
    void loadUserPresets();
    bool saveUserPreset(const juce::String &name);
    int importFolder(const juce::File &folder);   /* *.pump3 copied in; returns how many */
    void stepPreset(int d);
    std::vector<pump::Preset> userPresets;
    juce::String presetName() const { return currentName; }
    bool edited();

    /* ---- the parameters */
    juce::AudioProcessorValueTreeState params;
    juce::RangedAudioParameter *param(const juce::String &id) { return params.getParameter(id); }
    float value(const juce::String &id) const { return params.getRawParameterValue(id)->load(); }
    void setParam(const juce::String &id, float plain);
    static juce::String lid(int lane, const char *what) { return "l" + juce::String(lane + 1) + what; }
    juce::String laneText(int lane, const char *what);   /* a parameter's value as text */

    /* ---- the rig (message thread) */
    struct Rig {
        juce::String name, port;   /* port: empty = through the DAW */
    };
    std::array<Rig, pump::kLanes> rig;
    std::array<std::atomic<int>, pump::kLanes> channel{};
    juce::String kickDevice;       /* (the kick's device in SYNC0P's list; empty: the DAW's own kick) */
    void setChannel(int lane, int ch);
    void setPort(int lane, const juce::String &port);
    void rigChanged(bool retry = false);
    bool portFailed(int lane) const { return rig[(size_t)lane].port.isNotEmpty() && !direct.isOpen(rig[(size_t)lane].port); }
    /* SYNC0P: every lane's TIMING from the measured latencies; returns a line for the user */
    juce::String applySync0p();
    /* (the timer's work on the message thread: KNOB FOLLOW, LEARN, ports tried again) */
    void messageThreadWork();

    /* ---- what the panel shows */
    static constexpr int kHist = 1024;   /* 200 values a second: about 5 seconds */
    std::array<std::array<std::atomic<float>, kHist>, pump::kLanes> hist{};
    std::array<std::atomic<bool>, kHist> histKick{};
    std::atomic<int> histPos{0};
    std::array<std::atomic<float>, pump::kLanes> laneNow{};
    std::atomic<int> kicks{0};
    std::atomic<float> levelDb{-100.0f};
    std::atomic<double> bpmNow{120.0}, ppqNow{0.0};
    std::atomic<int> beatFrom{0};   /* 0 none, 1 DAW, 2 MIDI CLOCK, 3 OWN */
    std::atomic<int> predicted{0};
    std::atomic<int> midiIn{0};
    std::atomic<bool> learning{false};
    std::atomic<float> uiScale{1.0f};
    bool uiScaleSet = false;
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

    swtd::remote::Remote remote{"PUMP3", juce::Colour(0xffe8963a), this};

private:
    juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void setupRemote();
    void timerCallback() override { messageThreadWork(); }
    void applyPreset(const pump::Preset &p, const juce::String &name);
    pump::Preset currentSound();
    void settingsToEngine(double bpm);
    /* the parameters' values, looked up once (the audio thread never searches them by name) */
    struct Raw {
        std::atomic<float> *amount, *bypass, *source, *note, *kickch, *threshold, *focus, *predict, *bpm, *run, *rate, *follow;
        std::array<std::atomic<float> *, pump::kSteps> step;
        struct Lane {
            std::atomic<float> *on, *target, *cc, *depth, *rest, *mode, *shape, *tension, *attack, *hold, *sync, *release, *timing, *velo;
        };
        std::array<Lane, pump::kLanes> lane;
    } raw{};

    pump::Engine engine;
    pump::Detector detector;
    pump::Clock clock;
    pump::DirectOut direct;
    std::vector<pump::Event> events;
    std::vector<float> mono;
    double sr = 48000.0, ownPpq = 0.0, histAcc = 0.0;
    std::array<float, pump::kLanes> cur{};
    std::array<std::atomic<int>, pump::kLanes> slot{};
    std::array<std::atomic<int>, pump::kLanes> restPending{};
    int lastKicks = 0, current = 0;
    juce::String currentName;
    pump::Preset loaded;              /* (the preset as loaded: edited() compares with it) */
    std::atomic<int> learnt{-1};
    int retryCount = 0;
    bool resetPending = true;
    juce::MidiBuffer out;
};
