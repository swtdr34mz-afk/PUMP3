/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
/* A preset is how the rig pumps: per lane the target, depth, DUCK / LIFT, shape, tension, attack, hold, release,
 * sync and velocity, and the GRID pattern. Never which devices there are, their channels, outputs, rest values,
 * timing or whether they are on: that is the rig, it stays when a preset changes.
 *
 * Lanes by role in the factory presets: 1 BASS, 2 PAD, 3 LEAD, 4 KEYS, 5 ARP, 6 FX, 7 DRONE, 8 VOX. */
#pragma once
#include "../core/Pump.h"
#include <juce_core/juce_core.h>

namespace pump
{
struct LaneSound {
    int target = TG_VOLUME, cc = 1;
    float depth = 0.6f;
    int mode = MD_DUCK, shape = SH_PUMP;
    float tension = 0.0f, attackMs = 1.0f, holdMs = 0.0f;
    bool sync = true;
    float release = 0.545f;      /* (the knob: 1/8 when synced) */
    float velo = 0.3f;
};

struct Preset {
    juce::String name;
    std::array<LaneSound, kLanes> lanes;
    std::array<bool, kSteps> grid{{true, false, false, false, true, false, false, false, true, false, false, false, true, false, false, false}};
};

/* the knob position for a note length (sync) */
inline float notePos(int note) { return (float)note / (float)(kNotes - 1); }

const std::vector<Preset> &factoryPresets();
juce::XmlElement toXml(const Preset &p);
bool fromXml(const juce::XmlElement &x, Preset &p);
juce::String gridText(const std::array<bool, kSteps> &g);
void gridFrom(const juce::String &s, std::array<bool, kSteps> &g);
} // namespace pump
