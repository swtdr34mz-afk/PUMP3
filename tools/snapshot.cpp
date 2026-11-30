/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
/* Pump3Shot: the editor as PNGs without a window (for checking the panel's drawing), and the processor's self test.
 *   Pump3Shot --selftest
 *   Pump3Shot out.png [scale]            the whole window, and out-kick.png, out-pump.png, out-lanes1.png, out-lanes2.png
 *   Pump3Shot bench                      the GUI's speed (resize, zoom)
 *   Pump3Shot film <dir>                 the homepage's film as frames (ffmpeg makes the mp4) */
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "ui/Render.h"
#include <cstdio>

static int fails = 0;
static void check(bool ok, const char *what)
{
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        ++fails;
}

/* blocks of 256 at 48 kHz; kick: a MIDI note 36 every beat at 120 BPM (24000 samples), or a kick in the audio */
static void play(Pump3Processor &p, int blocks, bool midiKicks, bool audioKicks, juce::MidiBuffer *collect = nullptr, int64_t *sampleCounter = nullptr)
{
    juce::AudioBuffer<float> buf(2, 256);
    int64_t t = sampleCounter ? *sampleCounter : 0;
    for (int b = 0; b < blocks; ++b) {
        buf.clear();
        juce::MidiBuffer m;
        for (int i = 0; i < 256; ++i) {
            const int64_t s = t + i, ph = s % 24000;
            if (midiKicks && ph == 0)
                m.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8)110), i);
            if (audioKicks && ph < 6000) {
                float v = 0.8f * std::exp(-(float)ph / 2500.0f) * (float)std::sin(2.0 * 3.14159 * 50.0 * (double)ph / 48000.0);
                buf.setSample(0, i, v);
                buf.setSample(1, i, v);
            }
        }
        p.processBlock(buf, m);
        if (collect)
            for (const auto e : m)
                collect->addEvent(e.getMessage(), (int)(t + e.samplePosition));
        t += 256;
    }
    if (sampleCounter)
        *sampleCounter = t;
}

static int selftest()
{
    {
        Pump3Processor p;
        p.setPlayConfigDetails(2, 2, 48000.0, 256);
        p.prepareToPlay(48000.0, 256);
        juce::MidiBuffer got;
        play(p, 400, true, false, &got);
        int dips = 0, notes = 0, prev = 100, lowest = 127;
        for (const auto e : got) {
            const auto &m = e.getMessage();
            if (m.isNoteOn())
                ++notes;
            if (m.isController() && m.getChannel() == 1 && m.getControllerNumber() == 7) {
                if (m.getControllerValue() < prev && prev == 100)
                    ++dips;
                prev = m.getControllerValue();
                lowest = juce::jmin(lowest, m.getControllerValue());
            }
        }
        check(notes == 5, "MIDI: the kick's notes pass through");
        check(dips == 5, "MIDI: lane 1 (CC 7, channel 1) dips at every kick");
        check(lowest < 30, "MIDI: CLASSIC PUMP dips lane 1 deep");
        /* the other lanes on: channels 2..4; lanes 5..8 off: nothing on 5..8 */
        bool quiet = true;
        for (const auto e : got)
            if (e.getMessage().isController() && e.getMessage().getChannel() >= 5)
                quiet = false;
        check(quiet, "lanes switched off send nothing");

        /* the state: saved, loaded into another, saved again - the same */
        p.rig[2].name = "MINILOGUE";
        p.setChannel(2, 9);
        juce::MemoryBlock a, b;
        p.getStateInformation(a);
        Pump3Processor q;
        q.setStateInformation(a.getData(), (int)a.getSize());
        q.getStateInformation(b);
        check(a == b, "state: round trip");
        check(q.rig[2].name == "MINILOGUE" && q.channel[2].load() == 9, "state: the rig comes back");

        /* (pluginval's state test: an on / off parameter left between 0 and 1, the state restored - exactly) */
        {
            auto *st = q.param("step1");
            st->setValueNotifyingHost(0.69f);
            juce::MemoryBlock m1;
            q.getStateInformation(m1);
            st->setValueNotifyingHost(0.71f);
            q.setStateInformation(m1.getData(), (int)m1.getSize());
            check(std::fabs(st->getValue() - 1.0f) < 0.01f, "state: an on / off parameter restored exactly");
        }
        /* a preset changes the pump, not the rig */
        q.setCurrentProgram(4);
        check(q.rig[2].name == "MINILOGUE" && q.value("l3on") > 0.5f, "preset: the rig stays");
        check(q.presetName() == "TRANCE GATE" && !q.edited(), "preset: loaded, not edited");
        q.setParam("l1depth", 12.0f);
        check(q.edited(), "preset: a knob turned shows it edited");
    }
    {
        /* AUDIO: the kick on the input */
        Pump3Processor p;
        p.setPlayConfigDetails(2, 2, 48000.0, 256);
        p.prepareToPlay(48000.0, 256);
        p.setParam("source", 1.0f);
        juce::MidiBuffer got;
        play(p, 400, false, true, &got);
        int dips = 0, prev = 100;
        for (const auto e : got) {
            const auto &m = e.getMessage();
            if (m.isController() && m.getChannel() == 1 && m.getControllerNumber() == 7) {
                if (m.getControllerValue() < prev && prev == 100)
                    ++dips;
                prev = m.getControllerValue();
            }
        }
        check(dips == 5, "AUDIO: a dip for every kick in the audio");
    }
    {
        /* GRID on the own clock (RUN), TIMING -20 ms: early */
        Pump3Processor p;
        p.setPlayConfigDetails(2, 2, 48000.0, 256);
        p.prepareToPlay(48000.0, 256);
        p.setParam("source", 2.0f);
        p.setParam("bpm", 120.0f);
        p.setParam("run", 1.0f);
        p.setParam("l1timing", -20.0f);
        juce::MidiBuffer got;
        play(p, 400, false, false, &got);
        int first = -1, prev = 100;
        for (const auto e : got) {
            const auto &m = e.getMessage();
            if (m.isController() && m.getChannel() == 1 && m.getControllerNumber() == 7) {
                if (m.getControllerValue() < prev && prev == 100 && e.samplePosition > 1000 && first < 0)
                    first = e.samplePosition;
                prev = m.getControllerValue();
            }
        }
        check(std::abs(first - (24000 - 960)) < 60, "GRID: lane 1 dips 20 ms before the second beat");
    }
    {
        /* KNOB FOLLOW: the synth's own volume knob moves REST */
        Pump3Processor p;
        p.setPlayConfigDetails(2, 2, 48000.0, 256);
        p.prepareToPlay(48000.0, 256);
        juce::AudioBuffer<float> buf(2, 256);
        juce::MidiBuffer m;
        m.addEvent(juce::MidiMessage::controllerEvent(1, 7, 77), 10);
        p.processBlock(buf, m);
        p.messageThreadWork();
        check((int)p.value("l1rest") == 77, "KNOB FOLLOW: REST follows the synth's knob");
    }
    {
        /* the editor opened and closed a few times (no hang, nothing left behind) */
        Pump3Processor p;
        for (int i = 0; i < 3; ++i) {
            std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
            auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 0.5f);
            ed.reset();
        }
        check(true, "editor: opened and closed three times");
    }
    std::printf(fails ? "SELFTEST FAILED (%d)\n" : "SELFTEST OK\n", fails);
    return fails ? 1 : 0;
}

static bool writePng(const juce::Image &img, const juce::String &path)
{
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(path);
    f.deleteFile();
    juce::FileOutputStream os(f);
    return juce::PNGImageFormat().writeImageToStream(img, os);
}


/* the homepage's film: 16 s at 30 fps, 1280 x 792, four parts of 4 s (the rig, the kick, the lanes, the pump);
 * frames into dir as f0000.png ... */
static int filmFrames(Pump3Processor &proc, const juce::String &dir)
{
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile(dir);
    out.createDirectory();
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto *pe = dynamic_cast<Pump3Editor *>(ed.get());
    ed->setSize(pui::Panel::W, pui::Panel::H + pui::Bar::H);
    auto &pn = pe->getPanel();
    auto secs = pn.zoomSections();
    const float VW = 1280.0f, VH = 792.0f, BAR = (float)pui::Bar::H;
    auto cropFor = [&](int s) {
        if (s < 0)
            return juce::Rectangle<float>(0.0f, 0.0f, (float)pui::Panel::W, (float)(pui::Panel::H + pui::Bar::H));
        auto r = secs[(size_t)s].area.getUnion(secs[(size_t)s].tab).expanded(16.0f).translated(0.0f, BAR);
        /* (to the film's shape) */
        float w = r.getWidth(), h = r.getHeight();
        if (w / h > VW / VH)
            h = w * VH / VW;
        else
            w = h * VW / VH;
        return juce::Rectangle<float>(w, h).withCentre(r.getCentre());
    };
    juce::AudioBuffer<float> buf(2, 200);
    const int fps = 30, frames = 16 * fps;
    for (int f = 0; f < frames; ++f) {
        const float t = (float)f / (float)fps;
        /* what happens */
        if (f == 5 * fps)
            proc.setParam("step7", 1.0f), proc.setParam("step15", 1.0f);
        if (f == 6 * fps)
            proc.setParam("step11", 1.0f);
        if (f == 7 * fps)
            proc.setParam("step7", 0.0f), proc.setParam("step15", 0.0f), proc.setParam("step11", 0.0f);
        if (t >= 8.4f && t < 11.6f) {
            float k = (t - 8.4f) / 3.2f;
            proc.setParam("l1depth", 95.0f - 60.0f * std::sin(k * 3.14159f));
            pn.flash(0, "DEPTH  " + proc.param("l1depth")->getCurrentValueAsText());
        }
        if (f == (int)(9.6f * fps))
            proc.setParam("l2shape", 1.0f), pn.flash(1, "SHAPE  SMOOTH");
        if (f == (int)(10.6f * fps))
            proc.setParam("l4shape", 4.0f), pn.flash(3, "SHAPE  BOUNCE");
        if (t >= 12.3f && t < 15.7f) {
            float k = (t - 12.3f) / 3.4f;
            proc.setParam("amount", 100.0f - 65.0f * std::sin(k * 3.14159f));
        }
        for (int b = 0; b < 8; ++b) {
            juce::MidiBuffer m;
            buf.clear();
            proc.processBlock(buf, m);
        }
        pn.poll();
        const int part = juce::jlimit(0, 3, (int)(t / 4.0f));
        auto r = cropFor(part == 0 ? -1 : (part == 1 ? 0 : (part == 2 ? 2 : 1)));
        juce::Image img(juce::Image::RGB, (int)VW, (int)VH, true);
        {
            juce::Graphics g(img);
            g.fillAll(juce::Colour(0xff0c1111));
            const float z = VW / r.getWidth();
            g.addTransform(juce::AffineTransform::translation(-r.getX(), -r.getY()).scaled(z));
            ed->paintEntireComponent(g, true);
        }
        writePng(img, dir + "/f" + juce::String(f).paddedLeft('0', 4) + ".png");
    }
    std::printf("wrote %d frames into %s\n", frames, out.getFullPathName().toRawUTF8());
    return 0;
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && juce::String(argv[1]) == "--selftest")
        return selftest();

    Pump3Processor proc;
    proc.setPlayConfigDetails(2, 2, 48000.0, 256);
    proc.prepareToPlay(48000.0, 256);
    /* a rig that plays: GRID on its own clock, six lanes, a few names */
    proc.setCurrentProgram(1);
    const char *names[8] = {"SUB 37", "PROPHET 6", "MINILOGUE XD", "JUNO-60", "PEAK", "MS-20", "DRONE BOX", "VOCODER"};
    for (int i = 0; i < 8; ++i) {
        proc.rig[(size_t)i].name = names[i];
        proc.setParam(Pump3Processor::lid(i, "on"), i < 6 ? 1.0f : 0.0f);
    }
    proc.setParam("l3target", 2.0f);
    proc.setParam("l3mode", 1.0f);
    proc.setParam("l3rest", 40.0f);
    proc.setParam("l5timing", -8.5f);
    proc.setParam("source", 2.0f);
    proc.setParam("bpm", 126.0f);
    proc.setParam("run", 1.0f);
    int64_t t = 0;
    play(proc, 700, false, false, nullptr, &t);

    if (argc > 2 && juce::String(argv[1]) == "film")
        return filmFrames(proc, argv[2]);
    if (argc > 1 && juce::String(argv[1]) == "bench") {
        std::unique_ptr<juce::AudioProcessorEditor> be(proc.createEditor());
        auto &pn = dynamic_cast<Pump3Editor *>(be.get())->getPanel();
        auto frame = [&](float sc, juce::Rectangle<float> view) {
            juce::Image img(juce::Image::ARGB, juce::jmax(1, (int)(view.getWidth() * sc)), juce::jmax(1, (int)(view.getHeight() * sc)), true);
            juce::Graphics g(img);
            g.addTransform(juce::AffineTransform::translation(-view.getX(), -view.getY()).scaled(sc));
            auto t0 = juce::Time::getMillisecondCounterHiRes();
            pn.paintEntireComponent(g, true);
            return juce::Time::getMillisecondCounterHiRes() - t0;
        };
        const juce::Rectangle<float> all(0, 0, (float)pui::Panel::W, (float)pui::Panel::H);
        double first = frame(1.0f, all), worst = 0, sum = 0;
        for (int i = 0; i < 20; ++i) {
            double ms = frame(1.0f + 0.05f * (float)i, all);
            worst = juce::jmax(worst, ms), sum += ms;
        }
        std::printf("first paint %.0f ms; resize: avg %.0f ms, worst %.0f ms a frame\n", first, sum / 20, worst);
        {
            juce::Thread::sleep(400);
            frame(1.0f, all);
            double s2 = 0;
            for (int i = 0; i < 10; ++i)
                s2 += frame(1.0f, all);
            std::printf("a repaint at rest, the same size: %.1f ms\n", s2 / 10);
            auto sc = juce::Rectangle<float>(556, 48, 708, 272);
            double s3 = 0;
            for (int i = 0; i < 10; ++i)
                s3 += frame(1.0f, sc);
            std::printf("the scope alone: %.1f ms\n", s3 / 10);
        }
        juce::Thread::sleep(400);
        std::printf("resize at rest (made sharp again): %.0f ms\n", frame(1.95f, all));
        return 0;
    }

    juce::String out = argc > 1 ? argv[1] : "pump3.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(pui::Panel::W, pui::Panel::H + pui::Bar::H);
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
    bool ok = writePng(img, out);
    std::printf("%s %s (%dx%d)\n", ok ? "wrote" : "FAILED", out.toRawUTF8(), img.getWidth(), img.getHeight());
    /* every section, larger (as the section zoom shows it) */
    auto &pn = dynamic_cast<Pump3Editor *>(ed.get())->getPanel();
    const char *tag[4] = {"kick", "pump", "lanes1", "lanes2"};
    auto secs = pn.zoomSections();
    for (size_t i = 0; i < secs.size() && i < 4; ++i) {
        auto r = secs[i].area.getUnion(secs[i].tab).expanded(10.0f);
        const float z = juce::jmin(2.2f, 1500.0f / r.getWidth());
        juce::Image si(juce::Image::ARGB, (int)(r.getWidth() * z), (int)(r.getHeight() * z), true);
        juce::Graphics g(si);
        g.addTransform(juce::AffineTransform::translation(-r.getX(), -r.getY()).scaled(z));
        pn.paintEntireComponent(g, true);
        auto name = out.upToLastOccurrenceOf(".png", false, false) + "-" + tag[i] + ".png";
        writePng(si, name);
        std::printf("wrote %s\n", name.toRawUTF8());
    }
    ed.reset();
    return ok ? 0 : 1;
}
