# MASHINA SYNTH

Experimental sample-based synthesis firmware for the M-VAVE FM1. No installable release yet.

Derived from [MASHINA FM1 Performance Firmware](https://github.com/MishaMashinaMM/mashina-fm1-fw) at commit `c3c31aec99da9eb2edd9c1bbfed41b7bfa7eabf1`, itself based on JIANT by Juan Ignacio Antonucci and Felucca by Hügelton Instruments and contributors. GPL-3.0-only; upstream credits and licenses retained.

Current design: four independent tracks, four oscillators per PATCH, PCM/wavetable/granular synthesis, 64 universal sample addresses S01–S64, four projects A–D, SYNTH and DIRECT playback, and RENDER into an eligible sample address. Modulation includes four LFOs, four modulation envelopes, oscillator interactions and resonant filtering. The two-core 320 MHz performance target is not yet validated; the current bridge renders serially.

The golden-yellow HOME, FX, SEL, ENV and LFO control prototype compiles with the inherited UI. Native tests cover the synthesis engine and control model; device and emulator behavior still need validation. Project storage and the NOR model have portable tests, but physical writes are disabled. Do not flash a compile probe or any inherited MASHINA package as SYNTH.

See [control pages](docs/SYNTH_CONTROL_PAGES.md), [project store](docs/SYNTH_PROJECT_STORE.md), [universal sample pool](docs/UNIFIED_SAMPLE_POOL.md), and [clean installation policy](docs/SYNTH_INSTALL_POLICY.md). Earlier architecture notes describe development history rather than the current slot counts.

This branch adds a browser-only simulated NOR sample pool using the real 67-sector allocator, two-copy sample directory and CRC checks. On fresh browser storage, 16 original generated waveforms are imported (including synthesized acoustic-like fixtures, not instrument recordings). All slots support WAV and sparse MSU2 bank import, audition, deletion and bank export; referenced slots are protected. Browser sample snapshots use a SYNTH-only localStorage key. Project recall and physical writes remain disabled. The CI artifact is a standalone browser preview, not a firmware image. It must pass CI before distribution.
