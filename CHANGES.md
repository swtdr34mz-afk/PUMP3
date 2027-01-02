# PUMP3 – changes

The newest first. To release a new version: raise the number in VERSION and put its notes here under
"## <the new number>". After the merge into main the release is made by itself (build.yml), the downloads are
built into it, and the Discord post follows.

## Unreleased

## 1.6
- Closing the plugin window while a menu is open no longer risks a crash <!-- no-announce -->

## 1.5
- The window opens a little smaller the first time, so it leaves room for the DAW. The size you set yourself stays. <!-- no-announce -->

## 1.4
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner one picture is stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.3
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.2
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.1.1
- New: a small Ko-fi button in front of A-. <!-- no-announce -->

## 1.1.0
- New look: dark glass panel with glowing dot-matrix headings, ring knobs and lit switches, the same style as C0PYC4T and HERZRASEN.

## 1.0.1
<!-- no-announce -->
Mac: the installer now puts the VST3 into VST3/SWTDR34MZ, next to the other swtdr34mz plugins, and removes an older copy lying directly in VST3.

## 1.0.0
The first PUMP3: sidechain for hardware, no compressor. Your whole rig pumps with the kick, by MIDI CC.
The kick from a MIDI note (LEARN), from the kick's audio (main input or side-chain, THRESHOLD and FOCUS) or from PUMP3's own 16-step GRID on the beat.
Eight lanes, one per device: VOLUME, EXPRESSION, CUTOFF or any CC, DUCK or LIFT, five shapes (PUMP, SMOOTH, LINEAR, GATE, BOUNCE), DEPTH, REST, ATTACK, HOLD, RELEASE in beats or ms, TENSION, VELOCITY.
TIMING per lane, early or late; PREDICT learns where the kicks fall, so slow synths can get their CC before the kick.
The beat from the DAW, from MIDI clock (BR41NROD, a drum machine) or from its own clock.
Through the DAW or straight to a hardware MIDI port per lane (for Ableton and the app).
CC RATE: FAST for USB, DIN for 5-pin cables. KNOB FOLLOW: the synth's own knob sets the lane's REST.
BR41NROD: fill the lanes with your rig. SYNC0P: every lane's TIMING from the measured latencies.
The scope: every lane's curve live, the kicks as ticks. AMOUNT and BYPASS for the whole rig.
Phone remote (PHONE): AMOUNT, BYPASS, lanes on/off, depths and presets on your phone over Wi-Fi.
12 factory presets, your own presets, preset folder import; presets never touch your rig.
A photoreal rack unit: petrol green powder coat, brushed aluminium rack ears, masking-tape names. Section zoom, the window size is kept, right click any knob for MIDI learn.
VST3 for Windows, the Mac and Linux, AU, LV2, the app on the Mac and Linux; a Mac installer (.pkg).
