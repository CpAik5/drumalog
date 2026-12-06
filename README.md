# Drumalog

**Analog-modelled drum synthesizer and step sequencer, built as a VST3 instrument.**

Drumalog combines the circuits and character of classic analog drum machines with the workflow of a modern
step sequencer. Every sound is synthesized in real time: there are no samples. It is tuned for electronic music
from **Dub** and **Dub Techno** through **Acid Techno** to **Goa** and **Psytrance**, with a heavy low end,
punchy transients and warm analog saturation.

![Drumalog](docs/screenshot.png)

- **Language:** C++17 with [JUCE 8](https://juce.com), the industry standard for VST3 development.
  The code is native, has no garbage collection, and never allocates or locks on the audio thread.
- **CPU:** the full engine (12 voices, sequencer, delay, reverb, compressor and saturation) uses **about 0.8 % of one core**
  on Apple Silicon at 48 kHz. That figure comes from `DrumalogRenderTest`.
- **Formats:** VST3 (instrument, `Instrument|Drum`), **Audio Unit** on macOS (for Logic, GarageBand and
  Ableton Live 10, which has no VST3 support), and a Standalone app. macOS builds are universal
  (Apple Silicon + Intel), so hosts running under Rosetta load it too.

---

## Features

### 12 synthesized voices, each with 3-4 models

| Voice | Models | Synthesis |
|---|---|---|
| **Kick** | 808, 909, Psy, Dub, Goa, Techno, Hard, Plastic | **808**: circuit model of the bridged-T bass drum (49.5 Hz resonator rung by the edges of a shaped 1 ms pulse, >1-octave frequency shift with higher Q for the first ~5 ms, retrigger pulse, junction "pitch sigh", passive tone low-pass), after Werner, Abel & Smith, DAFx-14. **909**: triangle VCO swept by a fast + slow exponential pitch envelope (TUNE = sweep time), diode/transistor-style waveshaper towards a sine, exponential VCA, pulse + low-passed-noise attack; Psy and Goa are built on this core (Goa adds a faint laser zap). Techno, Hard and Plastic are synthesized designs |
| **Snare** | Analog, Punch, Tight, Fat | Two tuned body oscillators with pitch bend, plus high-pass and band-pass "snappy" noise. Fat: saturated body, deeper bend and resonant noise filters with a longer snappy tail |
| **Clap** | Analog, Big, Tight, Fat | Band-passed noise with a multi-burst envelope and a diffuse tail. Fat: dense bursts through a resonant band-pass and a separately filtered reverb tail |
| **Rim** | Analog, Wood, Metal | Damped resonator pair with clipping (808 rimshot), clave, and metal variants |
| **Closed / Open Hat** | Metal, Noise, Ring | Six-square-oscillator metal bank (808 ratios) with noise through a band-pass / high-pass network; CH chokes OH |
| **Shaker** | Shaker, Tamb, Cabasa | Swelling noise with granular "bead" texture and tambourine jingles |
| **Low / Mid / High Tom** | Analog, Punch, Electro | Sine with pitch drop and noise skin; Electro is Simmons-style |
| **Bell** | 808 Bell, Agogo, FM Metal | Two squares into a band-pass (808 cowbell), sine pair, or FM |
| **Perc** | Zap, FM, Acid | Psychedelic percussion: laser zaps, 2-operator FM, and a saw "acid" blip through a resonant envelope filter |

**Per-voice controls:** Tune (±24 st), Decay, Tone, Snap/Click, two character controls, Drive, Model, Level, Pan,
Delay send, Reverb send, Choke group (A/B/C), Output routing (Main or the voice's own output), Mute and Solo.

**Analog Drift** adds tiny per-hit variations of pitch and decay, as component tolerances do in hardware.
Each voice also declicks its own retriggers, so fast rolls don't click.

### Sequencer
- **16 patterns**, 12 tracks, up to **64 steps per track**. Each track has its own length, so you can build polymeters.
- **Per-track rate:** every track can run at its own note value (1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32)
  or follow the global step rate. For example, run the hats in 1/32 while the kick stays in 1/16.
- **Step attributes:** velocity / accent, **probability**, **ratchets** (1-4), **trig conditions**
  (`FILL`, `!FILL`, `1:2`, `2:2`, `1:4` ... `4:4`), and **micro-timing nudge** (±50 % of a step).
- **Swing** from 50-75 %, **Humanize**, and step rates of 1/8, 1/16, 1/16T and 1/32.
- **Follows the host transport** sample-accurately, or runs from its own **PLAY** button.
- **Quantized pattern switching** on the next beat, the next bar, or the end of the pattern. The pattern can be automated and changed over MIDI.
- **FILL** button (momentary and automatable) for fills and transitions.
- **Live recording** of incoming MIDI notes into the pattern.
- **Track tools:** Euclidean generator, fill every N, randomise, shift, reverse, double, copy and paste.
- **Pattern tools:** copy, paste and clear, plus 8 **factory grooves** (Techno, Dub Techno, Acid, Psytrance, Goa, Broken Beat, Polymeter, Fill Demo).

### Master bus
- **Kick Duck:** a sidechain-style pump of all other voices, triggered by the kick.
- **Tape** saturation for warmth, a **Low End** shelf at 65 Hz with a sub-sonic filter, and **Glue** bus compression.
- **DJ Filter:** a single knob that is low-pass to the left of centre and high-pass to the right, with resonance.
- **Dub Delay:** tempo-synced from 1/32 to 1/2 including dotted and triplet values, with filtered and saturated feedback, tape wow and ping-pong.
- **Reverb** with size, damping and return.
- Transparent output soft-clipper with a 0 dBFS ceiling.

### Workflow
- **9 factory kits:** Drumalog Init, Dub Techno, Acid Techno, Psytrance, Goa, 808 Classic, 909 Punch, Hard & Driven, Modern Techno.
- **Presets:** save and load `.drumalog` files that hold the full kit and all 16 patterns.
- **Multi-output:** 13 stereo outputs, Main plus one dedicated output per sound (`Kick Out`, `Snare Out`, ...),
  so every drum can get its own mixer channel in your DAW. Use **MENU → Multi-out: each sound to its own output**,
  or pick the output per sound with the **OUT** box. Sounds on their own output are dry: they skip the master bus
  (tape, glue, filter, clipper) but still feed the delay and reverb sends, which stay on Main.
- **Resizable UI** from 60 % to 200 %, and everything is automatable.

---

## Using Drumalog

| Action | How |
|---|---|
| Audition a sound and select it for editing | Click the track name (KICK, SNARE, ...) |
| Toggle a step | Click it. Drag across steps to paint. |
| Accent | Right-click (or ⌘-click) a step, or Shift-click to place an accented step |
| Velocity | In **VEL** mode, drag up or down on an active step |
| Probability / Ratchet / Condition / Nudge | Pick the mode at the top right, then click, drag or scroll on steps. Double-click resets. |
| Track length | Drag the number at the right of a row, or click it for the track menu |
| Track rate | Click the rate box (e.g. `1/16`) left of the length and pick a value, or drag it. Grey means it follows the global rate; double-click resets it |
| Track tools | The `...` button: Euclidean, fill, randomise, shift, reverse, copy and paste |
| Pattern copy / paste / factory grooves | Right-click a pattern slot |
| Pages (steps 17-64) | Page buttons 1-4 above the track names. **FOLLOW** makes the view track the playhead. |
| Reset a knob | Double-click it |

In **VEL** mode, small markers show other step attributes: a dot means probability is below 100 %,
ticks mean ratchets, and a dark corner means the step has a trig condition.

### MIDI map (channel-independent)

| Note | Voice | Note | Voice |
|---|---|---|---|
| 36 (C1) / 35 | Kick | 41 / 43 | Low Tom |
| 37 | Rim | 45 / 47 | Mid Tom |
| 38 / 40 | Snare | 48 / 50 | High Tom |
| 39 | Clap | 56 | Bell |
| 42 / 44 | Closed Hat | 70 / 54 | Shaker |
| 46 | Open Hat | 75 / 76 | Perc |

**Notes 0-15** select patterns 1-16.

---

## Building

Requirements: CMake ≥ 3.22 and a C++17 compiler (Xcode / Apple Clang on macOS, Visual Studio 2019+ on Windows,
GCC or Clang on Linux). CMake downloads JUCE 8.0.4 automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Drumalog_VST3 Drumalog_Standalone
# macOS only: Audio Unit
cmake --build build --config Release --target Drumalog_AU
```

To build against a local JUCE checkout instead, add `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE`.
To install the plugin automatically after each build, add `-DDRUMALOG_COPY_PLUGIN=ON`.

The plugin is written to `build/Drumalog_artefacts/Release/VST3/Drumalog.vst3` (and `AU/Drumalog.component`
on macOS). Copy the VST3 to:

- **macOS:** `~/Library/Audio/Plug-Ins/VST3/`
- **Windows:** `C:\Program Files\Common Files\VST3\`
- **Linux:** `~/.vst3/`

On macOS, copy the Audio Unit to `~/Library/Audio/Plug-Ins/Components/`. You can check it with
`auval -v aumu Drm1 Drml`.

### Tests

```bash
cmake --build build --config Release --target DrumalogRenderTest DrumalogHostTest
./build/DrumalogRenderTest_artefacts/Release/DrumalogRenderTest render-out
./build/DrumalogHostTest_artefacts/Release/DrumalogHostTest build/Drumalog_artefacts/Release/VST3/Drumalog.vst3
```

- **RenderTest** renders every voice and model to WAV and plays every kit × pattern combination.
  It checks for NaN/Inf, silence and overs, measures CPU against real time, round-trips the state,
  and renders the UI to `ui.png`.
- **HostTest** loads the built `.vst3` through JUCE's VST3 hosting layer, the way a DAW does. It tests
  3 sample rates, block sizes from 1 to 4096, multi-out layouts and per-voice output routing, transport jumps, random sweeps of every
  parameter, state restore, and opening and closing the editor.

---

## Project layout

```
Source/
  PluginProcessor.*     audio engine: voices, MIDI, ducking, sends, multi-out, state
  PluginEditor.*        main window and layout
  Parameters.*          parameter layout and voice metadata
  Sequencer.*           lock-free pattern storage and host-synced sequencer engine
  Presets.*             factory kits, factory patterns, Euclidean and other generators
  dsp/DspUtils.h        fast sine and tanh, TPT state-variable filter, envelopes, noise
  dsp/Voices.*          the 12 drum synthesis engines
  dsp/MasterBus.*       dub delay, reverb, glue compressor, tape, low shelf, DJ filter, clipper
  ui/                   look-and-feel, step grid, knobs and panels
tests/                  offline render test and VST3 host stress test
docs/RESEARCH.md        background research and design notes
```

### Real-time design
- Steps are packed into 32-bit words held in `std::atomic`, so the editor and the audio thread share
  patterns **without locks**.
- There are no heap allocations on the audio thread. Hosts that send blocks larger than the prepared
  size are processed in chunks.
- Silent voices are skipped. Most filter coefficients are computed per hit or per block rather than per sample.
- Probability and humanize use a deterministic hash of the absolute step position, so renders are repeatable
  and bouncing a track gives the same result each time.

See [docs/RESEARCH.md](docs/RESEARCH.md) for the circuit and synthesis background behind each voice.

## Licence note

Drumalog is built on JUCE, which is dual-licensed under AGPLv3 and a commercial licence. If you distribute
binaries, either release this project under an AGPLv3-compatible licence or hold a JUCE commercial licence.
