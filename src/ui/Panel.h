/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
/* PUMP3's panel, 1600 x 940 units, drawn as a real rack unit (Render.h): a steel front powder coated in deep petrol
 * green, cream print, brushed aluminium rack ears with their screws. The static parts (the coat, the print, grime,
 * fingerprints, dust) are one picture, made again only when the size changes; knobs, switches, buttons, LEDs, the
 * displays, the name tapes and the scope are their own components above it.
 *
 *  - KICK (top left): where the kick comes from (a three-way switch: MIDI / AUDIO / GRID), the note and channel with
 *    LEARN, the audio's THRESHOLD and FOCUS with a level meter, the 16 GRID steps, the beat and its source, PREDICT.
 *  - PUMP (top right): the scope (every lane's curve over the last seconds, the kicks as ticks), AMOUNT, BYPASS,
 *    CC RATE (FAST for USB, DIN for 5-pin cables), KNOB FOLLOW.
 *  - LANES (below): eight devices. A strip of masking tape with the device's name (a click: rename, BR41NROD,
 *    channel, output), ON, the output, the target (VOLUME / EXPRESSION / CUTOFF / any CC) with the value right now,
 *    the shape, DUCK / LIFT, the release in beats or ms, and the knobs: DEPTH, REST, ATTACK, HOLD, RELEASE, TENSION,
 *    TIMING, VELOCITY.
 * A right click on any knob or switch opens the host's menu for its parameter (MIDI learn, automation). */
#pragma once
#include "../PluginProcessor.h"
#include "../SectionZoom.h"
#include "Render.h"
#include <map>
#include <tuple>

namespace pui
{
/* the fonts and the switches' pictures, shared by all open windows, let go with the last */
struct Shared {
    Shared();
    juce::Typeface::Ptr semi, bold, cond;
    std::map<std::tuple<int, int, int, int>, juce::Image> toggles;
};
juce::Font font(float size, bool bold = true);
juce::Font lcdFont(float size);

namespace col
{
/* the glass look (C0PYC4T / HERZRASEN): AMBER is the displays' lit colour (cyan here) */
const juce::Colour PRINT(0xffe9eef0), PRINT_SOFT(0xff8a929c), AMBER(0xff00d4ff), AMBER_DIM(0xff0c2a33), RED(0xffff5a4a),
    GREEN(0xff4dff9a), PETROL(0xff16181e), INK(0xff0a0b0d);
juce::Colour lane(int i);
} // namespace col

class Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1600, H = 940;
    explicit Panel(Pump3Processor &);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void poll();
    std::vector<szoom::Section> zoomSections() const;
    szoom::Sharp sharp;
    std::function<void(const juce::String &)> say;   /* (a line in the bar above) */

    struct Knob;
    struct Switch;
    struct Btn;
    struct Led;
    struct Lcd;
    struct Tape;
    struct Scope;
    struct Meter;

    void laneMenu(int lane, juce::Component *target);
    void outputMenu(int lane, juce::Component *target);
    void targetMenu(int lane, juce::Component *target);
    void rename(int lane);
    void flash(int lane, const juce::String &text);   /* a knob's value, shown in the lane's display a moment */

private:
    Pump3Processor &proc;
    juce::SharedResourcePointer<dfui::Workers> workers;
    juce::SharedResourcePointer<Shared> shared;
    juce::Image bg;
    float bgScale = 0.0f, lastDensity = 0.0f;
    bool wasMoving = false;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Knob *> knobs;
    std::vector<Switch *> switches;
    std::vector<Btn *> buttons;
    std::vector<Led *> leds;
    std::vector<Lcd *> lcds;
    std::vector<Tape *> tapes;
    Scope *scope = nullptr;
    Meter *meter = nullptr;
    std::array<juce::String, pump::kLanes> flashText;
    std::array<juce::uint32, pump::kLanes> flashUntil{};
    std::unique_ptr<juce::AlertWindow> dialog;

    void build();
    juce::Image makeBackground(juce::Rectangle<float> area, float sc);
    void timerCallback() override { poll(); }
    Knob *knob(const juce::String &id, float cx, float cy, float d, dfui::KnobStyle st, uint32_t seed, int lane = -1);
    Switch *toggle(const juce::String &id, int positions, float cx, float cy, uint32_t seed);

    template <typename T, typename... A> T *add(A &&...a)
    {
        auto p = std::make_unique<T>(std::forward<A>(a)...);
        T *raw = p.get();
        addAndMakeVisible(*raw);
        parts.push_back(std::move(p));
        return raw;
    }
};
} // namespace pui
