# Zero-copy bank playback

MSB1 maps each validated little-endian payload directly into the eight sample descriptors. No duplicate PCM storage, heap, or aligned pointer casts. Byte reads support unaligned banks and retain existing fixed-point interpolation and freeze. Host fixtures verify mapped and decoded samples produce the same output. Native int16 arrays and rendered buffers assume little endian (the host build rejects a known big-endian target).

The FM1 compile-only bridge now uses a single const MSB1 blob containing original test waves; validate once before audio initialization, not on note-on or in the audio ISR. This validates the target compiler's flash-resident byte access path, not physical playback or actual XIP throughput. Future mutable data banks require proven ownership, flash cache coherence and stopped voices during replacement. No writes enabled.

## Candidate storage
The inherited HAL admits app storage at physical 0x97000..0xE0000 (292 KiB), plus small disjoint regions. This is an existing store permission, not a new allocation. Existing project, preset and backup formats overlap it. Do not erase or reassign until new recipe/cache layouts and firmware migration/recovery policy are reviewed. The application slot is independently packaged and cannot simply be counted as replaceable data space. Keep OTA staging, calibration, MAC, bootloader and unknown areas intact.

MSB1 uses 44.1 kHz PCM16 initially; compression, variable rate, root note and cache capacity remain open.