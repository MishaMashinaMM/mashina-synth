# Engine rendering optimization (development)
Base: hardware-preferred 16-voice weighted polyphony commit 45fdd369cfe470a2528932c59d47fa647007cb52 (restored exactly at 7614a594f59244a35144ff93044322573c808e99).
All polyphony limits, weights, governor, dual-core scheduler and preset/project data remain unchanged.
- INDUSTRIAL: resolve FOLLOW once per block, skip zero-contribution oscillator/sub/ring/feedback computations, preserve phases, Q15 attenuation, clip/filter and decimation states.
- PHASE: avoid disabled second-line pitch setup and duplicate waveform coefficient setup; bypass inactive feedback math without losing history.
- ANALOG: avoid redundant saw calculations and zero-weight secondary waveform evaluation, including morph/extended paths; preserve phase and sync state.
- BRASS: reuse the saw in the pulse calculation; hoist drive coefficient.
- ATMOS: bounded signed 32-bit LFO product, skip unused modulation and oscillator calculation.
- VOICE: avoid unused second vowel coefficient interpolation when TALK is inactive.
- DRUM-AC: reuse the current pad patch; hoist body filter coefficients and use bounded 32-bit noise integration.
- DRUM-IND: exact gate inequality, bounded noise-filter products, hoist invariant coefficients and parameter differences.
- DRUM-LAB: skip scratch patch and extra kit scaling when all global controls are neutral.
- LOFI: precompute the slow-time step.
- FM6, WHEEL, NOISE and DRUM-X reviewed; unchanged in this iteration because available changes would be speculative or existing paths already avoid inactive work. Optional legacy FM4 remains unchanged.
Validation: compare deterministic PCM/state digests with original sources across available presets and live edits, run existing host/browser/native package checks and flash headroom gate. Host elapsed time is not an FM1 measurement. Physical CPU and polyphony benefit must be tested at two cores/320 MHz with the same sounds and FX settings as the baseline. No merge or public release until hardware approval.
