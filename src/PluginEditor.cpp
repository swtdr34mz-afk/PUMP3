/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
#include "PluginEditor.h"
#include "Links.h"
#include "WindowSize.h"

namespace pui
{
Bar::Bar(Pump3Processor &p) : proc(p)
{
    /* PHONE: the phone remote's QR code */
    phone = proc.remote.makeButton(col::PRINT, juce::Colour(0xff16181e), swtd::remote::Remote::Style::hardware, font(15.0f, true));
    phone->setBounds(816, 7, 100, H - 14);
    addAndMakeVisible(*phone);
    kofi.setBounds(1494 - 8 - 26, (H - 26) / 2, 26, 26);
    addAndMakeVisible(kofi);
    timerCallback();
    startTimerHz(6);
}

juce::Rectangle<float> Bar::box(int b) const
{
    static const float X[NB][2] = {{14, 40}, {60, 40}, {110, 360}, {480, 80}, {580, 120}, {708, 100}, {1494, 44}, {1546, 44}};
    return {X[b][0], 7.0f, X[b][1], (float)H - 14.0f};
}

void Bar::say(const juce::String &s)
{
    msg = s;
    msgUntil = juce::Time::getMillisecondCounter() + 4000;
    repaint();
}

void Bar::timerCallback()
{
    int n = proc.getCurrentProgram();
    auto t = juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.presetName() + (proc.edited() ? "  *" : "");
    /* (the other tools, now and then: whether their files are there) */
    static int tick = 0;
    if (brainDevices < 0 || ++tick % 12 == 0) {
        brainDevices = pump::link::br41nrodDevices().size();
        syncThere = pump::link::sync0pFile().existsAsFile();
    }
    if (t != shown || (msg.isNotEmpty() && juce::Time::getMillisecondCounter() > msgUntil)) {
        if (juce::Time::getMillisecondCounter() > msgUntil)
            msg.clear();
        shown = t;
        repaint();
    }
}

void Bar::paint(juce::Graphics &g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff15171a), 0, 0, juce::Colour(0xff0b0c0e), 0, (float)H, false));
    g.fillAll();
    g.setColour(juce::Colour(0xff00d4ff).withAlpha(0.35f));
    g.fillRect(0.0f, (float)H - 1.0f, (float)getWidth(), 1.0f);
    auto mouse = getMouseXYRelative().toFloat();
    for (int b = 0; b < NB; ++b) {
        auto r = box(b);
        bool over = isMouseOver() && r.contains(mouse);
        if (b == B_PRESET) {
            g.setColour(juce::Colour(0xff16181e));
            g.fillRoundedRectangle(r, 5.0f);
            g.setColour(juce::Colour(0xff00d4ff).withAlpha(over ? 0.8f : 0.45f));
            g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.2f);
            g.setColour(col::AMBER);
            g.setFont(lcdFont(22.0f));
            g.drawFittedText(shown, r.reduced(14, 0).withTrimmedRight(20).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            g.setColour(col::AMBER.darker(0.5f));
            g.setFont(font(15.0f, true));
            g.drawText(juce::String::fromUTF8("\xe2\x96\xbe"), r.removeFromRight(28.0f), juce::Justification::centred);
            continue;
        }
        g.setColour(juce::Colour(0xff00d4ff).withAlpha(over ? 0.14f : 0.05f));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0xff00d4ff).withAlpha(over ? 0.9f : 0.5f));
        g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.2f);
        juce::String t = b == B_PREV ? juce::String::fromUTF8("\xe2\x97\x80") : b == B_NEXT ? juce::String::fromUTF8("\xe2\x96\xb6")
                         : b == B_SAVE ? "SAVE" : b == B_BRAIN ? "BR41NROD" : b == B_SYNC ? "SYNC0P" : b == B_SMALLER ? "A-" : "A+";
        auto tr = r;
        if (b == B_BRAIN || b == B_SYNC) {
            /* a lamp: lit when that tool's file is there */
            bool on = b == B_BRAIN ? brainDevices > 0 : syncThere;
            auto lamp = juce::Rectangle<float>(7.0f, 7.0f).withCentre({r.getX() + 13.0f, r.getCentreY()});
            g.setColour(on ? juce::Colour(0xffc04dff) : juce::Colour(0xff2a2d33));
            g.fillEllipse(lamp);
            tr = r.withTrimmedLeft(16.0f);
        }
        g.setColour(col::PRINT);
        g.setFont(font(16.0f, true));
        g.drawFittedText(t, tr.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
    g.setFont(font(14.5f, false));
    if (msg.isNotEmpty()) {
        g.setColour(col::AMBER);
        g.drawFittedText(msg, juce::Rectangle<int>(934, 0, 548, H), juce::Justification::centredLeft, 1, 0.85f);
    } else {
        g.setColour(juce::Colour(0xff8b958f));
        g.drawFittedText(juce::String::fromUTF8("click a section's name to zoom in  \xc2\xb7  right click a knob: MIDI learn"), juce::Rectangle<int>(934, 0, 548, H),
                         juce::Justification::centredLeft, 1, 0.85f);
    }
}

void Bar::presetMenu()
{
    juce::PopupMenu m;
    const int cur = proc.getCurrentProgram();
    const int nf = (int)pump::factoryPresets().size();
    m.addSectionHeader("FACTORY");
    for (int i = 0; i < nf; ++i)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(i), true, cur == i);
    m.addSeparator();
    m.addSectionHeader("YOURS");
    if (proc.userPresets.empty())
        m.addItem(-1, "(none yet: SAVE makes one)", false);
    for (int i = nf; i < proc.getNumPrograms(); ++i)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(i), true, cur == i);
    m.addSeparator();
    m.addItem(10000, "Save as...");
    m.addItem(10001, "Import a folder of presets...");
    m.addItem(10002, "Open the presets folder");
    m.addItem(10003, "Read the presets folder again");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(box(B_PRESET).toNearestInt())),
                    [this, here = juce::Component::SafePointer<juce::Component>(this)](int r) {
                        if (r == 0 || here == nullptr) return;   /* (nothing chosen, or the window was closed under the open menu: this is gone) */
                        if (r == 10000)
                            saveDialog();
                        else if (r == 10001) {
                            chooser = std::make_unique<juce::FileChooser>("A folder with PUMP3 presets (.pump3)",
                                                                          juce::File::getSpecialLocation(juce::File::userHomeDirectory));
                            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                                 [this](const juce::FileChooser &fc) {
                                                     auto f = fc.getResult();
                                                     if (f.isDirectory()) {
                                                         int n = proc.importFolder(f);
                                                         say(juce::String(n) + (n == 1 ? " preset" : " presets") + " imported");
                                                     }
                                                 });
                        } else if (r == 10002) {
                            auto f = Pump3Processor::presetFolder();
                            f.createDirectory();
                            f.startAsProcess();
                        } else if (r == 10003)
                            proc.loadUserPresets();
                        else if (r >= 1)
                            proc.setCurrentProgram(r - 1);
                        timerCallback();
                    });
}

void Bar::saveDialog()
{
    dialog = std::make_unique<juce::AlertWindow>("SAVE PRESET", "How all eight lanes pump (not your rig: names, channels, outputs, timing stay):",
                                                 juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor("name", proc.presetName(), "Name:");
    dialog->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([this](int r) {
        if (r == 1 && dialog != nullptr) {
            auto name = dialog->getTextEditorContents("name");
            if (proc.saveUserPreset(name))
                say("Saved: " + name.trim().toUpperCase());
            else
                say("Could not save into " + Pump3Processor::presetFolder().getFullPathName());
        }
        timerCallback();
    }), false);
}

void Bar::brainMenu()
{
    auto devs = pump::link::br41nrodDevices();
    juce::PopupMenu m;
    m.addSectionHeader("BR41NROD");
    if (devs.isEmpty()) {
        m.addItem(-1, "No BR41NROD rig found on this computer", false);
        m.addItem(-1, "(BR41NROD keeps it in the SWTD AUDIO settings folder)", false);
    } else {
        m.addItem(1, "Fill the lanes with my rig (" + juce::String(juce::jmin(devs.size(), pump::kLanes)) + " devices, in order)");
        m.addSeparator();
        for (auto &d : devs)
            m.addItem(-1, d.port + "   CH " + juce::String(d.channel) + "   " + d.role, false);
    }
    m.addSeparator();
    m.addItem(2, "Open the SWTD AUDIO folder");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(box(B_BRAIN).toNearestInt())),
                    [this, devs](int r) {
                        if (r == 1) {
                            /* the drum machines are where the kick comes from: the lanes get the others first */
                            juce::Array<pump::link::Device> list;
                            for (auto &d : devs)
                                if (!d.role.containsIgnoreCase("drum"))
                                    list.add(d);
                            for (auto &d : devs)
                                if (d.role.containsIgnoreCase("drum"))
                                    list.add(d);
                            int i = 0;
                            for (; i < pump::kLanes && i < list.size(); ++i) {
                                proc.rig[(size_t)i].name = list[i].port.substring(0, 24);
                                proc.setChannel(i, list[i].channel);
                                if (proc.rig[(size_t)i].port.isNotEmpty())
                                    proc.setPort(i, list[i].port);
                                proc.setParam(Pump3Processor::lid(i, "on"), list[i].role.containsIgnoreCase("drum") ? 0.0f : 1.0f);
                            }
                            for (; i < pump::kLanes; ++i)
                                proc.setParam(Pump3Processor::lid(i, "on"), 0.0f);
                            say("Lanes filled from BR41NROD (drum machines last, off)");
                        } else if (r == 2) {
                            auto f = pump::link::settingsFolder();
                            f.createDirectory();
                            f.startAsProcess();
                        }
                    });
}

void Bar::syncMenu()
{
    auto lat = pump::link::sync0pLatencies();
    juce::PopupMenu m;
    m.addSectionHeader("SYNC0P");
    m.addItem(1, "Time every lane from SYNC0P's measurements", !lat.isEmpty());
    if (lat.isEmpty())
        m.addItem(-1, "(no measurements yet: measure your rig in SYNC0P)", false);
    juce::PopupMenu kick;
    kick.addItem(100, "The DAW (a sample, no delay)", true, proc.kickDevice.isEmpty());
    for (int i = 0; i < lat.size(); ++i)
        kick.addItem(200 + i, lat[i].port + "   (" + juce::String(lat[i].latencyMs, 1) + " ms)", true, proc.kickDevice == lat[i].port);
    m.addSubMenu("The kick plays on", kick);
    m.addSeparator();
    for (auto &l : lat)
        m.addItem(-1, l.port + "   " + juce::String(l.latencyMs, 1) + " ms late", false);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(box(B_SYNC).toNearestInt())),
                    [this, lat](int r) {
                        if (r == 1)
                            say(proc.applySync0p());
                        else if (r == 100)
                            proc.kickDevice.clear();
                        else if (r >= 200 && r - 200 < lat.size())
                            proc.kickDevice = lat[r - 200].port;
                    });
}

void Bar::mouseDown(const juce::MouseEvent &e)
{
    int b = -1;
    for (int i = 0; i < NB; ++i)
        if (box(i).contains(e.position))
            b = i;
    switch (b) {
    case B_PREV: proc.stepPreset(-1); break;
    case B_NEXT: proc.stepPreset(1); break;
    case B_PRESET: presetMenu(); break;
    case B_SAVE: saveDialog(); break;
    case B_BRAIN: brainMenu(); break;
    case B_SYNC: syncMenu(); break;
    case B_SMALLER: if (onSize) onSize(-0.1f); break;
    case B_BIGGER: if (onSize) onSize(0.1f); break;
    default: break;
    }
    timerCallback();
    repaint();
}
} // namespace pui

Pump3Editor::Pump3Editor(Pump3Processor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(holder);
    holder.addAndMakeVisible(panel);
    panel.say = [this](const juce::String &s) { bar.say(s); };
    zoom = std::make_unique<szoom::Driver>(holder, panel, (float)pui::Panel::W, (float)pui::Panel::H, pui::col::AMBER, pui::col::PRINT, &panel.sharp);
    zoom->setSections(panel.zoomSections());
    const double W = pui::Panel::W, H = pui::Panel::H + pui::Bar::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    /* the very first time: its own size, smaller where that takes too much of the screen (there is a DAW behind it) */
    const double first = juce::jlimit(0.4, fit, juce::jmin(1.0, area.getWidth() * 0.78 / W, area.getHeight() * 0.74 / H));
    const double kept = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * fit), (int)(H * fit));
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(W / H);
    double s = keptSet ? kept : winsize::last("PUMP3", first);
    s = juce::jlimit(0.4, fit, s);
    bar.onSize = [this, fit](float d) {
        double sc = juce::jlimit(0.4, fit, (double)getWidth() / pui::Panel::W + d);
        setSize((int)std::lround(pui::Panel::W * sc), (int)std::lround((pui::Panel::H + pui::Bar::H) * sc));
    };
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
}

Pump3Editor::~Pump3Editor()
{
    winsize::remember("PUMP3", (double)proc.uiScale.load());
    zoom.reset();
}

void Pump3Editor::resized()
{
    float s = (float)getWidth() / (float)pui::Panel::W;
    int barH = (int)std::lround(pui::Bar::H * s);
    bar.setTransform(juce::AffineTransform::scale(s));
    bar.setBounds(0, 0, pui::Panel::W, pui::Bar::H);
    holder.setBounds(0, barH, getWidth(), juce::jmax(1, getHeight() - barH));
    panel.setBounds(0, 0, pui::Panel::W, pui::Panel::H);
    if (zoom)
        zoom->resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("PUMP3", (double)s);
}
