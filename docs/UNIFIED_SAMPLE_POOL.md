# Universal sample pool (64 slots)

S01–S64 are identical addresses in one best-fit sector allocator. Any oscillator can reference any populated slot. A track may play any slot directly using one sample reader or run its synthesis recipe. A streamed FREEZE renders into an explicitly chosen eligible address, not a slot reserved by track or sample origin. A destination referenced by any configured recipe, including its own input, is blocked before erase; another track's direct/cache reference also blocks replacement. The target's own rendered cache may be detached. Detached caches overlapping replaced bytes are invalidated. No duplicate waveform is required for further synthesis. Direct audition installs an explicit simple PCM recipe, not reconstructed provenance; preserving the previous editable recipe across such a mode switch remains a UI/project feature.

## Sample rates

Native mono PCM16 at any integer rate from 8000 through 44100 Hz, with a 16-bit rate per catalog entry. Mixed rates are supported in the same bank and recipe. PCM and granular readers scale their step at note start; wavetable pitch uses its cycle-based phase, independently of source recording rate. No full-rate copy in RAM/flash. Live DSP remains at 44100 Hz. Streamed FREEZE still writes 44100 Hz; selectable lower-rate rendered output needs antialiasing and rate-aware loop timing, not simple sample dropping. The fast aligned root helper is restricted to full-rate input; use the general renderer otherwise.

## MSU2 format

Little endian header: magic MSU2, total byte length, CRC32 of all bytes after the header, populated entry count (1..64). Each 16-byte directory entry, sorted by zero-based slot, stores tag (slot low byte, sample rate next 16 bits, upper byte zero), frames, inclusive loop start, exclusive loop end (both zero for no loop). Payloads follow contiguously in entry order. No offset table or directory-sized export scratch. Sparse import merges listed slots, validates the entire input and simulates all allocations before erase. Commit and readback are per slot; a 64-bit completion mask reports partial completion if storage fails mid-transfer. Legacy MSB1/MFB1 parsing exists only as development/test compatibility; the normal packer and catalog export now use MSU2. PCM byte counts exclude sector rounding and durable metadata.

## Status

Portable allocator, DSP, transport and RAM-backed target compile harness. Physical NOR layout, durable metadata/recipe provenance, boot recovery, Web Library, USB transfer and dedicated editing/navigation still pending. Referenced samples remain conservatively locked until explicit replacement/recompile support is implemented. No physical flashable release is authorized by this prototype.
