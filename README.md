# SWARMULATOR

An original AU instrument (also built as VST3) for Logic Pro: four analog-style sawtooth oscillators with a "smart"
mixer. Inspired by the Instruō saïch. It is not a copy, contains no Instruō code or artwork, and is not affiliated with
Instruō. The module's manual and quick start guide were used only to understand what the controls do.

Status: **finished (version 0.1.0).** Tested in Logic on both Macs and works.

(The repository is called SWAMULATOR, without the second R. The plugin is called SWARMULATOR.)

## The panel

The panel is in the "gold sections" look of Anamnesis 0.3.1: black, gold hairline frames grouping the controls, cream
knob caps inside gold range arcs, and blue lamps as the only colour (they mean "on" or "chosen"). From the top:

- **Preset / Quality**. The factory presets (below) and the Quality menu.
- **Side ch**, **Source osc** and **LFO**: the outside sources. Their lines run down into the patch bay. **Play** has
  Super-saw / Chord, Voices and Glide.
- **Patch**: three rows (**To FM, To PWM, To CTRL**) and a column for every source. Click a lamp to patch that source;
  click the lit lamp to unplug. Each row takes one source at a time.
- **Tune** (Coarse, Fine, Pitch Snap, Scale, Key) and **Diatonic chords**.
- **Osc 1 to Osc 4**: each shows the note it is playing and a meter of how loud the mixer is letting it through.
  Oscillator 1 has its four Sub Modes, the automatic PWM, and the PWM lamp (the module's PWM jack lamp).
- **Offset**: the Intervallic Offset step and Global Detune, with the interval of oscillators 2, 3 and 4.
- **Mix profile**: the seven profiles, a picture of the chosen one with a line where the scan is, and the Mix Scan
  slider. **Output wave**: a scope of the mix.
- **Envelope** (with Velocity and Env / Drone) and **Amp / Out** (Spread, Volume, output lamps).

The panel is 820 x 756 units and opens at 100%. The **Zoom** menu (top right) offers 75% to 200% and is saved with the
project. The fixed artwork is drawn once into a stored picture; 30 times a second only the output wave, meters, lamps
and any value that has changed are redrawn, and nothing is drawn while the window is closed.

A control that does nothing at the moment is dimmed but still works (so it can be set up in advance).

## What it does

**Four oscillators.** Oscillator 1's **Sub Mode**: ramp at the note; falling saw one octave down; square one octave
down; or pulse one octave down with automatic PWM. Oscillators 2, 3 and 4 are ramps, each with its own **Detune**
(±100 cents). **Coarse** (±48 semitones) and **Fine** (±1 semitone) move all four. Pitch bend is ±2 semitones.

**The module's one fader, as three controls.**

- **Mix Profile** and **Mix Scan**: which oscillators are heard.

| Profile | From left to right along the scan |
|---|---|
| Cascade | all four, then 1 alone, 2 alone, 3 alone, 4 alone, silence |
| Basic VCA | all four together, from silence to full |
| Arpeggiator | 1, 2, 3, 4, one at a time, switching rather than fading |
| Subtraction | all four, then 123, 12, 1, silence |
| Odds · Evens | 1 and 3, all four, 2 and 4 |
| Smart Pairs | silence, 14, 13, all four, 24, 23, silence |
| Constant Root | 1 stays; its partner goes 2, 3, 4, and back to 2 |

- **Offset** (19 steps): fixed intervals added to oscillators 2, 3 and 4. U = unison, 8 = an octave up, 5 = a fifth up,
  4 = a fourth down.

| Step | 2 3 4 | Step | 2 3 4 | Step | 2 3 4 | Step | 2 3 4 |
|---|---|---|---|---|---|---|---|
| 0 | U U U | 5 | U 5 4 | 10 | 8 4 U | 15 | 4 U U |
| 1 | U U 8 | 6 | 5 8 4 | 11 | 5 4 U | 16 | 4 U 8 |
| 2 | U U 5 | 7 | U 8 U | 12 | 8 4 5 | 17 | 4 U 5 |
| 3 | U U 4 | 8 | U 5 U | 13 | 8 U U | 18 | 4 5 8 |
| 4 | U 8 4 | 9 | U 4 U | 14 | 5 U U | | |

- **Global Detune**: how much of those intervals is used, from none (0%) to all of it (100%). In between the
  oscillators sit between notes, as on the module.

**Playing it.**

- **Super-saw**: each key drives all four oscillators (one voice per key).
- **Chord**: the held keys are shared out, one oscillator each, lowest to highest. Fewer than four keys: the spare
  oscillators double the lowest. More than four: the lowest and the three highest. Use this with Continuo.
- **Diatonic chords** (on): each key plays a four-note chord. **Scale**: Major, Minor, or Key + Scale (the Scale menu in
  Tune). **Degree**: from the key played, or fixed I to VII. **Voicing**: Close, Drop 2, Drop 3, Open. The Key menu
  sets the key. In Major or Minor, a note outside the key borrows a chord from a neighbouring mode (Continuo's rule).
  Offset, Global Detune and the Super-saw / Chord switch do nothing while this is on.

**Patch bay.** **FM** (linear or exponential, with depth), **PWM** (changes the width of oscillator 1's square or
pulse, ±), **CTRL** with its attenuverter, moving Mix Scan, Offset, Global Detune or Chord Degree. Sources: a built-in
**Source oscillator** (never heard by itself), Logic's **side chain** (up to +24 dB), one **LFO** (0.02 to 30 Hz, six
shapes), each voice's **envelope** and **velocity**, the **mod wheel**, **aftertouch**, and the voice's own **mix**.

**Added because a plugin needs them.** **Voices** (Mono or 2 to 8; 4 on first load), **Glide**, an ADSR **envelope**,
**Velocity**, **Env / Drone** (Drone: always sounding at the last note, one voice, like the module), **Spread**
(oscillator 2 to the left, 3 to the right), **Volume**, **Pitch Snap** (Off / Semitones / Steps), **Scale** (Off + 28)
and **Key** (all Off on first load), and **Quality**.

**First load**: all four ramps, gently detuned (+8, -11, +14 cents), in the centre (Spread off). One note at velocity 100 plays at about
-24 dB RMS.

## Presets

Choose them from the Preset menu on the panel.

| Preset | What it is |
|---|---|
| Init | Every control at its default |
| East Coast Synth Voice | Manual, page 24: all four chorusing against each other |
| East Coast Bass Voice | Manual, page 26: offsets and a square sub, Mono with glide |
| Chord Vibrato | Manual, page 28: an offset chord with a 5 Hz vibrato through linear FM |
| Basic VCA | Manual, page 29: the envelope opens the Basic VCA profile through CTRL |
| Arpeggiator | Manual, page 30: the LFO steps the oscillators in turn |
| Tensions | Manual, page 31: **hold a chord**; the offsets add tensions to it |
| Wide Swarm Lead | The four far apart, spread across the speakers |
| Slow Tide Pad | Odd and even oscillators trading places very slowly |
| Falling Sub Bass | Falling saw sub; the envelope lets the others in at the start of each note |
| PWM Strings | The automatic PWM under three ramps |
| Diatonic Keys | One key plays one seventh chord (Drop 2) |
| Wheel Offsets | The **mod wheel** steps through all the offsets |
| FM Metal Pluck | The Source oscillator on linear FM, struck |
| Wandering Drone | **Drone**: sounds at once and keeps sounding |

A preset sets every control that makes the sound. It **never changes Pitch Snap, Scale, Key or Quality**, and none of
them needs the side chain. They are level matched against Init. The manual's patches also use a filter, which
SWARMULATOR does not have. The chosen preset is saved with the project.

## How the module maps to the plugin

| saïch | SWARMULATOR |
|---|---|
| Coarse, Fine, Detune 2 to 4 | the same |
| Four 1V/Oct inputs | the notes played: Super-saw (one cable) or Chord (four) |
| Sub Mode button | Sub Mode |
| Fader: Mix Profile Scan | Mix Scan (and the profile lamps) |
| Fader: Intervallic Offset | Offset |
| Fader: Global Detune | Global Detune |
| FM input, linear / exponential | To FM row, depth, Lin / Exp |
| PWM input | To PWM row, amount |
| CTRL input and attenuverter | To CTRL row, amount, "Moves" menu |
| Diatonic mode | Diatonic chords |
| Mix output | the plugin's output |
| Case tuning procedure | left out |

**Where the manual was unclear or silent** (decided by me, to be judged by ear):

- Smart Pairs follows the manual's picture (13), where the text says 12.
- The Subtraction picture has a second curve the text does not explain; it is ignored.
- The manual gives no speed or width for the automatic PWM: 0.7 Hz and 70% by default, with knobs for both.
- The FM and PWM ranges.

## CPU and the Quality menu

**Quality** (2x / **4x** on first load / 8x heavy): everything runs at that multiple of the project's sample rate, with
band-limited waveforms, and is brought back down with one steep filter for all voices together. Changing it while
playing fades out and in.

The engine test measures the heaviest set-up on the GitHub machine (48 kHz, % of one core) and **fails the build** if
4 voices at 4x go over 15%, 8 voices at 4x over 25%, or 8 voices at 8x over 45%. A voice whose release has finished
costs nothing. The measured numbers are written on each Actions run (ENGINE-CPU).

## How it is built and checked

Every push runs the **Build SWARMULATOR** workflow (GitHub Actions). Nothing is compiled on a Mac at home.

1. **Engine self-test** (Linux): pitch; every offset step; every mix profile; the Sub Modes; FM, PWM and CTRL from the
   patch sources; diatonic chords and voicings; chord sharing; voices, Mono, Drone, Glide; no stuck notes; aliasing;
   no clicks; heavy random automation; CPU limits; the presets (levels, peaks, never touching Pitch Snap, Scale, Key or
   Quality).
2. **Plugin-layer check** (`SwarmulatorCheck`, Linux, no host): the control list against
   `check/golden/layout-0.1.0.txt`; saved projects; the presets and the Preset menu; Quality; MIDI timing, chord
   changes, bend, wheel, aftertouch and the side chain; the panel at every zoom (the title between its ornaments,
   measured in the drawn pixels), every text fits and touches nothing, no controls overlap, the dimming, the lamps,
   menus, note names and meters; the stored artwork is used and the live update costs much less than drawing the whole
   panel; heavy automation. The run uploads **panel-pictures**.
3. **macOS build**: AU and VST3, universal (Apple Silicon and Intel), ad-hoc signed, Apple's **auval** and
   **pluginval** (strictness 5). Either one failing makes the build red. Then the package with the shared installer
   (checked byte-identical) and INSTALL.txt.

## Reused code (all from particledots repos)

- From **TONALATOR**: the repo layout, the workflow, the check program, the panel's drawing method and layout style,
  knobs, switches, lamps and menus, the patch bay and its sources, voices, envelope, Pitch Snap / Scale / Key, the
  preset system, the down-filter and its click-free Quality switch, the installer (unchanged).
- From **COMPLICATOR**: the sawtooth core.
- From **Triune**: the way several band-limited oscillators and PWM run inside one voice.
- From **Continuo**: the diatonic chord rules, the borrowed chords and the voicing names.
- From **Anamnesis 0.3.1** (through TONALATOR): `Style.h` (colours, fonts, lamp), unchanged except names and panel size.
- **New**: the mix profiles, the offset table, the Sub Modes, chord sharing, Spread, the panel layout.

## Folders

| Folder | What it is |
|---|---|
| `engine/` | The audio engine and the presets. Plain C++, no plugin code. Reusable for later plugins. |
| `plugin/` | The plugin wrapper: what Logic sees, the list of controls (`Parameters`), and the panel. |
| `check/` | `SwarmulatorCheck`: tests the plugin layer without a host, and its stored references (`golden/`). |
| `tools/install/` | The same installer as the other particledots plugins (unchanged). |
| `.github/workflows/` | The automatic build. |

## Getting the plugin

1. Open the **Actions** tab of this repo and click the latest **Build SWARMULATOR** run.
2. At the bottom, under **Artifacts**, download **SWARMULATOR-macOS** and unzip it (twice: the download is a zip
   containing `SWARMULATOR-macOS.zip`).
3. In Terminal, once, clear the download block: `xattr -dr com.apple.quarantine ~/Downloads/SWARMULATOR-macOS/*`
4. Double-click `Install-Unofficial-Plugin.command`. It asks for your Mac password once and installs the AU.
5. Restart Logic. It is an instrument: **AU Instruments > particledots > SWARMULATOR**.

## Notes

- Universal binary (Apple Silicon and Intel), macOS 11 or newer, signed ad-hoc. Test machines: M4 Mac mini (macOS
  Tahoe, Logic Pro 11.2.2) and an Intel Mac (macOS 12.7.8, Logic Pro 10.7.8).
- Fixed identifiers (never to be changed): name SWARMULATOR, bundle id `com.particledots.swarmulator`, manufacturer
  code `Pdot`, plugin code `Swrm`, AU type instrument (`aumu`). Internal name `Swarmulator`.
- The 46 controls are fixed from 0.1.0; new ones can only be added at the end.
- Double-click a knob to return it to its default; hold Shift while dragging for finer moves.

## Plan

One milestone (0.1.0) with everything above, including the factory presets. Test on both Macs.

## Later (ideas, not built unless asked)

- A filter.
- Drift (slow random pitch wander).
- LFO tempo sync.
- Sustain pedal.

## Test results

**0.1.0, 2026-12-08: works.** Tested in Logic on both Macs (M4 Mac mini and the Intel Mac), build of commit 187f26a
(Actions run 48230155990). Reported working:

1. Install, opening the plugin and playing.
2. One note and a chord, with the note names and level bars.
3. Sweeping Mix Scan, all seven mix profiles, Offset steps and the four Sub Modes: no clicks.
4. Chord mode (one held note per oscillator), Super-saw, and Diatonic chords.
5. The presets: all of them.
6. Side chain patched into FM.
7. Quality 8x heavy and back with a chord held; Zoom; save, close and reopen.
