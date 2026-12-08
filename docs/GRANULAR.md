# Granular synthesis

A third per-oscillator mode (PCM / WAVETABLE / GRANULAR), with two staggered grain heads reading the same mapped source. No sample copies, allocation, or large random buffers. Deterministic per-oscillator xorshift seed gives the same sequence at root in EDIT and FREEZE. Grain size 64..4096 output frames (~1.45..92.9 ms at 44.1 kHz), scan moves the source position per grain (not pitch), spread randomizes start, density sets hop from full grain duration to half, pitch jitter changes each grain's read speed, reverse is probability, window triangle or squared triangle. Grain reads wrap the full source. LFO or oscillator SCAN routes modulate grain position; RATE and GAIN work as before. Frozen playback skips all granular work.

## FM1 page model (four vertical columns, K1..K4 left to right)

Header: track + oscillator + GRANULAR. SELECT changes page. Actual physical selector binding is pending.

| K1 SIZE | K2 POSITION | K3 SPREAD | K4 SCAN |
|---|---|---|---|
| Selector | Unipolar | Unipolar | Bipolar |

| K1 DENSITY | K2 PITCH JIT | K3 REVERSE | K4 WINDOW |
|---|---|---|---|
| Unipolar | Unipolar | Unipolar | Selector |

Portable knob descriptors/get/set/default exist. UI should display duration in ms, position/spread/density/reverse as percentages, scan signed, pitch jitter +/- percentage, window TRI/SOFT. The inherited UI has not been replaced.

Both full-buffer and streamed FREEZE use shared dry DSP. Native tests compare exact root output through the shared pool, test reverse and extreme step sizes, and check cache invalidation. The compile-only FM1 harness now freezes mixed PCM/wavetable/granular recipes. CPU budget is still reader-count based, not weighted for the two internal grain heads. Actual editable and frozen polyphony must be measured; no physical tests or installer. Modulation envelopes and resonant filter remain outstanding.