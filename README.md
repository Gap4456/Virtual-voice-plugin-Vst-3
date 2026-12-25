# Humming · Windows x64 VST3 · 0.1.0 alpha

A MIDI instrument by Gap4456 built around an Oskyn panel. The original HTML experiments are still here. [Humming 5.4](Humming-5.4.html) is the browser reference.

## FL Studio on Windows

1. Download [Humming.vst3](Humming.vst3) using **Download raw file**. This is a single unsigned Windows x64 plugin.
2. Copy the file to `C:\Program Files\Common Files\VST3\`.
3. Open **Options → Manage plugins → Find installed plugins**, then add **Humming** as an instrument in the Channel Rack.
4. Start with a low monitoring level. Play MIDI note 50 (D3 with middle C as C4) or draw a sustained note in Piano Roll. The plugin waits for MIDI.

## Controls

Click either side of the bank or preset display to cycle. Use the panel arrows to load complete presets. Host automation of the preset index alone does not recall the other parameters. Drag the sliders and drag vertically on the knobs.

- Four banks include Mosquito, Pikachu choir, Tev ir auzas Laidarāi and Male A to O. The fourth opens on Dead Space 2. Eksorcisms is on the second bank.
- Dread adds pitch drift. Voices sets 1–64 layers per note. The instrument handles 16 simultaneous notes. Start with 6–12 layers to limit CPU usage.
- Blend changes the vowel, octave balance or sample pitch depending on the bank. Breath adds noise.
- Speed controls vowel motion or sample playback. Pulse follows host tempo and switches off at minimum. Debth controls modulation intensity.
- Decay darkens the sound, Space adds stereo echoes and Volume controls output.

## Build and tests

From native/ run `sh build.sh` with Zig 0.13.0 available as zig on Linux. It writes Humming.vst3 in that directory. The checked-in raw files embed the panel and samples. Regeneration is optional and uses assets.py with Python, Playwright, Chromium, Pillow and FFmpeg. The asset sizes and sample rate must match main.cpp.

Linux audio test with Python pedalboard and numpy, from native/

```sh
mkdir -p /tmp/Humming.vst3/Contents/x86_64-linux
g++ -std=c++17 -I. -O2 -shared -fPIC main.cpp -o /tmp/Humming.vst3/Contents/x86_64-linux/Humming.so
python test.py /tmp/Humming.vst3
```

The audio core was checked on Linux at 44.1 and 48 kHz. Windows and FL Studio testing is pending. The fixed-size 1024 × 440 editor uses Win32. The native DSP approximates the browser version. Sample playback speed affects pitch, Space uses echoes, and the plugin supports 32-bit float stereo output. No installer is needed.

Steinberg interface headers are included under their [MIT license](native/pluginterfaces/LICENSE.txt). Check third-party sample and artwork rights before redistribution or commercial use.
