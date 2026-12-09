# Changelog

## 0.1.0 — the one milestone (tested in Logic on both Macs 2026-12-08: works)

- Four band-limited sawtooth oscillators per voice, oscillator 1 with four Sub Modes (ramp; falling saw, square or
  auto-PWM pulse one octave down), Detune on 2 to 4.
- Seven mix profiles with Mix Scan, 19 Intervallic Offset steps, Global Detune.
- Super-saw or Chord playing; diatonic chords with Major / Minor / Key + Scale, degree and four voicings.
- Patch bay: To FM (linear or exponential), To PWM, To CTRL (Mix Scan, Offset, Global Detune or Chord Degree), fed by a
  built-in Source oscillator, Logic's side chain, one LFO, the envelope, velocity, mod wheel, aftertouch or the mix.
- ADSR envelope, Velocity, Env / Drone, Voices (Mono or 2-8), Glide, Spread, Volume.
- Pitch Snap, Scale (28) and Key; Quality 2x / 4x / 8x heavy (4x on first load).
- Factory presets: Init, the manual's six patch examples and 8 more, level matched.
- The panel in the gold sections look, 820 x 756 units, Zoom 75-200% (saved with the project), live note names, meters,
  mix picture, scope and lamps.
- The complete control list (46 controls) is fixed from this version: `check/golden/layout-0.1.0.txt`. A project saved
  by 0.1.0 is stored in `check/golden/state-0.1.0.xml` and restored by every later version's check.
- Engine self-test, plugin-layer check (`SwarmulatorCheck`), auval and pluginval (both can fail the build).
- Tested in Logic on the M4 Mac mini and the Intel Mac: everything in the test list works. Details in the README's
  Test results.
