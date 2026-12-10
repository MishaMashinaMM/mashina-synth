# MASHINA SYNTH

Four-track sample-based synthesis firmware for the M-VAVE FM1.

**[Open the validated Web Emulator](https://mishamashinamm.github.io/mashina-synth/emu/)** · **[Web user manual](https://mishamashinamm.github.io/mashina-synth/emu/manual/)**

> Development preview, not a hardware release. Physical NOR writes and installation remain unauthorized. Do not flash a compile-only build or inherited firmware package.

## Features

- Four independent tracks, four oscillators per PATCH, PCM / TABLE / GRAIN, DIRECT playback and dry waveform RENDER.
- 64 shared sample addresses; 304 KiB compact pool with 16-byte allocation, PCM8/PCM16 mono, 8–44.1 kHz.
- Resonant filtering, oscillator-pair interactions, wavefolding, amplitude ADSR, four modulation envelopes, four LFOs and 16 modulation routes per patch.
- Four projects A–D with independent MIDI routing, note/velocity zones, tuning, mixer level/pan/STATE (mute), ACT indicator, FX, EQ and ARP. 32 MIDI CC macros per project; live recall.
- Golden-yellow interface, remembered pages, incremental LCD redraw and foreground button LEDs.
- Web Library with WAV import/resampling, sample audition and .SMP, .PATCH, .PROJECT and complete .SYNTH import/export. Complete restore validates in an isolated emulator before replacement, including empty slots and optional device preferences.
- Local browser persistence, RESTORE LAST, and 16 starter waveforms (S01 BASS and S02 LEAD supplied by the project author; remaining 14 generated). Starter content is for testing; final factory collection and Project A are pending.

## User manuals

[English](docs/SYNTH_MANUAL.md) · [Español](docs/SYNTH_MANUAL.es.md) · [日本語](docs/SYNTH_MANUAL.ja.md) · [Русский](docs/SYNTH_MANUAL.ru.md) · [Srpski](docs/SYNTH_MANUAL.sr.md) · [हिन्दी](docs/SYNTH_MANUAL.hi.md)

The English manual is the complete reference. The other five languages provide localized operating guides. The firmware preview UI is currently English. Only SYNTH user documentation is maintained here. Shared upstream source and required licensing/attribution are retained.

## Start playing

Switch on the emulator. Use ALGORITHM (←/→ or drag) to select a track, SEL 1/2 to assign a sample to each oscillator, EDIT to choose PCM/TABLE/GRAIN and shape the PATCH, and GLO 1/8 K4 to mute/unmute a track. ACT is read-only. SAVE stores a project; export .SYNTH in the Web Library to back up the entire collection, including the current working project.

## Development status

Validated in native host tests, WASM regression and real Chromium playback/storage/transfer tests. Latest measured native compile-only app: 515,236 / 551,568 bytes (36,332 bytes free; 32 KiB reserve satisfied); static RAM 76,304 / 98,304 bytes. These are not production writable-firmware measurements or physical performance results.

Physical NOR ownership/recovery, USB/MIDI library transfer, hardware timing, install lock and installer must be validated before the first physical release. Firmware updates will be clean installations; always export user content first.

## Technical references

- [Control pages](docs/SYNTH_CONTROL_PAGES.md)
- [Project storage](docs/SYNTH_PROJECT_STORE.md)
- [Shared sample pool](docs/UNIFIED_SAMPLE_POOL.md) and [compact allocator/recovery](docs/SYNTH_COMPACT_POOL_PROBE.md)
- [Portable files](docs/SYNTH_PORTABLE_RESOURCES.md) and [clean installation policy](docs/SYNTH_INSTALL_POLICY.md)
- [Building and tests](BUILDING.md)

Derived from [MASHINA FM1 Performance Firmware](https://github.com/MishaMashinaMM/mashina-fm1-fw) at `c3c31aec99da9eb2edd9c1bbfed41b7bfa7eabf1`, itself based on JIANT by Juan Ignacio Antonucci and Felucca by Hügelton Instruments and contributors. GPL-3.0-only; upstream credits and licenses retained.
