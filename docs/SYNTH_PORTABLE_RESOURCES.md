# Portable SYNTH resources (experimental)

The browser library now distinguishes SAMPLES, PATCHES and PROJECTS. These are logical resources, not raw flash images. No compatibility with older development formats is assumed.

## Files

- .SMP (MSU4): samples with slot IDs, names, rates, loops and individual PCM8/16 data. Bank import merges listed slots, not a full erase.
- .PATCH (MSK1): one editable synthesis recipe plus live controls and amplitude ADSR. No mixer, MIDI routing, zones, track FX, arp or project macros. Import selects SYNTH on the target working track, preserving its other settings. Does not save or alter any saved project.
- .PROJECT (MSJ1): all four track records, global effects, EQ, macros, arp, local performance and selected track. Export either a saved A-D slot or the current working project. Import writes only the selected saved slot using the existing redundant sector-pair commit. Recall is separate and explicit.

Portable PATCH and PROJECT headers are 20 bytes: four-byte magic, little-endian payload length, 64-bit slot mask (S01=bit 0), CRC32 over bytes 0..15 and payload. Payload uses canonical MSP6 fields, not C structs, raw addresses or native padding. Project length is 1924 bytes, patch length is 408 bytes. Dependency masks include suspended oscillator references; projects include DIRECT and remembered DIRECT selection. Missing samples are allowed; the dependency mask is not proof of waveform identity. Back up the matching sample bank. Import rejects wrong type, version, length, CRC, invalid values and inconsistent dependency masks. Browser confirms the destination before mutation.

## Factory content workflow (after real hardware testing)

1. Use the final approved hardware library to export the curated MSU4 bank and saved Project A (MSJ1). Export individual patches too if desired.
2. Verify both files, reconcile all references against the exact supplied sample bank, validate synthesis geometry, and reject missing dependencies unless intentional. Do not merge the starter bank: initialize a clean catalog with only the supplied resources.
3. Build deterministic factory flash data using the authorized installation geometry, transactional directory and project storage code. Put the supplied project in A, leave B-D empty, mark A as the last active project on a clean installation.
4. Verify each sample's name, format, rate, frames, loop and bytes, exact canonical project roundtrip, and clean boot/recall in emulator and physical device. Leave all resources user-editable. Warn that updates may erase content; require separate exports before upgrades.

The present adapter is WASM/browser-only. Actual FM1 USB/MIDI resource transfer, flash authorization and installation are not yet implemented or approved by this change. No hardware installer produced. Future physical transfer should reuse the same codec, stream through bounded buffers and preserve validation/PANIC/write gates; do not copy the large WASM transfer buffer into device RAM.
