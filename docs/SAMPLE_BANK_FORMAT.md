# MSB1 source bank (experimental v1)

Eight replaceable logical slots. Empty slots allowed. A recipe references slots 1–8 in UI (indices 0–7 in C). A bank never contains recipe/preset data. Initial portable format: mono signed PCM16 little-endian, fixed 44.1 kHz and MIDI root 60. This is a bring-up format, not a final compression or rate decision.

| Offset | Data |
|---|---|
| 0 | ASCII MSB1 |
| 4 | Total byte count, u32 LE |
| 8 | IEEE CRC32 of all bytes starting at 16 |
| 12 | Reserved zero |
| 16 | Eight 16-byte entries: offset, frame count, loop start, loop end (exclusive), u32 LE |
| 144 | Contiguous PCM payload in slot order |

Empty entries are all zero. Nonempty entries must be canonical contiguous ranges, no overlap or trailing bytes. Loop disabled when both endpoints zero; otherwise start < end <= frames. At least one sample required. CRC detects corruption, not malicious modification. Generation is separate from file CRC and is assigned on activation.

`python3 tools/synth_bank.py ORGANIC.SMP --slot 1=choir.wav --slot 8=metal.wav --loop 1:1000:44100`

Host C inspection checks the complete bank before decode. Decode takes a caller-provided PCM buffer and never modifies outputs on validation failure. For future FM1 flash playback use validated direct flash reader or bounded blocks rather than keeping a second full copy in RAM. No USB, persistent bank write, power-loss recovery or installation support yet.
