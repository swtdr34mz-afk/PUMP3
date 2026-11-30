/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
#include "Presets.h"

namespace pump
{
namespace
{
/* note lengths (index into noteName): */
enum { N64, N32, N16T, N16, N8T, N16D, N8, N4T, N8D, N4, N2, NBAR };

LaneSound L(int target, int depthPct, int mode, int shape, float tension, int note, float attack = 1.0f, float hold = 0.0f, float velo = 0.3f)
{
    LaneSound s;
    s.target = target;
    s.depth = (float)depthPct / 100.0f;
    s.mode = mode;
    s.shape = shape;
    s.tension = tension;
    s.release = notePos(note);
    s.sync = true;
    s.attackMs = attack;
    s.holdMs = hold;
    s.velo = velo;
    return s;
}
Preset P(const char *name, std::array<LaneSound, kLanes> l, const char *grid = "1000100010001000")
{
    Preset p;
    p.name = name;
    p.lanes = l;
    gridFrom(grid, p.grid);
    return p;
}
constexpr int V = TG_VOLUME, E = TG_EXPRESSION, C = TG_CUTOFF;
constexpr int D = MD_DUCK, U = MD_LIFT;
} // namespace

const std::vector<Preset> &factoryPresets()
{
    static const std::vector<Preset> list = [] {
        std::vector<Preset> v;
        /*                         BASS                         PAD                           LEAD                          KEYS                          ARP                           FX                            DRONE                         VOX */
        v.push_back(P("CLASSIC PUMP", {L(V, 85, D, SH_PUMP, 0.0f, N8), L(V, 70, D, SH_PUMP, 0.0f, N8), L(V, 45, D, SH_PUMP, 0.0f, N8), L(V, 55, D, SH_PUMP, 0.0f, N8),
                                       L(V, 50, D, SH_PUMP, 0.0f, N8), L(V, 60, D, SH_PUMP, 0.0f, N8), L(V, 75, D, SH_PUMP, 0.0f, N8), L(V, 35, D, SH_PUMP, 0.0f, N8)}));
        v.push_back(P("TECHNO PRESSURE", {L(V, 95, D, SH_PUMP, 0.45f, N8), L(V, 80, D, SH_PUMP, 0.35f, N8), L(V, 55, D, SH_PUMP, 0.3f, N16D), L(V, 60, D, SH_PUMP, 0.3f, N8),
                                          L(V, 60, D, SH_PUMP, 0.3f, N16D), L(V, 70, D, SH_PUMP, 0.4f, N8), L(V, 90, D, SH_PUMP, 0.5f, N8), L(V, 40, D, SH_PUMP, 0.2f, N16D)}));
        v.push_back(P("DEEP HOUSE BREATH", {L(V, 70, D, SH_SMOOTH, -0.2f, N4, 4.0f), L(V, 60, D, SH_SMOOTH, -0.1f, N4, 6.0f), L(V, 35, D, SH_SMOOTH, -0.2f, N8D, 4.0f),
                                            L(V, 55, D, SH_SMOOTH, -0.2f, N4, 5.0f), L(V, 45, D, SH_SMOOTH, -0.2f, N8D, 4.0f), L(V, 50, D, SH_SMOOTH, 0.0f, N4, 6.0f),
                                            L(V, 65, D, SH_SMOOTH, 0.0f, N4, 8.0f), L(V, 25, D, SH_SMOOTH, -0.3f, N8D, 5.0f)}));
        v.push_back(P("FILTER LIFT", {L(V, 80, D, SH_PUMP, 0.0f, N8), L(C, 55, U, SH_SMOOTH, 0.0f, N8, 3.0f), L(C, 35, U, SH_PUMP, 0.0f, N16D), L(C, 40, U, SH_SMOOTH, 0.0f, N8, 3.0f),
                                      L(C, 50, U, SH_PUMP, 0.2f, N16D), L(C, 70, U, SH_SMOOTH, 0.0f, N8), L(C, 60, U, SH_SMOOTH, 0.2f, N8), L(V, 30, D, SH_PUMP, 0.0f, N16D)}));
        v.push_back(P("TRANCE GATE", {L(V, 90, D, SH_GATE, 0.0f, N16, 0.5f), L(V, 100, D, SH_GATE, 0.0f, N16, 0.5f), L(V, 80, D, SH_GATE, 0.0f, N16, 0.5f), L(V, 85, D, SH_GATE, 0.0f, N16, 0.5f),
                                      L(V, 70, D, SH_GATE, 0.0f, N16, 0.5f), L(V, 90, D, SH_GATE, 0.0f, N16, 0.5f), L(V, 95, D, SH_GATE, 0.0f, N16, 0.5f), L(V, 50, D, SH_GATE, 0.0f, N16, 0.5f)},
                      "1010101010101010"));
        v.push_back(P("HALF-TIME SWELL", {L(V, 80, D, SH_SMOOTH, 0.3f, N2, 6.0f), L(V, 75, D, SH_SMOOTH, 0.35f, N2, 8.0f), L(V, 50, D, SH_SMOOTH, 0.3f, N4, 6.0f), L(V, 60, D, SH_SMOOTH, 0.3f, N2, 6.0f),
                                          L(V, 50, D, SH_SMOOTH, 0.3f, N4, 6.0f), L(C, 60, U, SH_SMOOTH, 0.3f, N2, 10.0f), L(V, 70, D, SH_SMOOTH, 0.4f, N2, 8.0f), L(V, 30, D, SH_SMOOTH, 0.3f, N4, 6.0f)},
                      "1000000010000000"));
        v.push_back(P("SUBTLE GLUE", {L(V, 30, D, SH_PUMP, 0.0f, N16D, 2.0f), L(V, 25, D, SH_PUMP, 0.0f, N16D, 2.0f), L(V, 15, D, SH_PUMP, 0.0f, N16D, 2.0f), L(V, 20, D, SH_PUMP, 0.0f, N16D, 2.0f),
                                      L(V, 20, D, SH_PUMP, 0.0f, N16D, 2.0f), L(V, 25, D, SH_PUMP, 0.0f, N16D, 2.0f), L(V, 30, D, SH_PUMP, 0.0f, N8, 2.0f), L(V, 12, D, SH_PUMP, 0.0f, N16D, 2.0f)}));
        v.push_back(P("BOUNCE & BREATHE", {L(V, 75, D, SH_BOUNCE, 0.0f, N8D), L(V, 65, D, SH_BOUNCE, 0.1f, N8D, 2.0f), L(V, 45, D, SH_BOUNCE, 0.0f, N8), L(V, 55, D, SH_BOUNCE, 0.0f, N8D),
                                           L(V, 50, D, SH_BOUNCE, 0.0f, N8), L(V, 60, D, SH_BOUNCE, 0.1f, N8D), L(V, 70, D, SH_BOUNCE, 0.2f, N8D, 2.0f), L(V, 30, D, SH_BOUNCE, 0.0f, N8)}));
        v.push_back(P("DUB SPACE", {L(V, 70, D, SH_SMOOTH, -0.3f, N4), L(E, 55, D, SH_SMOOTH, -0.4f, N4, 5.0f), L(E, 40, D, SH_SMOOTH, -0.4f, N8D, 4.0f), L(E, 50, D, SH_SMOOTH, -0.4f, N4, 5.0f),
                                    L(C, 45, D, SH_SMOOTH, -0.2f, N8D, 4.0f), L(C, 65, D, SH_SMOOTH, -0.3f, N4, 6.0f), L(E, 60, D, SH_SMOOTH, -0.2f, N4, 8.0f), L(E, 30, D, SH_SMOOTH, -0.4f, N8D, 5.0f)}));
        v.push_back(P("HARD SIDECHAIN", {L(V, 100, D, SH_PUMP, 0.8f, N8D, 0.5f, 0.0f, 0.1f), L(V, 100, D, SH_PUMP, 0.8f, N8D, 0.5f, 0.0f, 0.1f), L(V, 90, D, SH_PUMP, 0.7f, N8, 0.5f, 0.0f, 0.1f),
                                         L(V, 95, D, SH_PUMP, 0.8f, N8D, 0.5f, 0.0f, 0.1f), L(V, 90, D, SH_PUMP, 0.7f, N8, 0.5f, 0.0f, 0.1f), L(V, 100, D, SH_PUMP, 0.8f, N8D, 0.5f, 0.0f, 0.1f),
                                         L(V, 100, D, SH_PUMP, 0.9f, N8D, 0.5f, 0.0f, 0.1f), L(V, 60, D, SH_PUMP, 0.6f, N8, 0.5f, 0.0f, 0.1f)}));
        v.push_back(P("OFFBEAT BOUNCE", {L(V, 60, D, SH_PUMP, 0.0f, N16), L(V, 55, D, SH_LINEAR, 0.0f, N16D), L(C, 45, U, SH_PUMP, 0.0f, N16), L(V, 50, D, SH_LINEAR, 0.0f, N16D),
                                         L(C, 55, U, SH_PUMP, 0.0f, N16), L(V, 50, D, SH_LINEAR, 0.0f, N16D), L(V, 55, D, SH_PUMP, 0.0f, N16D), L(V, 25, D, SH_LINEAR, 0.0f, N16)},
                      "0010001000100010"));
        v.push_back(P("BROKEN BEAT", {L(V, 85, D, SH_PUMP, 0.2f, N16D), L(V, 65, D, SH_SMOOTH, 0.0f, N8), L(V, 45, D, SH_PUMP, 0.2f, N16), L(V, 55, D, SH_PUMP, 0.1f, N16D),
                                      L(V, 50, D, SH_PUMP, 0.2f, N16), L(C, 55, U, SH_PUMP, 0.0f, N16D), L(V, 70, D, SH_SMOOTH, 0.1f, N8), L(V, 30, D, SH_PUMP, 0.0f, N16)},
                      "1000001000100100"));
        return v;
    }();
    return list;
}

juce::String gridText(const std::array<bool, kSteps> &g)
{
    juce::String s;
    for (bool b : g)
        s << (b ? "1" : "0");
    return s;
}

void gridFrom(const juce::String &s, std::array<bool, kSteps> &g)
{
    for (int i = 0; i < kSteps; ++i)
        g[(size_t)i] = i < s.length() && s[i] == '1';
}

juce::XmlElement toXml(const Preset &p)
{
    juce::XmlElement x("PUMP3PRESET");
    x.setAttribute("version", 1);
    x.setAttribute("name", p.name);
    x.setAttribute("grid", gridText(p.grid));
    for (int i = 0; i < kLanes; ++i) {
        const auto &l = p.lanes[(size_t)i];
        auto *e = x.createNewChildElement("LANE");
        e->setAttribute("i", i + 1);
        e->setAttribute("target", targetName(l.target));
        e->setAttribute("cc", l.cc);
        e->setAttribute("depth", l.depth);
        e->setAttribute("mode", l.mode == MD_LIFT ? "LIFT" : "DUCK");
        e->setAttribute("shape", shapeName(l.shape));
        e->setAttribute("tension", l.tension);
        e->setAttribute("attack", l.attackMs);
        e->setAttribute("hold", l.holdMs);
        e->setAttribute("sync", l.sync);
        e->setAttribute("release", l.release);
        e->setAttribute("velo", l.velo);
    }
    return x;
}

bool fromXml(const juce::XmlElement &x, Preset &p)
{
    if (!x.hasTagName("PUMP3PRESET"))
        return false;
    p.name = x.getStringAttribute("name", "PRESET");
    gridFrom(x.getStringAttribute("grid", "1000100010001000"), p.grid);
    auto find = [](const juce::String &s, const char *(*name)(int), int n) {
        for (int i = 0; i < n; ++i)
            if (s.equalsIgnoreCase(name(i)))
                return i;
        return 0;
    };
    for (auto *e : x.getChildWithTagNameIterator("LANE")) {
        int i = e->getIntAttribute("i", 0) - 1;
        if (i < 0 || i >= kLanes)
            continue;
        auto &l = p.lanes[(size_t)i];
        l.target = find(e->getStringAttribute("target"), targetName, kTargets);
        l.cc = juce::jlimit(0, 127, e->getIntAttribute("cc", 1));
        l.depth = (float)juce::jlimit(0.0, 1.0, e->getDoubleAttribute("depth", 0.6));
        l.mode = e->getStringAttribute("mode").equalsIgnoreCase("LIFT") ? MD_LIFT : MD_DUCK;
        l.shape = find(e->getStringAttribute("shape"), shapeName, kShapes);
        l.tension = (float)juce::jlimit(-1.0, 1.0, e->getDoubleAttribute("tension", 0.0));
        l.attackMs = (float)juce::jlimit(0.0, 50.0, e->getDoubleAttribute("attack", 1.0));
        l.holdMs = (float)juce::jlimit(0.0, 250.0, e->getDoubleAttribute("hold", 0.0));
        l.sync = e->getBoolAttribute("sync", true);
        l.release = (float)juce::jlimit(0.0, 1.0, e->getDoubleAttribute("release", 0.545));
        l.velo = (float)juce::jlimit(0.0, 1.0, e->getDoubleAttribute("velo", 0.3));
    }
    return true;
}
} // namespace pump
