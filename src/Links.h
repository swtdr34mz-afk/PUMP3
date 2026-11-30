/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3 · SWTD AUDIO) */
/* The other SWTD AUDIO tools, read only (PUMP3 never changes their files). Both live in the shared "SWTD AUDIO"
 * settings folder:
 *  - BR41NROD keeps the rig in "BR41NROD Setlist.json": devices with their port name, role and channel. A lane picks
 *    a device from there and gets its name, channel and (if wanted) its port.
 *  - SYNC0P leaves "SYNC0P Offsets.json": per device how late it plays (latencyMs). From that PUMP3 sets every lane's
 *    TIMING so its dip lands with the kick: a slower synth gets its CC earlier. */
#pragma once
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

namespace pump::link
{
struct Device {
    juce::String port, role;
    int channel = 1;
};
struct Latency {
    juce::String port;
    double latencyMs = 0.0;
};

inline juce::File settingsFolder()
{
    /* (the folder BR41NROD, SYNC0P and T0X1C use: their PropertiesFile options) */
    juce::PropertiesFile::Options o;
    o.applicationName = "BR41NROD";
    o.folderName = "SWTD AUDIO";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    return o.getDefaultFile().getParentDirectory();
}

inline juce::Array<Device> br41nrodDevices()
{
    juce::Array<Device> list;
    auto f = settingsFolder().getChildFile("BR41NROD Setlist.json");
    if (!f.existsAsFile())
        return list;
    auto v = juce::JSON::parse(f.loadFileAsString());
    if (auto *arr = v.getProperty("devices", {}).getArray())
        for (auto &d : *arr) {
            Device x;
            x.port = d.getProperty("port", {}).toString();
            x.role = d.getProperty("role", "Synth").toString();
            x.channel = juce::jlimit(1, 16, (int)d.getProperty("channel", 1));
            if (x.port.isNotEmpty())
                list.add(x);
        }
    return list;
}

inline juce::File sync0pFile() { return settingsFolder().getChildFile("SYNC0P Offsets.json"); }

inline juce::Array<Latency> sync0pLatencies()
{
    juce::Array<Latency> list;
    auto f = sync0pFile();
    if (!f.existsAsFile())
        return list;
    auto v = juce::JSON::parse(f.loadFileAsString());
    if (v.getProperty("format", {}).toString() != "swtd-sync0p-offsets")
        return list;
    if (auto *arr = v.getProperty("devices", {}).getArray())
        for (auto &d : *arr) {
            Latency x;
            x.port = d.getProperty("port", {}).toString();
            x.latencyMs = (double)d.getProperty("latencyMs", 0.0);
            if (x.port.isNotEmpty())
                list.add(x);
        }
    return list;
}

/* a lane's device in a list of port names: the same name, or one containing the other ("MINILOGUE" in
 * "minilogue xd MIDI 1") */
inline int match(const juce::StringArray &ports, const juce::String &a, const juce::String &b = {})
{
    for (auto &want : {a, b}) {
        if (want.trim().isEmpty())
            continue;
        for (int i = 0; i < ports.size(); ++i)
            if (ports[i].equalsIgnoreCase(want))
                return i;
        for (int i = 0; i < ports.size(); ++i)
            if (ports[i].containsIgnoreCase(want.trim()) || want.containsIgnoreCase(ports[i].trim()))
                return i;
    }
    return -1;
}
} // namespace pump::link
