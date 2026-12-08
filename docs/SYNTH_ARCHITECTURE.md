# MASHINA SYNTH — development architecture

## Constraints and goals

- Original MASHINA FM1 firmware is the hardware/UI/MIDI foundation, not DRUMS or SEQUENCER. Pinned upstream: c3c31aec99da9eb2edd9c1bbfed41b7bfa7eabf1.
- Standard FM1 has 1 MiB NOR and roughly 512 KiB addressable RAM; neither is fully available. Existing app slot: 0x8EA90 bytes. Preserve bootloader, OTA, calibration and unknown/vendor-owned partitions. No flash repartition or write path before verified ownership on supported hardware variants.
- Two cores at 320 MHz is the initial physical benchmark setting. Maintain Bluetooth MIDI, wired MIDI, zones, mixer, CC macros and fast recall where practical.
- One engine; up to eight replaceable source slots, provisionally four independently enabled oscillators per patch, not eight mandatory playback instances. Each oscillator selects a slot. Counts are targets, not capacity guarantees.
- First implement mono PCM, loop, forward/reverse, fractional pitch, per-oscillator gain, envelope and mixing. Then add wavetable, vector, granular and audio-rate interaction incrementally, profiling each mode. Use fixed point in the audio path and no allocation or flash writes in interrupt/render code.
- Use a compact global voice pool rather than multiplying large universal voice state by track count; measure CPU, RAM, cache pressure and real audio deadlines.

## Freezing is a first-class architecture

Store a versioned editable recipe separately from a live parameter whitelist and derived cache. The bank has a content fingerprint; cache key also includes recipe, render algorithm version, sample format/rate and freeze parameters. A bank change invalidates its dependent caches; never silently play stale cached sound. A slot-number recipe remains reusable across banks. Caches can be regenerated; never delete recipes on freeze/unfreeze.

1. SPECIALIZE: resolve static routing and coefficients and skip disabled oscillators/modulators. No waveform storage required.
2. PARTIAL FREEZE: bake only a subgraph that has no dependency on retained live controls. Keep filter, amplitude envelope, pitch, selected modulation and effects live where possible.
3. FULL FREEZE: render attack and looped sustain at selected pitch/velocity roots. A rendered approximation cannot guarantee equivalence for random, pitch-dependent, feedback or performance-dependent processes. Mark approximations explicitly and permit A/B comparison.
4. Render cache in an offline host/Web Library first, then consider on-device rendering outside the real-time audio path. Keep peak memory bounded by block processing.

A live control targeting a baked node must either remain live with its dependency chain, be approximated by a clearly identified alternative, or block that freeze. Global effects should remain live by default. Source bank and cache storage compete for space. No guaranteed polyphony or sample duration until the measured stripped build and physical tests.

## Storage and transfer

Define independent versioned formats for sample bank, editable recipes and generated caches; include length/bounds checks, CRC and content identity. Prefer preprocessed banks over WAV parsing in firmware. Initially use Web Library transfer; USB mass-storage import is a later integration with explicit validation and safe replacement. Never stream from USB as a prerequisite for playing; target internal flash playback. Keep existing presets safe until an explicit new-format installation path exists.

## Milestones

1. Import pinned MASHINA source, preserve licensing and credits, disable inherited release workflows, measure baseline app/RAM; native prototype tests.
2. Audit link map and actual memory ownership; remove old engines and engine-specific UI, storage and factory assets in staged builds. Keep original hardware layer. Report actual freed bytes; no device package yet.
3. Integrate dedicated PCM engine and compact voice state into the native emulator; test interpolation, loops, pitch, layering, note off, voice stealing and bank bounds.
4. Physical PCM performance tests with and without Bluetooth/FX, then introduce additional synthesis modes and budget accounting.
5. Implement recipe/live/cache separation, deterministic rendering and freeze invalidation; compare live and frozen sound and performance.
6. Rework UI, bank editor and replaceable storage; add USB import and installer only after safety gates.

The standalone PCM prototype is a first step, not an integrated engine or a validated FM1 build. The aligned offline mix is a minimal freeze primitive, not general freeze.
