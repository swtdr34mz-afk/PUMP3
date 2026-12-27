# PUMP3 · SWTD AUDIO

**Sidechain for hardware, no compressor.** PUMP3 listens to your kick (a MIDI note, the kick's audio, or its own
step pattern on the beat) and sends every synth in your rig its own volume or filter curve as MIDI CC. The whole rig
pumps with the kick. Per device you set how deep, which curve shape, how fast it comes back and when, and with
[SYNC0P](https://github.com/swtdr34mz-afk/SYNC0P) even the latency of each device is taken care of.
Spoken "pump". Free, offline, no account, no tracking. VST3 and the app on Windows, macOS and Linux, AU on the Mac,
LV2 on Linux.

**Download:** [Releases](https://github.com/swtdr34mz-afk/PUMP3/releases/latest) ·
**All plugins in one app:** [P0RT4L](https://swtdr34mz-afk.github.io/#p0rt4l) ·
**Bugs & ideas:** [Discord](https://discord.gg/QEp8KqBcdG) · **Support:** [Ko-fi](https://ko-fi.com/swtdr34mz)

![PUMP3](docs/pump3.png)

## How it works

1. Put PUMP3 on a track in your DAW. Its audio passes through untouched.
2. **KICK FROM** (the three-way switch):
   - **MIDI**: the kick's note (36 by default, any channel; **LEARN** takes the next note that comes in). Put PUMP3
     on the track that plays your drum machine: the notes pass on to it.
   - **AUDIO**: the kick's sound, on PUMP3's input or its **Kick** side-chain. **THRESHOLD** sets when a hit counts,
     **FOCUS** is the low-pass that listens to the kick only (hats and snares stay out).
   - **GRID**: PUMP3's own 16 steps on the beat (four-on-the-floor to start with). It follows the DAW, MIDI clock
     coming in (BR41NROD, a drum machine), or its own clock (**RUN**, **OWN BPM**).
3. Each of the eight **lanes** is one device. Click the tape with its name: rename it, take it from your BR41NROD
   rig, set its MIDI channel and where its CCs go: **through the DAW** (PUMP3's MIDI out) or **straight to a MIDI
   port** (for DAWs that don't pass a plugin's MIDI on, and for the app with several synths).
4. Turn the lane **ON**. That's it: the lane's device pumps.

## Per lane

- **Target**: VOLUME (CC 7), EXPRESSION (CC 11), CUTOFF (CC 74) or any other CC (click the display). The bar shows
  the value right now, the tick the REST value.
- **Shape**: PUMP (the classic), SMOOTH (a breath), LINEAR, GATE (down, held, back at once), BOUNCE (back with a small
  push over the top).
- **MODE**: DUCK pulls the value down with the kick, LIFT pushes it up (a filter that opens on every kick).
- **DEPTH** how far, **REST** the value between kicks, **ATTACK** how fast it goes down, **HOLD** how long it stays,
  **RELEASE** how long it takes to come back: in beats (**BEAT**: 1/64 to 1 bar, follows the tempo) or in ms,
  **TENSION** bends the way back (+ stays down longer, - lets go sooner), **VELOCITY** how much a softer kick dips
  less.
- **TIMING**: + plays the curve later than the kick, - earlier. Early needs to know the kick before it comes: on
  GRID it always does; on MIDI and AUDIO switch **PREDICT** on. PREDICT learns in one bar where the kicks fall
  (with the beat from the DAW or MIDI clock) and starts those lanes early; a kick it didn't see coming starts them at
  once. The GRID steps light up dimly where PREDICT expects a kick.

## The pump

- **AMOUNT**: all lanes' depth at once. Automate it, or put it on your phone.
- **BYPASS**: every device back at its REST value.
- **CC RATE**: FAST for USB (a CC every millisecond), DIN for 5-pin cables (lanes sharing one cable share its
  speed, so nothing piles up and arrives late).
- **KNOB FOLLOW**: turn the synth's own volume or cutoff knob and its lane's REST follows (the synth's MIDI out has to
  reach PUMP3). PUMP3's own CCs coming back through a MIDI thru are ignored.
- The **scope** shows every lane's value over the last seconds, the kicks as ticks.

## SWTD AUDIO

- **BR41NROD** (bar on top): *Fill the lanes with my rig* takes the devices of your BR41NROD rig, with their
  names and channels (drum machines last, off). Or pick one device per lane from the tape's menu.
- **SYNC0P** (bar on top): after you measured your rig in SYNC0P, *Time every lane from SYNC0P's measurements*
  sets each lane's TIMING so its dip lands with the kick: a slower synth gets its CC earlier. Tell it where the kick
  plays (*The kick plays on*: the DAW, or one of your devices). Lanes are found by their port or name.
- **PHONE**: a phone on the same Wi-Fi scans the QR code and gets AMOUNT, BYPASS, the lanes on/off, their depth and
  the presets. **EDIT** on the phone makes it your own page.

## Presets

Presets are how the rig pumps (the lanes' target, depth, shape, curve and the GRID pattern), never your rig: the
names, channels, outputs, REST, TIMING and which lanes are on stay when you change presets. The factory presets think
of the lanes as 1 BASS, 2 PAD, 3 LEAD, 4 KEYS, 5 ARP, 6 FX, 7 DRONE, 8 VOX. **SAVE** keeps your own in
*Documents/SWTD AUDIO/PUMP3 Presets*; the list has *Import a folder of presets* to bring in others.

Right click any knob or switch for your DAW's menu (MIDI learn, automation). Click a section's name to zoom in;
**A-** / **A+** or the window's corner for the size (it is kept).

## Good to know

- **Ableton Live**: Live does not pass an audio effect's MIDI on. Send the lanes **straight to a MIDI port** (and
  free that port in Live's MIDI preferences on Windows, where a port can be open in one program only).
- **FL Studio**: set the wrapper's MIDI output port, or send the lanes straight to the port.
- When it loads and when a lane is switched on, PUMP3 sends each device its REST value once.
- **macOS**: the installer (.pkg) puts the VST3, AU and the app where they belong, no Terminal step. The app asks
  once for the audio input (for AUDIO): allow it.

## Building

Needs CMake 3.22+ and a C++17 compiler. JUCE 8.0.10 is downloaded automatically (or `-DPUMP3_JUCE_DIR=...`).

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests
```

`-DPUMP3_SNAPSHOT=ON` builds `Pump3Shot`: the editor as PNGs without a window, and the processor's self test
(`Pump3Shot --selftest`).

Unofficial and independent. MPL-2.0. Fonts: Fira Sans and Barlow Condensed (SIL Open Font License).
Made by swtdr34mz · SWTD AUDIO.
