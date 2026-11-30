/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
#include "Panel.h"
#include "../Links.h"
#include "BinaryData.h"
#include <cmath>

using dfui::renderKnob;
using dfui::renderRectButton;
using dfui::shadowMargin;
using namespace pump;

namespace pui
{
/* The fonts: held while a window is open, let go with the last one - never in statics (FL Studio hung on closing,
 * waiting on the system's font service, when they lived until the library was unloaded). */
Shared::Shared()
    : semi(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize)),
      bold(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize)),
      cond(juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedBold_ttf, BinaryData::BarlowCondensedBold_ttfSize))
{
}

juce::Font font(float size, bool bold)
{
    juce::SharedResourcePointer<Shared> sh;
    return juce::Font(juce::FontOptions(bold ? sh->bold : sh->semi).withHeight(size));
}
juce::Font lcdFont(float size)
{
    juce::SharedResourcePointer<Shared> sh;
    return juce::Font(juce::FontOptions(sh->cond).withHeight(size));
}

juce::Colour col::lane(int i)
{
    static const juce::uint32 c[kLanes] = {0xfff2a541, 0xff79c9bf, 0xffe7816e, 0xffd3bf72, 0xff9fb2ee, 0xffd690c4, 0xff92d07e, 0xffe9e1cf};
    return juce::Colour(c[(i % kLanes + kLanes) % kLanes]);
}

namespace
{
constexpr float KNOB_ARC = 2.618f;   /* +-150 degrees */
/* the print's size, all in one place: at the window's first size on a laptop the smallest legends still come out at
 * about 9 - 10 pixels (Prophet-5-like readability) */
constexpr float PRINT = 1.14f;
/* the layout (panel units) */
constexpr float KX0 = 50.0f, KX1 = 520.0f, PX0 = 540.0f, PX1 = 1550.0f, TOP = 22.0f, TOP_BOTTOM = 330.0f;
constexpr float LY0 = 346.0f, LY1 = 892.0f, LW = 187.5f;
constexpr float ROWS[4] = {628.0f, 708.0f, 788.0f, 862.0f};
float laneX(int i) { return KX0 + LW * (float)i; }
float physScale(juce::Graphics &g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }

void text(juce::Graphics &g, const juce::String &s, float cx, float cy, float size, juce::Colour c, bool bold = true, float w = 160.0f,
          juce::Justification j = juce::Justification::centred)
{
    size *= PRINT;
    g.setColour(c);
    g.setFont(font(size, bold));
    /* (cx: the text's centre - or its left edge when left-justified, its right edge when right-justified) */
    float x = j.testFlags(juce::Justification::left) ? cx : (j.testFlags(juce::Justification::right) ? cx - w : cx - w * 0.5f);
    auto r = juce::Rectangle<float>(x, cy - size, w, size * 2.0f);
    g.drawFittedText(s, r.toNearestInt(), j, 1, 0.8f);
}

void openHostMenu(juce::Component &c, juce::RangedAudioParameter *p)
{
    if (auto *ed = c.findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto *ctx = ed->getHostContext())
            if (auto menu = ctx->getContextMenuForParameter(p))
                menu->showNativeMenu(ed->getMouseXYRelative());
}
} // namespace

/* ========================================================================================= Knob === */
struct Panel::Knob : juce::Component, juce::SettableTooltipClient
{
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    float d;
    dfui::KnobStyle style;
    uint32_t seed;
    float value = 0.0f, dragStart = 0.0f;
    int dragY = 0;
    juce::Image cache;
    float cacheAngle = -100.0f, cacheScale = 0.0f;
    std::function<void()> touched;

    Knob(juce::RangedAudioParameter *p, float cx, float cy, float dia, dfui::KnobStyle st, uint32_t sd) : param(p), d(dia), style(st), seed(sd)
    {
        float m = shadowMargin(d);
        setBounds(juce::Rectangle<float>(cx - d * 0.5f - m, cy - d * 0.5f - m, d + 2 * m, d + 2 * m).getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            value = param->convertTo0to1(v);
            repaint();
        });
        att->sendInitialUpdate();
        setTooltip(param->getName(60) + " - drag, wheel; double click: default; right click: MIDI learn");
    }
    float angle() const { return (value * 2.0f - 1.0f) * KNOB_ARC; }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        float a = angle();
        if (dfui::stale(cache, cacheScale, density) || std::fabs(a - cacheAngle) > 0.004f) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderKnob(d, style, seed, sc, a);
            cacheAngle = a;
            cacheScale = sc;
        }
        float m = shadowMargin(d);
        g.drawImage(cache, juce::Rectangle<float>(0, 0, d + 2 * m, d + 2 * m).withCentre(getLocalBounds().toFloat().getCentre()));
    }
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.6f; }
    void show()
    {
        if (touched)
            touched();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            openHostMenu(*this, param);   /* (the host's menu: MIDI learn, automation - never a change of value) */
            return;
        }
        dragStart = value;
        dragY = e.getScreenY();
        att->beginGesture();
        show();
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        float range = e.mods.isShiftDown() ? 900.0f : 220.0f;
        float v = juce::jlimit(0.0f, 1.0f, dragStart + (float)(dragY - e.getScreenY()) / range);
        att->setValueAsPartOfGesture(param->convertFrom0to1(v));
        show();
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            att->endGesture();
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) {
            att->setValueAsCompleteGesture(param->convertFrom0to1(param->getDefaultValue()));
            show();
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        const int steps = param->getNumSteps();
        float step = steps > 1 && steps < 200 ? 1.0f / (float)(steps - 1) : 0.02f;
        float v = juce::jlimit(0.0f, 1.0f, value + (w.deltaY > 0 ? step : -step) * (steps > 1 && steps < 200 ? 1.0f : std::fabs(w.deltaY) * 5.0f));
        att->setValueAsCompleteGesture(param->convertFrom0to1(v));
        show();
    }
};

/* ======================================================================================= Switch === */
/* a bat-handle toggle (Render.h's traced chrome switch): a click on its upper or lower half moves it there; a
 * three-way one, on its middle, to the middle */
struct Panel::Switch : juce::Component
{
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    int n, pos = 0;
    uint32_t seed;
    bool invert;                  /* (an on / off parameter: up is on, as on hardware) */
    float shownScale = 0.0f;
    juce::SharedResourcePointer<Shared> shared;
    static constexpr float SIZE = 1.15f;
    Switch(juce::RangedAudioParameter *p, int positions, float cx, float cy, uint32_t sd)
        : param(p), n(positions), seed(sd), invert(dynamic_cast<juce::AudioParameterBool *>(p) != nullptr)
    {
        setBounds(juce::Rectangle<float>(cx - 24.0f, cy - 32.0f, 48.0f, 64.0f).getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            pos = juce::jlimit(0, n - 1, (int)std::lround(param->convertTo0to1(v) * (float)(n - 1)));
            if (invert)
                pos = n - 1 - pos;
            repaint();
        });
        att->sendInitialUpdate();
    }
    void paint(juce::Graphics &g) override
    {
        const float want = dfui::bucket(juce::jmin(7.2f, physScale(g) * SIZE));
        if (shownScale <= 0.0f || !dfui::inMotion())
            shownScale = want;
        auto &img = picture(shownScale, pos, n, (int)(seed % 3u));
        auto c = getLocalBounds().toFloat().getCentre();
        g.drawImage(img, juce::Rectangle<float>(40.0f * SIZE, 54.0f * SIZE).withCentre(c.translated(0.0f, 5.0f * SIZE)));
    }
    const juce::Image &picture(float sc, int position, int positions, int variant)
    {
        auto &cache = shared->toggles;
        auto key = std::make_tuple((int)std::lround(sc * 20.0f), position, positions, variant);
        auto it = cache.find(key);
        if (it == cache.end())
            it = cache.emplace(key, dfui::renderToggle(sc, position, positions, variant, col::PETROL)).first;
        return it->second;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            openHostMenu(*this, param);
            return;
        }
        float y = e.position.y / (float)getHeight();
        int want = n == 3 ? (y < 0.38f ? 0 : (y > 0.62f ? 2 : 1)) : (y < 0.5f ? 0 : 1);
        if (want == pos && n == 2)
            want = 1 - pos;
        const int v = invert ? n - 1 - want : want;
        att->setValueAsCompleteGesture(param->convertFrom0to1((float)v / (float)(n - 1)));
    }
};

/* ====================================================================================== Buttons === */
/* a rubber button, lit through by its LED colour */
struct Panel::Btn : juce::Component, juce::SettableTooltipClient
{
    float w, h;
    uint32_t seed;
    juce::Colour ledColour = col::AMBER;
    std::function<float()> lit;
    std::function<void()> onDown;
    juce::RangedAudioParameter *param = nullptr;   /* (for the host's menu) */
    juce::String legend;                           /* (printed on the rubber) */
    juce::Image cache;
    float cacheLit = -1.0f, cacheScale = 0.0f, litNow = 0.0f;
    Btn(float cx, float cy, float bw, float bh, uint32_t sd) : w(bw), h(bh), seed(sd)
    {
        float m = shadowMargin(h) + h * 0.35f;
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - m, cy - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        float l = std::round(litNow * 10.0f) / 10.0f;
        if (dfui::stale(cache, cacheScale, density) || l != cacheLit) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderRectButton(w, h, seed, sc, ledColour, l * 0.85f, true);
            cacheLit = l;
            cacheScale = sc;
        }
        auto ctr = getLocalBounds().toFloat().getCentre();
        g.drawImage(cache, juce::Rectangle<float>((float)cache.getWidth() / cacheScale, (float)cache.getHeight() / cacheScale).withCentre(ctr));
        if (legend.isNotEmpty()) {
            g.setFont(font(h * 0.52f, true));
            g.setColour(litNow > 0.3f ? juce::Colour(0xff1a1510).withAlpha(0.85f) : col::PRINT.withAlpha(0.8f));
            g.drawText(legend, juce::Rectangle<float>(w, h).withCentre(ctr.translated(0.0f, -0.3f)), juce::Justification::centred, false);
        }
    }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) < w * 0.65f && std::fabs((float)y - c.y) < h * 0.8f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (param != nullptr)
                openHostMenu(*this, param);
            return;
        }
        if (onDown)
            onDown();
    }
    void update()
    {
        float l = lit ? lit() : 0.0f;
        if (std::fabs(l - litNow) > 0.05f) {
            litNow = l;
            repaint();
        }
    }
};

/* ========================================================================================== LEDs === */
struct Panel::Led : juce::Component
{
    std::function<float()> level;
    juce::Colour c;
    float shown = 0.0f, size;
    Led(float cx, float cy, juce::Colour colour, float d = 6.0f) : c(colour), size(d)
    {
        setBounds((int)(cx - d * 2.0f), (int)(cy - d * 2.0f), (int)(d * 4.0f), (int)(d * 4.0f));
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        auto ctr = getLocalBounds().toFloat().getCentre();
        auto r = juce::Rectangle<float>(size, size).withCentre(ctr);
        g.setColour(juce::Colour(0xff0b1212));
        g.fillEllipse(r.expanded(size * 0.25f));
        if (shown > 0.02f) {
            g.setColour(c.withAlpha(0.22f * shown));
            g.fillEllipse(r.expanded(size * 0.9f));
        }
        g.setColour(c.withMultipliedBrightness(0.22f).interpolatedWith(c, shown));
        g.fillEllipse(r);
        g.setColour(juce::Colours::white.withAlpha(0.2f + 0.5f * shown));
        g.fillEllipse(juce::Rectangle<float>(size * 0.3f, size * 0.24f).withCentre(ctr.translated(-size * 0.2f, -size * 0.22f)));
    }
    void update()
    {
        float l = level ? juce::jlimit(0.0f, 1.0f, level()) : 0.0f;
        if (std::fabs(l - shown) > 0.03f) {
            shown = l;
            repaint();
        }
    }
};

/* ======================================================================================= Displays === */
/* a small LCD behind smoked glass: amber, condensed type, one or two lines; a bar under the text if asked */
struct Panel::Lcd : juce::Component, juce::SettableTooltipClient
{
    std::function<juce::String()> line1, line2;
    std::function<float()> bar;            /* 0..1 a value bar on line 2 (and a tick at mark) */
    std::function<float()> mark;
    std::function<juce::Colour()> barColour;
    std::function<void(const juce::MouseEvent &)> click;
    std::function<void(int)> wheel;
    std::function<bool()> active;          /* (false: the lane is off - the display dims) */
    juce::String s1, s2;
    float b = -1.0f, mk = -1.0f;
    bool on = true;
    float size1 = 17.0f, size2 = 15.0f;
    juce::Justification just = juce::Justification::centredLeft;
    juce::Image glass;
    float glassScale = 0.0f;
    uint32_t seed;
    Lcd(juce::Rectangle<float> r, uint32_t sd) : seed(sd) { setBounds(r.getSmallestIntegerContainer()); }
    void paint(juce::Graphics &g) override
    {
        auto bnd = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xff060908));
        g.fillRoundedRectangle(bnd, 3.0f);
        auto win = bnd.reduced(2.5f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff17120c), win.getX(), win.getY(), juce::Colour(0xff0a0806), win.getX(), win.getBottom(), false));
        g.fillRoundedRectangle(win, 2.0f);
        auto in = win.reduced(7.0f, 2.0f);
        const bool two = line2 || bar;
        auto r1 = two ? in.removeFromTop(in.getHeight() * 0.5f) : in;
        const float dimA = on ? 1.0f : 0.38f;
        auto drawLine = [&](const juce::String &s, juce::Rectangle<float> r, float sz) {
            g.setFont(lcdFont(sz));
            g.setColour(col::AMBER.withAlpha(0.22f * dimA));
            g.drawFittedText(s, r.translated(0.0f, 0.6f).toNearestInt(), just, 1, 0.75f);
            g.setColour(col::AMBER.withAlpha(dimA));
            g.drawFittedText(s, r.toNearestInt(), just, 1, 0.75f);
        };
        drawLine(s1, r1, size1);
        if (two) {
            auto r2 = in;
            if (b >= 0.0f) {
                auto tr = r2.removeFromRight(34.0f);
                if (s2.isNotEmpty())
                    drawLine(s2, tr, size2);
                auto barR = r2.reduced(0.0f, r2.getHeight() * 0.28f).withTrimmedRight(6.0f);
                g.setColour(col::AMBER_DIM);
                g.fillRect(barR);
                /* segments, as an LCD bar graph has them */
                const int segs = juce::jmax(8, (int)(barR.getWidth() / 4.0f));
                const float sw = barR.getWidth() / (float)segs;
                const juce::Colour bc = (barColour ? barColour() : col::AMBER).withMultipliedAlpha(dimA);
                for (int i = 0; i < segs; ++i)
                    if ((float)(i + 1) / (float)segs <= b + 0.5f / (float)segs) {
                        g.setColour(bc);
                        g.fillRect(barR.getX() + sw * (float)i + 0.6f, barR.getY(), sw - 1.2f, barR.getHeight());
                    }
                if (mk >= 0.0f) {
                    float x = barR.getX() + barR.getWidth() * mk;
                    g.setColour(juce::Colour(0xfffff0d8));
                    g.fillRect(x - 0.8f, barR.getY() - 2.5f, 1.6f, barR.getHeight() + 5.0f);
                }
            } else
                drawLine(s2, r2, size2);
        }
        const float density = physScale(g);
        if (dfui::stale(glass, glassScale, density)) {
            glassScale = dfui::bucket(density);
            glass = dfui::renderGlass(win.getWidth(), win.getHeight(), glassScale, seed);
        }
        g.drawImage(glass, win);
        g.setColour(juce::Colours::white.withAlpha(0.07f));
        g.drawLine(win.getX() + 2.0f, win.getY() + 0.8f, win.getRight() - 2.0f, win.getY() + 0.8f, 0.8f);
    }
    void update()
    {
        auto a = line1 ? line1() : juce::String();
        auto c = line2 ? line2() : juce::String();
        float nb = bar ? juce::jlimit(0.0f, 1.0f, bar()) : -1.0f;
        float nm = mark ? mark() : -1.0f;
        bool o = active ? active() : true;
        if (a != s1 || c != s2 || o != on || std::fabs(nb - b) > 0.004f || std::fabs(nm - mk) > 0.004f) {
            s1 = a, s2 = c, b = nb, mk = nm, on = o;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (click)
            click(e);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (wheel)
            wheel(w.deltaY > 0 ? 1 : -1);
    }
};

/* a strip of masking tape with the device's name in marker, as people label their gear (a click: the lane's menu) */
struct Panel::Tape : juce::Component, juce::SettableTooltipClient
{
    std::function<juce::String()> name;
    std::function<void()> click;
    juce::String shown;
    uint32_t seed;
    float rot;
    Tape(juce::Rectangle<float> r, uint32_t sd) : seed(sd)
    {
        setBounds(r.expanded(4.0f).getSmallestIntegerContainer());
        rot = dfui::jitter(seed, 5) * 0.018f;
        setTooltip("The device: click to rename it, pick it from BR41NROD, set its channel and output");
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat().reduced(4.0f);
        g.addTransform(juce::AffineTransform::rotation(rot, b.getCentreX(), b.getCentreY()));
        /* the tape: torn ends (a zigzag), crepe paper's cream, a little transparent at its edges */
        juce::Path p;
        const float x0 = b.getX(), x1 = b.getRight(), y0 = b.getY(), y1 = b.getBottom();
        p.startNewSubPath(x0, y0);
        p.lineTo(x1, y0);
        for (int i = 1; i <= 8; ++i)
            p.lineTo(x1 + (i % 2 ? -2.2f : 0.4f) + dfui::jitter(seed, i) * 0.8f, y0 + (y1 - y0) * (float)i / 8.0f);
        p.lineTo(x0, y1);
        for (int i = 7; i >= 1; --i)
            p.lineTo(x0 + (i % 2 ? 2.2f : -0.4f) + dfui::jitter(seed, 20 + i) * 0.8f, y0 + (y1 - y0) * (float)i / 8.0f);
        p.closeSubPath();
        g.setColour(juce::Colours::black.withAlpha(0.28f));
        g.fillPath(p, juce::AffineTransform::translation(0.8f, 1.3f));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe4d9b8), x0, y0, juce::Colour(0xffd2c49c), x0, y1, false));
        g.fillPath(p);
        /* its crepe: fine wrinkles across, and a smudge of dirt where it was touched */
        juce::Random rnd((juce::int64)seed);
        for (int i = 0; i < 26; ++i) {
            float x = x0 + rnd.nextFloat() * (x1 - x0);
            g.setColour(juce::Colour(0xff8a7a55).withAlpha(0.06f + 0.06f * rnd.nextFloat()));
            g.drawLine(x, y0 + 1.0f, x + rnd.nextFloat() * 1.5f - 0.75f, y1 - 1.0f, 0.5f);
        }
        g.setColour(juce::Colour(0xff6f6046).withAlpha(0.12f));
        g.fillEllipse(x0 + (x1 - x0) * (0.25f + 0.5f * rnd.nextFloat()), y0 + 3.0f, 26.0f, 12.0f);
        /* the name, in marker */
        g.setColour(juce::Colour(0xff1d1c22).withAlpha(0.92f));
        g.setFont(lcdFont(19.0f).withExtraKerningFactor(0.02f));
        g.drawFittedText(shown, b.reduced(8.0f, 1.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
    void update()
    {
        auto s = name ? name() : juce::String();
        if (s != shown) {
            shown = s;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &) override
    {
        if (click)
            click();
    }
};

/* the audio's level: twelve LEDs, green - amber - red, the threshold a small mark under them */
struct Panel::Meter : juce::Component
{
    std::function<float()> db, thr;
    float shown = -100.0f, t = -24.0f;
    Meter(juce::Rectangle<float> r)
    {
        setBounds(r.getSmallestIntegerContainer());
        setInterceptsMouseClicks(false, false);
    }
    static float pos(float d) { return juce::jlimit(0.0f, 1.0f, (d + 48.0f) / 48.0f); }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat();
        auto row = b.removeFromTop(16.0f);
        const int n = 12;
        const float w = row.getWidth() / (float)n;
        for (int i = 0; i < n; ++i) {
            auto r = juce::Rectangle<float>(row.getX() + w * (float)i + 1.5f, row.getY() + 3.0f, w - 3.0f, 10.0f);
            float on = pos(shown) >= (float)(i + 1) / (float)n - 0.001f ? 1.0f : 0.0f;
            juce::Colour c = i < 7 ? col::GREEN : (i < 10 ? col::AMBER : col::RED);
            g.setColour(juce::Colour(0xff070a0a));
            g.fillRoundedRectangle(r.expanded(1.0f), 1.5f);
            if (on > 0.0f) {
                g.setColour(c.withAlpha(0.25f));
                g.fillRoundedRectangle(r.expanded(2.5f), 3.0f);
            }
            g.setColour(c.withMultipliedBrightness(0.2f).interpolatedWith(c, on));
            g.fillRoundedRectangle(r, 1.2f);
            g.setColour(juce::Colours::white.withAlpha(0.15f + 0.3f * on));
            g.fillRect(r.getX() + 1.0f, r.getY() + 1.0f, r.getWidth() - 2.0f, 1.2f);
        }
        /* the threshold: a small cream triangle under the LEDs */
        float x = row.getX() + row.getWidth() * pos(t);
        juce::Path tri;
        tri.addTriangle(x, row.getBottom() + 1.0f, x - 4.0f, row.getBottom() + 7.0f, x + 4.0f, row.getBottom() + 7.0f);
        g.setColour(col::PRINT);
        g.fillPath(tri);
    }
    void update()
    {
        float d = db ? db() : -100.0f, th = thr ? thr() : -24.0f;
        if (std::fabs(pos(d) - pos(shown)) > 0.02f || std::fabs(th - t) > 0.1f) {
            shown = d, t = th;
            repaint();
        }
    }
};

/* the scope: every lane's value over the last seconds, its own colour, the kicks as ticks along the bottom; behind
 * glass, in a bezel */
struct Panel::Scope : juce::Component
{
    Pump3Processor &proc;
    juce::Image glass, grid;
    float glassScale = 0.0f, gridScale = 0.0f;
    int lastPos = -1;
    Scope(Pump3Processor &p, juce::Rectangle<float> r) : proc(p)
    {
        setBounds(r.getSmallestIntegerContainer());
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat();
        /* the bezel: a step down into the panel, black anodised */
        g.setColour(juce::Colour(0xff050707));
        g.fillRoundedRectangle(b, 6.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff222827), b.getX(), b.getY(), juce::Colour(0xff0b0e0e), b.getX(), b.getBottom(), false));
        g.drawRoundedRectangle(b.reduced(1.5f), 6.0f, 3.0f);
        auto win = b.reduced(9.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0d1412), win.getCentreX(), win.getCentreY(), juce::Colour(0xff050807), win.getX(), win.getY(), true));
        g.fillRoundedRectangle(win, 3.0f);
        auto plot = win.reduced(14.0f, 26.0f).withTrimmedBottom(-8.0f);
        /* the graticule */
        g.setColour(juce::Colour(0xff1d2c29));
        for (int i = 0; i <= 4; ++i) {
            float y = plot.getY() + plot.getHeight() * (float)i / 4.0f;
            g.drawHorizontalLine((int)y, plot.getX(), plot.getRight());
        }
        for (int i = 0; i <= 10; ++i) {
            float x = plot.getX() + plot.getWidth() * (float)i / 10.0f;
            g.drawVerticalLine((int)x, plot.getY(), plot.getBottom());
        }
        g.setFont(lcdFont(13.0f));
        g.setColour(juce::Colour(0xff4b6660));
        g.drawText("127", juce::Rectangle<float>(win.getX() + 2.0f, plot.getY() - 7.0f, 30.0f, 14.0f), juce::Justification::centredLeft);
        g.drawText("0", juce::Rectangle<float>(win.getX() + 2.0f, plot.getBottom() - 7.0f, 30.0f, 14.0f), juce::Justification::centredLeft);
        g.drawText("NOW", juce::Rectangle<float>(plot.getRight() - 40.0f, plot.getBottom() + 3.0f, 40.0f, 14.0f), juce::Justification::centredRight);
        g.drawText("-3.5 s", juce::Rectangle<float>(plot.getX(), plot.getBottom() + 3.0f, 60.0f, 14.0f), juce::Justification::centredLeft);

        /* the traces: the newest at the right */
        const int N = 700;
        const int pos = proc.histPos.load();
        const float dx = plot.getWidth() / (float)(N - 1);
        for (int i = 0; i < Pump3Processor::kHist && i < N; ++i) {
            int k = (pos - (N - 1 - i) + Pump3Processor::kHist * 4) % Pump3Processor::kHist;
            if (proc.histKick[(size_t)k].load()) {
                float x = plot.getX() + dx * (float)i;
                g.setColour(col::AMBER.withAlpha(0.18f));
                g.fillRect(x - 0.5f, plot.getY(), 1.0f, plot.getHeight());
                g.setColour(col::AMBER);
                g.fillRect(x - 1.0f, plot.getBottom() - 7.0f, 2.0f, 7.0f);
            }
        }
        for (int l = pump::kLanes - 1; l >= 0; --l) {
            juce::Path p;
            bool open = false;
            for (int i = 0; i < N; ++i) {
                int k = (pos - (N - 1 - i) + Pump3Processor::kHist * 4) % Pump3Processor::kHist;
                float v = proc.hist[(size_t)l][(size_t)k].load();
                if (v < 0.0f) {
                    open = false;
                    continue;
                }
                float x = plot.getX() + dx * (float)i, y = plot.getBottom() - plot.getHeight() * v / 127.0f;
                if (!open)
                    p.startNewSubPath(x, y), open = true;
                else
                    p.lineTo(x, y);
            }
            if (p.isEmpty())
                continue;
            auto c = col::lane(l);
            g.setColour(c.withAlpha(0.16f));
            g.strokePath(p, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(c);
            g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        /* the header: the beat and where it comes from; the lanes' colours */
        static const char *from[4] = {"NO BEAT", "DAW", "MIDI CLOCK", "OWN CLOCK"};
        g.setFont(lcdFont(16.0f));
        g.setColour(col::PRINT.withAlpha(0.85f));
        juce::String head = juce::String(proc.bpmNow.load(), 1) + " BPM  " + juce::String::fromUTF8("\xc2\xb7") + "  " + from[juce::jlimit(0, 3, proc.beatFrom.load())];
        g.drawText(head, juce::Rectangle<float>(win.getX() + 12.0f, win.getY() + 4.0f, 300.0f, 18.0f), juce::Justification::centredLeft);
        float lx = win.getRight() - 12.0f;
        g.setFont(lcdFont(14.0f));
        for (int l = pump::kLanes - 1; l >= 0; --l) {
            if (proc.value(Pump3Processor::lid(l, "on")) < 0.5f)
                continue;
            juce::String n = proc.rig[(size_t)l].name.toUpperCase().substring(0, 10);
            float w = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), n) + 22.0f;
            lx -= w;
            g.setColour(col::lane(l));
            g.fillRoundedRectangle(lx, win.getY() + 9.0f, 10.0f, 6.0f, 1.5f);
            g.setColour(col::PRINT.withAlpha(0.8f));
            g.drawText(n, juce::Rectangle<float>(lx + 13.0f, win.getY() + 4.0f, w, 18.0f), juce::Justification::centredLeft);
        }
        /* the glass over it all */
        const float density = physScale(g);
        if (dfui::stale(glass, glassScale, density)) {
            glassScale = dfui::bucket(density);
            glass = dfui::renderGlass(win.getWidth(), win.getHeight(), glassScale, 4711u);
        }
        g.drawImage(glass, win);
    }
    void update()
    {
        int p = proc.histPos.load();
        if (p != lastPos) {
            lastPos = p;
            repaint();
        }
    }
};

/* =========================================================================================== Panel === */
Panel::Panel(Pump3Processor &p) : proc(p)
{
    setSize(W, H);
    build();
    startTimerHz(30);
}

Panel::~Panel() { stopTimer(); }

Panel::Knob *Panel::knob(const juce::String &id, float cx, float cy, float d, dfui::KnobStyle st, uint32_t seed, int lane)
{
    auto *k = add<Knob>(proc.param(id), cx + dfui::jitter(seed, 3) * 0.4f, cy + dfui::jitter(seed, 4) * 0.4f, d, st, seed);
    if (lane >= 0) {
        auto *prm = proc.param(id);
        k->touched = [this, lane, prm] { flash(lane, prm->getName(40).fromFirstOccurrenceOf(" ", false, false).toUpperCase() + "  " + prm->getCurrentValueAsText()); };
    } else {
        auto *prm = proc.param(id);
        k->touched = [this, prm] {
            if (say)
                say(prm->getName(40).toUpperCase() + "  " + prm->getCurrentValueAsText());
        };
    }
    knobs.push_back(k);
    return k;
}

Panel::Switch *Panel::toggle(const juce::String &id, int positions, float cx, float cy, uint32_t seed)
{
    auto *s = add<Switch>(proc.param(id), positions, cx, cy, seed);
    switches.push_back(s);
    return s;
}

void Panel::flash(int lane, const juce::String &t)
{
    flashText[(size_t)lane] = t;
    flashUntil[(size_t)lane] = juce::Time::getMillisecondCounter() + 1400;
}

void Panel::build()
{
    uint32_t seed = 301u;
    auto next = [&] { return seed = seed * 1664525u + 1013904223u; };

    /* ---------------- KICK */
    toggle("source", 3, 92.0f, 118.0f, next());
    auto *kickLed = add<Led>(98.0f, 206.0f, col::AMBER, 13.0f);
    kickLed->level = [this, last = 0, t = 0u]() mutable {
        int k = proc.kicks.load();
        auto now = juce::Time::getMillisecondCounter();
        if (k != last) {
            last = k;
            t = now;
        }
        float a = 1.0f - (float)(now - t) / 160.0f;
        return juce::jmax(0.0f, a);
    };
    leds.push_back(kickLed);
    toggle("predict", 2, 92.0f, 284.0f, next());

    /* MIDI: the note, its channel, LEARN, the MIDI coming in */
    auto *noteLcd = add<Lcd>(juce::Rectangle<float>(178.0f, 68.0f, 150.0f, 32.0f), next());
    noteLcd->line1 = [this] { return "NOTE  " + proc.param("note")->getCurrentValueAsText(); };
    noteLcd->setTooltip("The kick's note (click: choose; wheel: step)");
    noteLcd->click = [this, noteLcd](const juce::MouseEvent &) {
        juce::PopupMenu m;
        const int cur = (int)proc.value("note");
        m.addItem(1000, "ANY note", true, cur < 0);
        static const char *names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        for (int o = 0; o < 11; ++o) {
            juce::PopupMenu sub;
            for (int n = 0; n < 12 && o * 12 + n < 128; ++n) {
                int v = o * 12 + n;
                sub.addItem(1 + v, juce::String(v) + "  " + names[n] + juce::String(o - 2) + (v == 36 ? "  (GM kick)" : ""), true, cur == v);
            }
            m.addSubMenu("Octave " + juce::String(o - 2), sub, true, juce::Image(), cur >= o * 12 && cur < o * 12 + 12);
        }
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(noteLcd), [this](int r) {
            if (r == 1000)
                proc.setParam("note", -1.0f);
            else if (r >= 1)
                proc.setParam("note", (float)(r - 1));
        });
    };
    noteLcd->wheel = [this](int d) { proc.setParam("note", juce::jlimit(-1.0f, 127.0f, proc.value("note") + (float)d)); };
    lcds.push_back(noteLcd);
    auto *chLcd = add<Lcd>(juce::Rectangle<float>(338.0f, 68.0f, 82.0f, 32.0f), next());
    chLcd->line1 = [this] { return proc.param("kickch")->getCurrentValueAsText(); };
    chLcd->just = juce::Justification::centred;
    chLcd->setTooltip("The kick's MIDI channel (click: choose)");
    chLcd->click = [this, chLcd](const juce::MouseEvent &) {
        juce::PopupMenu m;
        const int cur = (int)proc.value("kickch");
        m.addItem(100, "ANY channel", true, cur == 0);
        for (int c = 1; c <= 16; ++c)
            m.addItem(c, "Channel " + juce::String(c), true, cur == c);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(chLcd), [this](int r) {
            if (r == 100)
                proc.setParam("kickch", 0.0f);
            else if (r >= 1)
                proc.setParam("kickch", (float)r);
        });
    };
    chLcd->wheel = [this](int d) { proc.setParam("kickch", juce::jlimit(0.0f, 16.0f, proc.value("kickch") + (float)d)); };
    lcds.push_back(chLcd);
    auto *learn = add<Btn>(462.0f, 84.0f, 40.0f, 20.0f, next());
    learn->lit = [this] { return proc.learning.load() ? ((juce::Time::getMillisecondCounter() / 220) % 2 ? 1.0f : 0.3f) : 0.0f; };
    learn->onDown = [this] {
        proc.learning = !proc.learning.load();
        if (say)
            say(proc.learning.load() ? "LEARN: play the kick's note" : "LEARN off");
    };
    learn->setTooltip("LEARN: the next note that comes in becomes the kick's note");
    buttons.push_back(learn);
    auto *inLed = add<Led>(503.0f, 84.0f, col::GREEN, 6.0f);
    inLed->level = [this, last = 0, t = 0u]() mutable {
        int k = proc.midiIn.load();
        auto now = juce::Time::getMillisecondCounter();
        if (k != last)
            last = k, t = now;
        return juce::jmax(0.0f, 1.0f - (float)(now - t) / 120.0f);
    };
    leds.push_back(inLed);

    /* AUDIO: THRESHOLD, FOCUS, the level */
    knob("threshold", 214.0f, 182.0f, 36.0f, dfui::KS_BLACK_POINTER, next());
    knob("focus", 296.0f, 182.0f, 36.0f, dfui::KS_BLACK_POINTER, next());
    meter = add<Meter>(juce::Rectangle<float>(346.0f, 168.0f, 158.0f, 26.0f));
    meter->db = [this] { return proc.levelDb.load(); };
    meter->thr = [this] { return proc.value("threshold"); };

    /* GRID: the 16 steps, RUN, the tempo, the own tempo */
    for (int s = 0; s < kSteps; ++s) {
        float x = 190.0f + (float)s * 19.0f + (float)(s / 4) * 6.0f;
        auto *b = add<Btn>(x, 268.0f, 14.0f, 14.0f, 900u + (uint32_t)s * 7u);
        const juce::String id = "step" + juce::String(s + 1);
        b->param = proc.param(id);
        b->lit = [this, id, s] {
            bool on = proc.value(id) > 0.5f;
            const int pr = proc.predicted.load();
            if ((int)proc.value("source") != SRC_GRID)
                return (pr >> s) & 1 ? 0.45f : (on ? 0.12f : 0.0f);   /* (PREDICT: the steps it expects a kick on) */
            return on ? 1.0f : 0.0f;
        };
        b->onDown = [this, id] { proc.setParam(id, proc.value(id) > 0.5f ? 0.0f : 1.0f); };
        b->setTooltip("GRID step " + juce::String(s + 1) + " (with MIDI or AUDIO: lit dimly where PREDICT expects a kick)");
        buttons.push_back(b);
    }
    auto *run = add<Btn>(196.0f, 308.0f, 34.0f, 18.0f, next());
    run->param = proc.param("run");
    run->lit = [this] { return proc.value("run") > 0.5f ? 1.0f : 0.0f; };
    run->onDown = [this] { proc.setParam("run", proc.value("run") > 0.5f ? 0.0f : 1.0f); };
    run->setTooltip("RUN: PUMP3's own clock (when neither the DAW plays nor MIDI clock comes in)");
    buttons.push_back(run);
    auto *tempo = add<Lcd>(juce::Rectangle<float>(232.0f, 294.0f, 150.0f, 28.0f), next());
    tempo->line1 = [this] {
        static const char *from[4] = {"NO BEAT", "DAW", "MIDI CLOCK", "OWN"};
        return juce::String(proc.bpmNow.load(), 1) + " BPM  " + from[juce::jlimit(0, 3, proc.beatFrom.load())];
    };
    tempo->size1 = 16.0f;
    lcds.push_back(tempo);
    knob("bpm", 412.0f, 306.0f, 28.0f, dfui::KS_BLACK_POINTER, next());

    /* ---------------- PUMP */
    scope = add<Scope>(proc, juce::Rectangle<float>(556.0f, 48.0f, 708.0f, 272.0f));
    knob("amount", 1356.0f, 150.0f, 92.0f, dfui::KS_WHITE, next());
    auto *byp = add<Btn>(1490.0f, 108.0f, 46.0f, 22.0f, next());
    byp->ledColour = col::RED;
    byp->param = proc.param("bypass");
    byp->lit = [this] { return proc.value("bypass") > 0.5f ? 1.0f : 0.0f; };
    byp->onDown = [this] { proc.setParam("bypass", proc.value("bypass") > 0.5f ? 0.0f : 1.0f); };
    byp->setTooltip("BYPASS: every lane back at its REST value, no pumping");
    buttons.push_back(byp);
    auto *ccLed = add<Led>(1490.0f, 182.0f, col::AMBER, 6.0f);
    ccLed->level = [this] {
        float m = 0.0f;
        for (int i = 0; i < kLanes; ++i)
            if (proc.value(Pump3Processor::lid(i, "on")) > 0.5f) {
                float r = proc.value(Pump3Processor::lid(i, "rest"));
                m = juce::jmax(m, std::fabs(proc.laneNow[(size_t)i].load() - r) / 40.0f);
            }
        return m;
    };
    leds.push_back(ccLed);
    toggle("rate", 2, 1306.0f, 278.0f, next());
    toggle("follow", 2, 1430.0f, 278.0f, next());

    /* ---------------- LANES */
    for (int i = 0; i < kLanes; ++i) {
        const float x0 = laneX(i);
        auto *tape = add<Tape>(juce::Rectangle<float>(x0 + 36.0f, 352.0f, 142.0f, 24.0f), 70u + (uint32_t)i * 13u);
        tape->name = [this, i] { return proc.rig[(size_t)i].name.toUpperCase(); };
        tape->click = [this, i, tape] { laneMenu(i, tape); };
        tapes.push_back(tape);
        auto *on = add<Btn>(x0 + 28.0f, 399.0f, 34.0f, 20.0f, next());
        const juce::String onId = Pump3Processor::lid(i, "on");
        on->param = proc.param(onId);
        on->ledColour = col::lane(i);
        on->legend = "ON";
        on->lit = [this, onId] { return proc.value(onId) > 0.5f ? 1.0f : 0.0f; };
        on->onDown = [this, onId] { proc.setParam(onId, proc.value(onId) > 0.5f ? 0.0f : 1.0f); };
        on->setTooltip("Lane on / off (off: its device goes back to REST once, then PUMP3 leaves it alone)");
        buttons.push_back(on);
        auto *out = add<Lcd>(juce::Rectangle<float>(x0 + 54.0f, 388.0f, 124.0f, 24.0f), next());
        out->size1 = 15.0f;
        out->line1 = [this, i] {
            const auto &r = proc.rig[(size_t)i];
            juce::String ch = "CH " + juce::String(proc.channel[(size_t)i].load());
            if (r.port.isEmpty())
                return "DAW  " + ch;
            return (proc.portFailed(i) ? "! " : "") + r.port.toUpperCase().substring(0, 12) + "  " + ch;
        };
        out->click = [this, i, out](const juce::MouseEvent &) { outputMenu(i, out); };
        out->active = [this, onId] { return proc.value(onId) > 0.5f; };
        out->setTooltip("Where the CCs go: through the DAW (the plugin's MIDI out) or straight to a MIDI port; and the channel");
        lcds.push_back(out);
        auto *tg = add<Lcd>(juce::Rectangle<float>(x0 + 10.0f, 420.0f, 168.0f, 44.0f), next());
        tg->size1 = 16.0f;
        tg->line1 = [this, i] {
            if (juce::Time::getMillisecondCounter() < flashUntil[(size_t)i])
                return flashText[(size_t)i];
            const int t = (int)proc.value(Pump3Processor::lid(i, "target"));
            return juce::String(targetName(t)) + "  CC " + juce::String(targetCC(t, (int)proc.value(Pump3Processor::lid(i, "cc"))));
        };
        tg->bar = [this, i] { return proc.laneNow[(size_t)i].load() / 127.0f; };
        tg->mark = [this, i] { return proc.value(Pump3Processor::lid(i, "rest")) / 127.0f; };
        tg->line2 = [this, i] { return juce::String((int)std::lround(proc.laneNow[(size_t)i].load())); };
        tg->barColour = [i] { return col::lane(i); };
        tg->active = [this, onId] { return proc.value(onId) > 0.5f; };
        tg->click = [this, i, tg](const juce::MouseEvent &) { targetMenu(i, tg); };
        tg->setTooltip("What the curve moves (click: VOLUME, EXPRESSION, CUTOFF or any CC); the bar: the value now, the tick: REST");
        lcds.push_back(tg);
        auto *sh = add<Lcd>(juce::Rectangle<float>(x0 + 10.0f, 470.0f, 168.0f, 26.0f), next());
        sh->just = juce::Justification::centred;
        sh->size1 = 16.0f;
        const juce::String shId = Pump3Processor::lid(i, "shape");
        sh->line1 = [this, shId] { return juce::String::fromUTF8("\xe2\x97\x80     ") + proc.param(shId)->getCurrentValueAsText() + juce::String::fromUTF8("     \xe2\x96\xb6"); };
        sh->click = [this, shId, sh](const juce::MouseEvent &e) {
            if (e.mods.isPopupMenu()) {
                openHostMenu(*sh, proc.param(shId));
                return;
            }
            int d = e.position.x < (float)sh->getWidth() * 0.5f ? -1 : 1;
            proc.setParam(shId, (float)((((int)proc.value(shId) + d) % kShapes + kShapes) % kShapes));
        };
        sh->active = [this, onId] { return proc.value(onId) > 0.5f; };
        sh->wheel = [this, shId](int d) { proc.setParam(shId, (float)((((int)proc.value(shId) + d) % kShapes + kShapes) % kShapes)); };
        sh->setTooltip("The curve's shape: PUMP, SMOOTH, LINEAR, GATE, BOUNCE (click the arrows)");
        lcds.push_back(sh);
        toggle(Pump3Processor::lid(i, "mode"), 2, x0 + 36.0f, 542.0f, next());
        toggle(Pump3Processor::lid(i, "sync"), 2, x0 + 118.0f, 542.0f, next());
        const float xa = x0 + 50.0f, xb = x0 + 138.0f;
        knob(Pump3Processor::lid(i, "depth"), xa, ROWS[0], 46.0f, dfui::KS_WHITE_ROUND, next(), i);
        knob(Pump3Processor::lid(i, "rest"), xb, ROWS[0], 34.0f, dfui::KS_BLACK_POINTER, next(), i);
        knob(Pump3Processor::lid(i, "attack"), xa, ROWS[1], 34.0f, dfui::KS_BLACK_POINTER, next(), i);
        knob(Pump3Processor::lid(i, "hold"), xb, ROWS[1], 34.0f, dfui::KS_BLACK_POINTER, next(), i);
        knob(Pump3Processor::lid(i, "release"), xa, ROWS[2], 38.0f, dfui::KS_BLACK_POINTER, next(), i);
        knob(Pump3Processor::lid(i, "tension"), xb, ROWS[2], 34.0f, dfui::KS_BLACK_POINTER, next(), i);
        knob(Pump3Processor::lid(i, "timing"), xa, ROWS[3], 32.0f, dfui::KS_BLACK_POINTER, next(), i);
        knob(Pump3Processor::lid(i, "velo"), xb, ROWS[3], 32.0f, dfui::KS_BLACK_POINTER, next(), i);
    }
    poll();   /* (everything shows its state from the first paint on) */
}

void Panel::poll()
{
    const bool moving = sharp.moving || dfui::inMotion();
    if (wasMoving && !moving)
        repaint();
    wasMoving = moving;
    for (auto *b : buttons)
        b->update();
    for (auto *l : leds)
        l->update();
    for (auto *l : lcds)
        l->update();
    for (auto *t : tapes)
        t->update();
    meter->update();
    scope->update();
}

/* ============================================================================= the lane's menus === */
void Panel::laneMenu(int lane, juce::Component *target)
{
    juce::PopupMenu m;
    m.addSectionHeader("LANE " + juce::String(lane + 1) + ": " + proc.rig[(size_t)lane].name.toUpperCase());
    m.addItem(1, "Rename...");
    auto devs = link::br41nrodDevices();
    juce::PopupMenu br;
    if (devs.isEmpty())
        br.addItem(-1, "(no BR41NROD rig found)", false);
    for (int d = 0; d < devs.size(); ++d)
        br.addItem(100 + d, devs[d].port + "   (CH " + juce::String(devs[d].channel) + ", " + devs[d].role + ")");
    m.addSubMenu("Device from BR41NROD", br);
    juce::PopupMenu chm;
    for (int c = 1; c <= 16; ++c)
        chm.addItem(200 + c, "Channel " + juce::String(c), true, proc.channel[(size_t)lane].load() == c);
    m.addSubMenu("MIDI channel", chm);
    m.addItem(2, "Output...");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target), [this, lane, devs, target](int r) {
        if (r == 1)
            rename(lane);
        else if (r == 2)
            outputMenu(lane, target);
        else if (r >= 200 && r <= 216)
            proc.setChannel(lane, r - 200);
        else if (r >= 100 && r < 200 && r - 100 < devs.size()) {
            const auto &d = devs[r - 100];
            proc.rig[(size_t)lane].name = d.port.substring(0, 24);
            proc.setChannel(lane, d.channel);
            /* (straight to its port if PUMP3 already sends this lane to a port, else through the DAW on its channel) */
            if (proc.rig[(size_t)lane].port.isNotEmpty())
                proc.setPort(lane, d.port);
            proc.setParam(Pump3Processor::lid(lane, "on"), 1.0f);
            if (say)
                say(d.port.toUpperCase() + " on lane " + juce::String(lane + 1) + ", channel " + juce::String(d.channel));
        }
    });
}

void Panel::outputMenu(int lane, juce::Component *target)
{
    juce::PopupMenu m;
    const auto &cur = proc.rig[(size_t)lane].port;
    m.addSectionHeader("WHERE LANE " + juce::String(lane + 1) + " SENDS ITS CCs");
    m.addItem(1, "Through the DAW (PUMP3's MIDI out)", true, cur.isEmpty());
    auto ports = pump::DirectOut::available();
    m.addSeparator();
    m.addSectionHeader("STRAIGHT TO A MIDI PORT");
    if (ports.isEmpty())
        m.addItem(-1, "(no MIDI outputs found)", false);
    for (int p = 0; p < ports.size(); ++p)
        m.addItem(100 + p, ports[p], true, cur == ports[p]);
    juce::PopupMenu chm;
    for (int c = 1; c <= 16; ++c)
        chm.addItem(200 + c, "Channel " + juce::String(c), true, proc.channel[(size_t)lane].load() == c);
    m.addSeparator();
    m.addSubMenu("MIDI channel", chm);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target), [this, lane, ports](int r) {
        if (r == 1)
            proc.setPort(lane, {});
        else if (r >= 200 && r <= 216)
            proc.setChannel(lane, r - 200);
        else if (r >= 100 && r - 100 < ports.size()) {
            proc.setPort(lane, ports[r - 100]);
            if (say)
                say(proc.portFailed(lane) ? ports[r - 100] + " could not be opened (in use by the DAW?)" : "Lane " + juce::String(lane + 1) + " -> " + ports[r - 100]);
        }
    });
}

void Panel::targetMenu(int lane, juce::Component *target)
{
    juce::PopupMenu m;
    const int t = (int)proc.value(Pump3Processor::lid(lane, "target")), cc = (int)proc.value(Pump3Processor::lid(lane, "cc"));
    m.addSectionHeader("WHAT LANE " + juce::String(lane + 1) + " MOVES");
    m.addItem(1, "VOLUME (CC 7)", true, t == TG_VOLUME);
    m.addItem(2, "EXPRESSION (CC 11)", true, t == TG_EXPRESSION);
    m.addItem(3, "CUTOFF (CC 74)", true, t == TG_CUTOFF);
    juce::PopupMenu other;
    for (int g = 0; g < 8; ++g) {
        juce::PopupMenu sub;
        for (int c = g * 16; c < g * 16 + 16; ++c)
            sub.addItem(100 + c, "CC " + juce::String(c), true, t == TG_CC && cc == c);
        other.addSubMenu("CC " + juce::String(g * 16) + " - " + juce::String(g * 16 + 15), sub, true, juce::Image(), t == TG_CC && cc / 16 == g);
    }
    m.addSubMenu("Another CC (your synth's manual has its number)", other, true, juce::Image(), t == TG_CC);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target), [this, lane](int r) {
        if (r >= 1 && r <= 3)
            proc.setParam(Pump3Processor::lid(lane, "target"), (float)(r - 1));
        else if (r >= 100 && r < 228) {
            proc.setParam(Pump3Processor::lid(lane, "cc"), (float)(r - 100));
            proc.setParam(Pump3Processor::lid(lane, "target"), (float)TG_CC);
        }
    });
}

void Panel::rename(int lane)
{
    dialog = std::make_unique<juce::AlertWindow>("RENAME LANE " + juce::String(lane + 1), "The device's name (SYNC0P finds it by this name, or by its port):",
                                                 juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor("name", proc.rig[(size_t)lane].name, "Name:");
    dialog->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([this, lane](int r) {
        if (r == 1 && dialog != nullptr) {
            auto s = dialog->getTextEditorContents("name").trim().substring(0, 24);
            if (s.isNotEmpty())
                proc.rig[(size_t)lane].name = s;
        }
    }), false);
}

/* ============================================================================= the background === */
juce::Image Panel::makeBackground(juce::Rectangle<float> area, float sc)
{
    std::vector<juce::Point<float>> hot;
    for (auto *k : knobs)
        hot.push_back(k->getBounds().toFloat().getCentre());
    for (auto *b : buttons)
        hot.push_back(b->getBounds().toFloat().getCentre());
    juce::Image face = dfui::renderFace((float)W, (float)H, sc, hot, area);
    dfui::addFingerprints(face, sc, {{300, 190}, {1360, 210}, {142, 640}, {520, 700}, {905, 610}, {1280, 780}, {1440, 650}, {760, 820}, {230, 860},
                                   {1100, 690}, {420, 300}, {1490, 140}, {660, 540}, {1010, 860}}, 91u, area.getTopLeft());

    /* the print, on its own layer: then rubbed thin where hands go */
    juce::Image ink(juce::Image::ARGB, face.getWidth(), face.getHeight(), true);
    {
        juce::Graphics g(ink);
        g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
        const juce::Colour P = col::PRINT, PS = col::PRINT_SOFT;
        auto frame = [&](juce::Rectangle<float> r, const juce::String &name) {
            /* a section's frame: a thin rounded line, broken at the top for its name */
            g.setColour(P.withAlpha(0.55f));
            g.setFont(font(15.0f, true));
            float nw = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), name) + 16.0f;
            juce::Path p;
            p.addRoundedRectangle(r, 6.0f);
            g.saveState();
            g.excludeClipRegion(juce::Rectangle<float>(r.getX() + 12.0f, r.getY() - 8.0f, nw, 16.0f).toNearestInt());
            g.strokePath(p, juce::PathStrokeType(1.2f));
            g.restoreState();
            text(g, name, r.getX() + 12.0f + nw * 0.5f, r.getY() + 0.5f, 15.0f, P, true, nw);
        };
        frame({KX0, TOP + 8.0f, KX1 - KX0, TOP_BOTTOM - TOP - 8.0f}, "KICK");
        frame({PX0, TOP + 8.0f, PX1 - PX0, TOP_BOTTOM - TOP - 8.0f}, "PUMP");
        frame({KX0, LY0, LW * 4.0f - 5.0f, LY1 - LY0}, "LANES 1 - 4");
        frame({KX0 + LW * 4.0f + 5.0f, LY0, LW * 4.0f - 5.0f, LY1 - LY0}, "LANES 5 - 8");

        /* KICK */
        text(g, "KICK FROM", 104.0f, 62.0f, 12.0f, P);
        text(g, "MIDI", 120.0f, 104.0f, 11.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "AUDIO", 120.0f, 121.0f, 11.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "GRID", 120.0f, 138.0f, 11.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "KICK", 98.0f, 180.0f, 12.0f, P);
        text(g, "PREDICT", 98.0f, 246.0f, 12.0f, P);
        text(g, "ON", 120.0f, 270.0f, 11.0f, PS, true, 40.0f, juce::Justification::centredLeft);
        text(g, "OFF", 120.0f, 296.0f, 11.0f, PS, true, 40.0f, juce::Justification::centredLeft);
        g.setColour(P.withAlpha(0.35f));
        g.drawLine(164.0f, 52.0f, 164.0f, 318.0f, 1.0f);
        g.drawLine(172.0f, 124.0f, 510.0f, 124.0f, 1.0f);
        g.drawLine(172.0f, 230.0f, 510.0f, 230.0f, 1.0f);
        text(g, "MIDI", 178.0f, 56.0f, 12.0f, P, true, 60.0f, juce::Justification::centredLeft);
        text(g, "LEARN", 462.0f, 62.0f, 11.0f, PS);
        text(g, "IN", 503.0f, 66.0f, 10.0f, PS, true, 20.0f);
        text(g, "AUDIO", 178.0f, 138.0f, 12.0f, P, true, 60.0f, juce::Justification::centredLeft);
        text(g, "MAIN IN OR SIDE-CHAIN", 230.0f, 138.0f, 10.5f, PS, true, 200.0f, juce::Justification::centredLeft);
        text(g, "THRESHOLD", 214.0f, 157.0f, 11.0f, P);
        text(g, "FOCUS", 296.0f, 157.0f, 11.0f, P);
        text(g, "LEVEL", 425.0f, 160.0f, 11.0f, P);
        text(g, "-48", 352.0f, 207.0f, 9.5f, PS, true, 30.0f, juce::Justification::centredLeft);
        text(g, "0 dB", 506.0f, 207.0f, 9.5f, PS, true, 40.0f, juce::Justification::centredRight);
        text(g, "GRID", 178.0f, 244.0f, 12.0f, P, true, 60.0f, juce::Justification::centredLeft);
        text(g, "THE KICK'S STEPS ON THE BEAT", 230.0f, 244.0f, 10.5f, PS, true, 220.0f, juce::Justification::centredLeft);
        for (int s = 0; s < kSteps; s += 4)
            text(g, juce::String(s + 1), 190.0f + (float)s * 19.0f + (float)(s / 4) * 6.0f, 255.0f, 10.5f, PS, true, 20.0f);
        text(g, "RUN", 196.0f, 291.0f, 10.0f, PS, true, 40.0f);
        text(g, "OWN BPM", 460.0f, 306.0f, 10.5f, P, true, 70.0f);
        /* knob scales (ticks) */
        auto ticks = [&](float cx, float cy, float r0, int n = 10) {
            for (int k = 0; k <= n; ++k) {
                float a = ((float)k / (float)n * 2.0f - 1.0f) * KNOB_ARC;
                float r1 = r0 + ((k == 0 || k == n || k * 2 == n) ? 3.6f : 2.2f);
                g.drawLine(cx + std::sin(a) * r0, cy - std::cos(a) * r0, cx + std::sin(a) * r1, cy - std::cos(a) * r1, 0.9f);
            }
        };
        g.setColour(P.withAlpha(0.8f));
        ticks(214.0f, 182.0f, 23.0f);
        ticks(296.0f, 182.0f, 23.0f);

        /* PUMP */
        text(g, "AMOUNT", 1356.0f, 80.0f, 13.0f, P);
        g.setColour(P.withAlpha(0.8f));
        ticks(1356.0f, 150.0f, 52.0f);
        text(g, "0", 1356.0f - 50.0f, 196.0f, 10.5f, PS, true, 20.0f);
        text(g, "100", 1356.0f + 50.0f, 196.0f, 10.5f, PS, true, 30.0f);
        text(g, "BYPASS", 1490.0f, 86.0f, 11.0f, P);
        text(g, "CC OUT", 1490.0f, 164.0f, 10.5f, P);
        text(g, "CC RATE", 1306.0f, 238.0f, 11.5f, P);
        text(g, "FAST", 1344.0f, 264.0f, 10.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "DIN", 1344.0f, 291.0f, 10.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "KNOB FOLLOW", 1430.0f, 238.0f, 11.5f, P, true, 110.0f);
        text(g, "ON", 1468.0f, 264.0f, 10.5f, PS, true, 40.0f, juce::Justification::centredLeft);
        text(g, "OFF", 1468.0f, 291.0f, 10.5f, PS, true, 40.0f, juce::Justification::centredLeft);
        text(g, "USB  /  5-PIN", 1306.0f, 316.0f, 10.0f, PS, true, 90.0f);
        text(g, "REST FOLLOWS THE SYNTH", 1440.0f, 316.0f, 10.0f, PS, true, 130.0f);

        /* LANES */
        for (int i = 0; i < kLanes; ++i) {
            const float x0 = laneX(i), xa = x0 + 50.0f, xb = x0 + 138.0f;
            if (i > 0 && i != 4) {
                g.setColour(P.withAlpha(0.28f));
                g.drawLine(x0, LY0 + 14.0f, x0, LY1 - 10.0f, 1.0f);
            }
            /* the lane's number, a dot of its colour (its trace in the scope) */
            text(g, juce::String(i + 1), x0 + 18.0f, 364.0f, 17.0f, P, true, 24.0f);
            g.setColour(col::lane(i).withAlpha(0.85f));
            g.fillEllipse(x0 + 14.5f, 377.0f, 7.0f, 7.0f);
            text(g, "MODE", x0 + 36.0f, 508.0f, 10.5f, P, true, 60.0f);
            text(g, "DUCK", x0 + 60.0f, 528.0f, 10.0f, PS, true, 40.0f, juce::Justification::centredLeft);
            text(g, "LIFT", x0 + 60.0f, 555.0f, 10.0f, PS, true, 40.0f, juce::Justification::centredLeft);
            text(g, "RELEASE", x0 + 118.0f, 508.0f, 10.5f, P, true, 70.0f);
            text(g, "BEAT", x0 + 142.0f, 528.0f, 10.0f, PS, true, 40.0f, juce::Justification::centredLeft);
            text(g, "MS", x0 + 142.0f, 555.0f, 10.0f, PS, true, 40.0f, juce::Justification::centredLeft);
            const char *lab[8] = {"DEPTH", "REST", "ATTACK", "HOLD", "RELEASE", "TENSION", "TIMING", "VELOCITY"};
            const float dia[8] = {46.0f, 34.0f, 34.0f, 34.0f, 38.0f, 34.0f, 32.0f, 32.0f};
            for (int k = 0; k < 8; ++k) {
                float cx = (k % 2) ? xb : xa, cy = ROWS[k / 2];
                text(g, lab[k], cx, cy - dia[k] * 0.5f - 13.0f, 11.0f, P, true, 84.0f);
                g.setColour(P.withAlpha(0.7f));
                ticks(cx, cy, dia[k] * 0.5f + 4.5f, k == 5 ? 2 : (k == 6 ? 3 : 10));   /* (TIMING: -50, 0, +50, +100) */
            }
        }

        /* the name, the maker */
        {
            g.setFont(lcdFont(30.0f));
            g.setColour(P);
            g.drawText("PUMP3", juce::Rectangle<float>(58.0f, 898.0f, 120.0f, 34.0f), juce::Justification::centredLeft);
            text(g, juce::String::fromUTF8("HARDWARE SIDECHAIN  \xc2\xb7  NO COMPRESSOR"), 150.0f, 916.0f, 10.5f, PS, true, 300.0f, juce::Justification::centredLeft);
            text(g, "SWTD AUDIO", 800.0f, 916.0f, 10.5f, PS, true, 160.0f);
            g.setFont(font(13.0f, true).withExtraKerningFactor(0.12f));
            g.setColour(P.withAlpha(0.9f));
            g.drawText("SWTDR34MZ", juce::Rectangle<float>(1340.0f, 902.0f, 206.0f, 26.0f), juce::Justification::centredRight);
        }
    }
    {
        /* the print's wear: thinner where fingers rub, never gone */
        juce::Image::BitmapData bd(ink, juce::Image::BitmapData::readWrite);
        dfui::parallelRows(ink.getHeight(), [&](int y) {
            for (int x = 0; x < ink.getWidth(); ++x) {
                auto c = bd.getPixelColour(x, y);
                if (c.getAlpha() == 0)
                    continue;
                float ux = area.getX() + (float)x / sc, uy = area.getY() + (float)y / sc;
                float n = 0.5f + 0.5f * std::sin(ux * 0.11f + std::sin(uy * 0.07f) * 3.0f) * std::sin(uy * 0.13f + ux * 0.02f);
                int px = (int)(ux * 2.0f), py = (int)(uy * 2.0f);
                float speck = (float)((juce::uint32)((juce::uint32)px * 73856093u ^ (juce::uint32)py * 19349663u) % 1000u) / 1000.0f;
                float keep = 0.88f + 0.12f * n - (speck > 0.996f ? 0.35f : 0.0f);
                bd.setPixelColour(x, y, c.withMultipliedAlpha(juce::jlimit(0.3f, 1.0f, keep)));
            }
        });
    }
    juce::Graphics g(face);
    g.drawImageAt(ink, 0, 0);
    g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
    /* the dirt that gathers round what stands on the panel: a ring round each knob's foot, a seam round the buttons */
    {
        uint32_t ds = 555u;
        auto ringAt = [&](juce::Point<float> c, float rad, float strength) {
            float j = dfui::jitter(ds, 1), k = dfui::jitter(ds, 2);
            ds = ds * 1664525u + 1013904223u;
            juce::ColourGradient cg(juce::Colour(0x00000000), c.x + j * 2.0f, c.y + k * 2.0f, juce::Colour(0x00000000), c.x + j * 2.0f + rad + 9.0f, c.y, true);
            cg.addColour(rad / (rad + 9.0f), juce::Colour::fromFloatRGBA(0.02f, 0.04f, 0.04f, 0.0f));
            cg.addColour((rad + 1.5f) / (rad + 9.0f), juce::Colour::fromFloatRGBA(0.02f, 0.04f, 0.04f, strength * (0.7f + 0.3f * j)));
            g.setGradientFill(cg);
            g.fillEllipse(juce::Rectangle<float>((rad + 9.0f) * 2.0f, (rad + 9.0f) * 2.0f).withCentre(c.translated(j * 2.0f, k * 2.0f)));
        };
        for (auto *k : knobs)
            ringAt(k->getBounds().toFloat().getCentre(), k->d * 0.5f, 0.35f);
        for (auto *sw : switches)
            ringAt(sw->getBounds().toFloat().getCentre(), 7.6f * Switch::SIZE, 0.2f);
        for (auto *b : buttons) {
            auto r = juce::Rectangle<float>(b->w, b->h).withCentre(b->getBounds().toFloat().getCentre());
            for (int i = 0; i < 3; ++i) {
                g.setColour(juce::Colour::fromFloatRGBA(0.02f, 0.03f, 0.03f, 0.22f / (float)(i + 1)));
                g.drawRoundedRectangle(r.expanded(1.0f + 1.6f * (float)i), 3.0f + (float)i, 1.6f);
            }
        }
        /* the displays and the scope sit in cut-outs: a dark rim round each */
        for (auto *l : lcds) {
            auto r = l->getBounds().toFloat();
            g.setColour(juce::Colour::fromFloatRGBA(0.0f, 0.02f, 0.02f, 0.35f));
            g.drawRoundedRectangle(r.expanded(1.2f), 4.0f, 1.8f);
            g.setColour(juce::Colours::white.withAlpha(0.06f));
            g.drawLine(r.getX() + 2.0f, r.getBottom() + 1.8f, r.getRight() - 2.0f, r.getBottom() + 1.8f, 0.8f);
        }
        auto sr = scope->getBounds().toFloat();
        g.setColour(juce::Colour::fromFloatRGBA(0.0f, 0.02f, 0.02f, 0.4f));
        g.drawRoundedRectangle(sr.expanded(1.5f), 7.0f, 2.5f);
    }
    /* the scratches, the dust (on the front, between the parts - they stand above it) */
    auto front = juce::Rectangle<float>(dfui::WOOD, 0.0f, (float)W - 2.0f * dfui::WOOD, (float)H);
    dfui::drawScratches(g, front, 60, 4321u, false);
    dfui::drawDust(g, front, 1300, 1234u, sc);
    return face;
}

void Panel::paint(juce::Graphics &g)
{
    const float density = physScale(g);
    if (sharp.moving || (lastDensity > 0.0f && std::fabs(density - lastDensity) > 0.001f))
        dfui::markMotion();
    lastDensity = density;
    const float full = dfui::bucket(juce::jlimit(0.5f, 3.0f, sharp.full(density)));
    if (bg.isNull() || (!dfui::inMotion() && std::fabs(full - bgScale) > 0.01f)) {
        bgScale = full;
        bg = makeBackground({0.0f, 0.0f, (float)W, (float)H}, full);
    }
    g.drawImage(bg, getLocalBounds().toFloat());
    sharp.draw(g, density, bgScale, [this](juce::Graphics &zg, float zd) {
        auto part = sharp.r.expanded(4.0f).getIntersection({0.0f, 0.0f, (float)W, (float)H});
        auto img = makeBackground(part, juce::jmin(zd, 6.0f));
        zg.drawImage(img, part);
    }, dfui::inMotion());
}

std::vector<szoom::Section> Panel::zoomSections() const
{
    std::vector<szoom::Section> v;
    auto f = font(15.0f, true);
    auto add = [&](juce::Rectangle<float> area, const char *name, float x, float y, float w = 0.0f) {
        v.push_back({area, szoom::tabFor(name, f, x, y, 18.0f, juce::Justification::centredLeft, w)});
    };
    /* (the tab where the frame's name is printed: 20 in from the frame's corner) */
    add({KX0, TOP, KX1 - KX0, TOP_BOTTOM - TOP}, "KICK", KX0 + 20.0f, TOP - 0.5f);
    add({PX0, TOP, PX1 - PX0, TOP_BOTTOM - TOP}, "PUMP", PX0 + 20.0f, TOP - 0.5f);
    add({KX0, LY0 - 9.0f, LW * 4.0f - 5.0f, LY1 - LY0 + 9.0f}, "LANES 1 - 4", KX0 + 20.0f, LY0 - 8.5f);
    add({KX0 + LW * 4.0f + 5.0f, LY0 - 9.0f, LW * 4.0f - 5.0f, LY1 - LY0 + 9.0f}, "LANES 5 - 8", KX0 + LW * 4.0f + 25.0f, LY0 - 8.5f);
    return v;
}
} // namespace pui
