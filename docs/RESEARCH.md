# Research & Design Notes

This document collects the background behind Drumalog's sound engine: how the classic analog drum machines
generate their sounds, what modern software drum machines offer, and how each idea maps onto Drumalog's code.

---

## 1. Classic hardware drum machines

| Machine | Year | Synthesis | Why it matters |
|---|---|---|---|
| **Roland CR-78** | 1978 | Analog, preset rhythms | First microprocessor-programmable rhythm machine; metallic beat with "tambourine" and "guiro" textures |
| **Roland TR-808** | 1980 | Fully analog | Bridged-T resonator kick (long sine boom), six-oscillator metal section for hats and cymbals, iconic cowbell and clap. It is the backbone of hip-hop, electro, techno and dub. |
| **Roland TR-606** | 1981 | Analog | Thin, snappy hats and kick; the TB-303 companion and an acid staple |
| **Linn LM-1 / LinnDrum** | 1980/82 | Samples | Realistic drums; the start of sample-based machines |
| **Roland TR-909** | 1983 | Hybrid: analog kick, snare, toms, clap; 6-bit sampled hats and cymbals | Punchy kick with a strong pitch sweep and a "click". It defines house, techno and trance. Accent drives the voices harder. |
| **Simmons SDS-V** | 1981 | Analog | Big pitch-swept "electronic toms" |
| **E-mu Drumulator / SP-12** | 1983/85 | Samples | Gritty 12-bit character |
| **Roland TR-707/727** | 1985 | Samples | Latin percussion (727), used in early Detroit techno |
| **Jomox XBase 09/999** | 1997+ | Analog | Modern analog 909 kick with deep tuning; a techno standard |
| **Elektron Machinedrum / Analog Rytm** | 2001/2014 | DSP / analog + samples | Introduced parameter locks, **trig conditions**, probability and fills, now expected in modern sequencers |
| **Vermona DRM1, MFB Tanzbär** | 2000s | Analog | Boutique analog voices with extensive per-voice tweakability |
| **Roland TR-8S** | 2018 | ACB modelling | Modelled 808/909 voices, per-step sub-steps (ratchets), probability |

### Key circuit topologies

**Bridged-T resonator (808 kick, toms, congas, rimshot, claves).**
A twin-T / bridged-T network around an op-amp sits just below self-oscillation. A short trigger pulse
"pings" it and it rings as a decaying sine. Feedback level sets the decay, and the RC values set pitch.
On the 808 kick, a small pitch drop comes from the envelope modulating the resonance, and a little
low-pass filtering and soft clipping round off the shape.
→ Drumalog `KickVoice` (Analog model), `TomVoice`, `RimVoice`: a damped sine with exponential decay and
a short pitch envelope, plus soft saturation.

**909 kick.**
A VCO produces a triangle, which a waveshaper turns into a sine. An exponential envelope sweeps the pitch
hard down over 20-50 ms, and a separate noise and pulse "click" path adds the attack. The amplitude envelope
holds longer before decaying, which gives the "punch".
→ `KickVoice` Punch model: a hold stage plus a smoothstep "punch curve", stronger click, and built-in drive.

**808 metal section (hats, cymbal, cowbell).**
Six Schmitt-trigger square oscillators at about **205.3, 304.4, 369.6, 522.7, 540 and 800 Hz** are summed.
The inharmonic cluster runs through two band-pass filters (≈3.4 kHz and ≈7.1 kHz), then a high-pass and a
VCA with a short (closed) or longer (open) envelope. The **cowbell** uses only the 540 Hz and 800 Hz
squares into a band-pass, with a two-stage envelope.
→ `HatVoice` (Metal model uses exactly these ratios), `BellVoice` (808 Bell model).

**Snare (808/909).**
The 808 uses two bridged-T resonators (≈ 180 Hz and 330 Hz) mixed with high-passed noise, and a "snappy"
control. The 909 uses two oscillators with a fast pitch drop and noise through a low-pass and a high-pass.
→ `SnareVoice`: two sines (ratio 1.5-1.78) with pitch bend, plus parallel high-pass and band-pass noise
with a separate decay.

**Hand clap (808/909).**
White noise through a band-pass filter at about 1 kHz. The envelope is a **sawtooth burst generator**:
3-4 very short decays about 10 ms apart that mimic several hands clapping, followed by a longer "reverb" decay.
→ `ClapVoice`: configurable burst count, spacing (**Spread**), and tail level and decay.

**Accent.**
On the 808 and 909 an accent raises the VCA *and* drives the circuits harder, which gives a brighter,
more saturated attack.
→ Velocity scales amplitude through the *Dynamics* curve, and also increases click, sweep depth and noise
snap inside each voice.

---

## 2. Drum synthesis techniques

1. **Pitch-swept sine (kick, toms).** `f(t) = f0 · (1 + k · e^(−t/τ))`. A linear-in-Hz sweep (instead of a
   sweep in semitones) reproduces the "knock" of analog kicks better. A very fast τ (3-8 ms) gives the
   psytrance "click-knock"; a slow τ (50-150 ms) gives a dub "boom".
2. **Inharmonic oscillator clusters (metal).** Square or FM oscillators at non-integer ratios, band-passed.
3. **Filtered noise (snares, claps, shakers, hats).** Topology-preserving state-variable filters stay
   stable under fast modulation.
4. **Multi-stage envelopes.** Hold + exponential decay, burst envelopes, and swelling attacks (shakers).
5. **FM percussion.** 2-operator FM with a decaying index gives woodblocks, metallic hits and zaps, which
   are central to Goa and psytrance.
6. **Waveshaping and saturation.** Asymmetric `tanh` stages add even harmonics, the "warmth" of
   discrete-transistor circuits. Applied per voice (Drive) and on the bus (Tape).
7. **Analog drift.** A small random offset in pitch and decay on every hit avoids the static "machine-gun"
   repetition of digital drums.
8. **Retrigger declicking.** Capture the last output sample on retrigger and let it decay over ~4 ms,
   which prevents clicks on fast rolls and ratchets.

## 3. Genre requirements

| Genre | Typical kick | Other elements | Drumalog support |
|---|---|---|---|
| **Dub / Dub Techno** | Round, deep, soft attack, long decay (40-50 Hz) | Rimshots and chord stabs into long filtered delays; soft shakers; reverb space | Dub kick model; delay with filtered, saturated feedback, wow and ping-pong; per-voice sends; Dub Techno kit and groove |
| **Acid Techno** | Driven 909-style kick | 16th-note hats with accents, claps, 303-like percussion | Punch kick, Ring hats, Acid perc model (resonant saw blip), drive |
| **Goa Trance** | Tight but tonal kick | Rolling 16ths, FM and percussion layers, tom fills, tambourines | Psy kick, FM perc, Electro toms, Tamb shaker model, FILL conditions |
| **Psytrance** | Very short "knock" kick (fast sweep, ~150-250 ms), leaving room for an off-beat rolling bass | Off-beat open hats, short claps, zaps | Psy model (smoothstep envelope, squared pitch envelope), **Kick Duck** for space, Zap perc |
| **Techno (general)** | Punchy, saturated | Groove, swing, polymeters | Swing, per-track lengths, probability, Euclidean generator |

## 4. Software drum machines surveyed

- **D16 Group Drumazon / Nithonat / Nepheton:** circuit-accurate 909, 606 and 808 emulations with a pattern sequencer.
- **Sonic Charge MicroTonic:** 8 channels of synthesized drums (oscillator plus noise), pattern morphing.
  Strong on electronic and psytrance kicks.
- **Audio Realism ADM, AudioThing, Roland Cloud TR-808/909:** official and unofficial ACB-style emulations.
- **Sonic Academy KICK 3, Xfer Nerve, Vengeance Kick Engine:** dedicated kick designers, which shows how
  important pitch and amp envelope control and click layering are.
- **Ableton Drum Rack, Bitwig Drum Machine, FL Studio Drumaxx:** DAW-integrated, built around multi-outs and choke groups.
- **Elektron Overbridge, Arturia DrumBrute Impact:** modern sequencing with probability, ratchets and conditions.

**Workflow features expected in a modern drum machine,** all implemented: per-step velocity, accents,
probability, ratchets, trig conditions, micro-timing, swing, per-track length (polymeter), Euclidean generation,
pattern chaining and quantized switching, fills, live recording, choke groups, multi-outs, sends,
bus compression and saturation, ducking, presets, and host sync.

## 5. Why C++ and JUCE

- **C++** compiles to native code with deterministic real-time behaviour: no garbage collector or JIT pauses.
  Nearly every commercial plugin uses it.
- **JUCE** provides a mature VST3 wrapper (plus Standalone, and AU, AAX or CLAP if needed later) and a
  cross-platform GUI. It is the most widely used framework for VST3 development.
- The DSP was written from scratch: polynomial sine, Padé `tanh`, TPT state-variable filters and xorshift
  noise. Voices are mono with per-hit coefficient updates and skip processing when silent, which keeps the
  full engine under 1 % of one CPU core.
