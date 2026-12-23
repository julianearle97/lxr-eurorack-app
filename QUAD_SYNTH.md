# LXR Dual Instrument v3.00 (experimental Eurorack application)
Modified firmware, based on the open-source Erica Synths LXR Eurorack code under GPL-3.0-only. Not official Erica Synths firmware. Desktop LXR is not supported.

## Switching modes
The drum implementation is based on the exact December 18 v1.58.2 source commit
`cacf46940365b2f1f6f2e04685fb6f7fca680355` (sample audio thread ownership fix).
No bootloader changes. First boot defaults to DRUM unless a valid mode file exists.

1. Hold SHIFT and tap SAVE/LOAD (CONFIG).
2. Release SHIFT, turn DATA to DRUM or SYNTH (knob 1 also works).
3. Push DATA to confirm; then release it. The application saves its session and
   records the selected mode in /INST.CFG, then reboots after DATA is released.
4. To return to the original drum CONFIG, choose DRUM SETTINGS from the same menu.
   EDIT cancels the mode picker. A held EDIT during boot is a temporary drum-mode
   recovery override, without modifying the saved preference.
   A failed SD write cancels the reset and displays SD save failed.

## SD card layout
Legacy cards: if /proj00 already exists, drum mode continues using /proj00,
its kit files, glo.cfg and tmp files, and /state.idx. Nothing is moved or deleted.
A fresh card uses /DRUM/proj00 and /DRUM/state.idx. If you want to migrate an
existing card, back it up, then copy /proj00 to /DRUM/proj00 and /state.idx to
/DRUM/state.idx; when /DRUM/proj00 exists it takes precedence over legacy paths.
Any extra /projXX directories can also be copied into /DRUM.
Synth mode always uses /SYNTH/PATCH01.QS ... PATCH16.QS for named patches and
two alternating checksummed /SYNTH/WORK0.QS and WORK1.QS session snapshots.
The current synth patch and last loaded/saved slot are restored on boot.
Synth session edits autosave after 2.5 seconds of inactivity and on switching.
Drum mode continues using the existing kit and globals saving mechanism.
Neither mode opens the other instrument's kit files. No automatic kit migration.
Embedded sample bank is unchanged.

## Patching (SYNTH mode)
Patch sequencer pitch outputs to CV1–4 and gates to DRUM1, DRUM2, DRUM3 and SNARE respectively. Each voice has its own output 1–4 by default (output can be changed in MIX). CV5 and the other three trigger jacks are ignored. ACC1–6 are digital gate modulation sources, not continuous analog inputs. Use 0–5 V pitch CV according to the stock module range/calibration. At 0 V, note C and octave 0 correspond to C3 (130.813 Hz). Pitch inputs track continuously; there is no note quantization.

## Controls
- EDIT, then hold DRUM and tap voice buttons DRUM1–SNARE to choose voice 1–4. DATA push in EDIT also cycles voices.
- In EDIT the seven labeled section buttons select OSC, AEG, MOD (filter ADSR), FM, CLICK (additional FM controls), FILTER and MIX.
- OSC: waveform (sine, triangle, square, saw), note C–B, octave offset -3/+3, carrier fine tuning -50/+50 cents.
- AEG: attack, decay, sustain, release. Times 0–100 map exponentially to 1 ms–10 s. Sustain is percent; gates shorter than 5 ms get a minimum articulation.
- MOD section (lower row): filter ADSR; press again for envelope amount (0–100). Also available on MIX.
- FM: modulator waveform, phase-modulation depth, relative semitones (-36/+36), detune (-100/+100 cents). CLICK: oscillator mix and modulator feedback. FM tracks carrier pitch. Existing LXR oscillator wavetables are reused.
- FILTER: LP, HP, notch, BP, comb; cutoff, resonance and pitch keytracking. ADSR amount adds up to six octaves to cutoff at full depth. Cutoff limited to stable range.
- MIX: level, drive, output, filter envelope amount.
- MOD mode button: each voice has 3 slots. Use knob 1 to choose slot, knob 2 for source ACC1–6/off, knob 3 for destination, knob 4 for signed modulation amount. Gate high applies the offset (percent of parameter range); gate low uses base parameter.
- PERFORM: four knob note offsets, the four voice buttons audition their voices while held. Press DATA or CLICK to tune all carrier notes to C and fine tune to zero without changing their selected octaves; does not override incoming pitch CV or FM detuning.
- SAVE/LOAD: select one of 16 patches with DATA turn or knob 1. Push DATA to load; hold SHIFT and push DATA to save. Presets are stored separately in /SYNTH/PATCH01.QS ... /SYNTH/PATCH16.QS and never overwrite drum kits. Startup restores the latest valid synth working snapshot, or defaults if none exists.
- FX button does nothing in SYNTH mode; drum FX and morph are not processed in that mode. DRUM mode keeps the v1.58.2 engine.

## Build and test
Use the stock CMake release instructions. Only the application image is built; do not use a full flash or overwrite the bootloader.
Run `sh tests/run_dual_instrument.sh` for simulated FAT storage, safe reset, two-direction mode switching, legacy directory selection, session recovery and patch isolation. Run `sh tests/run_quad_synth.sh` for the native DSP regression using existing wavetable data. The host test verifies isolated routing, C3 and 1V octave tracking, tuning reset, gate release, digital modulation and all filter modes. Hardware timing, physical port numbering, ADC accuracy, knob sensitivity and SD behavior need on-module verification. No physical device test has been performed.

## Install
Keep a copy of your working v1.58.2 drum firmware and SD card contents. This is a new experimental application image; physical hardware was not available for testing. Use a FAT32 card; have only the intended LXRE*.img in the card root. Power off, insert SD, hold DATA and power on until LXR Updater appears. Wait for Update OK. To revert, reinstall the backed-up Eurorack application image in the same way. Do not use the desktop or full-flash files.
