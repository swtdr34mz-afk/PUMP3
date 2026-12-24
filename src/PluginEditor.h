/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
/* The window: the bar on top (presets back / next, their list - a click -, SAVE, BR41NROD, SYNC0P, PHONE, a line
 * for what just happened, the size A- / A+) and the panel (ui/Panel.h) under it, scaled to the window's width. The
 * window keeps its shape; its size is kept with the project and as the start for new instances; the very first time
 * it opens as large as the screen allows. Section zoom: a click on a section's name. */
#pragma once
#include "PluginProcessor.h"
#include "SwtdKofi.h"   /* (a copy of swtd-common's) */
#include "SectionZoom.h"
#include "ui/Panel.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "SwtdPicture.h"

namespace pui
{
class Bar : public juce::Component, private juce::Timer
{
public:
    static constexpr int H = 46;
    explicit Bar(Pump3Processor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
    std::function<void(float)> onSize;
    void say(const juce::String &s);

private:
    enum { B_PREV, B_NEXT, B_PRESET, B_SAVE, B_BRAIN, B_SYNC, B_SMALLER, B_BIGGER, NB };
    juce::Rectangle<float> box(int b) const;
    void timerCallback() override;
    void presetMenu();
    void saveDialog();
    void brainMenu();
    void syncMenu();
    Pump3Processor &proc;
    juce::String shown, msg;
    juce::uint32 msgUntil = 0;
    int brainDevices = -1;
    bool syncThere = false;
    std::unique_ptr<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::Component> phone;
    swtd::KofiButton kofi;   /* in front of A- */
};
} // namespace pui

class Pump3Editor : public juce::AudioProcessorEditor
{
public:
    explicit Pump3Editor(Pump3Processor &);
    ~Pump3Editor() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0c1111)); }
    void resized() override;
    pui::Panel &getPanel() { return panel; }
    szoom::Driver &getZoom() { return *zoom; }

private:
    Pump3Processor &proc;
    juce::SharedResourcePointer<pui::Shared> shared;
    pui::Bar bar{proc};
    juce::Component holder;
    pui::Panel panel;
    std::unique_ptr<szoom::Driver> zoom;
    juce::TooltipWindow tips{this, 700};
    bool sized = false;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
};
