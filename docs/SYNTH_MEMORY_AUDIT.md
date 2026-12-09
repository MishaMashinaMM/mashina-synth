# SYNTH memory audit, first storage layout

## Verified baseline (f929585, FM1 compile-only)
Application 471892 / 584336 bytes (112444 free), main RAM 87248 / 98304 (11056 free), buffer pool 291840 (27648 spare reported by build). App free bytes are NOT persistent storage: the existing packer pads the image and loader rewrites [0x4000,0x93000). Do not shrink/change loader, encrypted window, SDK package geometry or boot code to reclaim flash in first hardware release.

## Physical NOR 1 MiB
| Interval [start,end) | Size KiB | Ownership / decision |
|---|---:|---|
| 00000–04000 | 16 | Boot/header; preserve |
| 04000–93000 | 572 | App/config package; preserve layout |
| 93000–97000 | 16 | Reserved/gap/update record search; preserve |
| 97000–99000 | 8 | Proposed MSD1 A/B sample directory |
| 99000–9B000 | 8 | Reserved A/B active project/settings/recipes; codec pending |
| 9B000–E0000 | 276 | 69 contiguous 4KiB sample sectors |
| E0000–E5000 | 20 | OTA staging; preserve |
| E5000–E8000 | 12 | Retired auto/FM6 sectors; reserve pending audit |
| E8000–EA000 | 8 | Stock OTA / BTIF; preserve |
| EA000–FC000 | 72 | USR; preserve |
| FC000–FF000 | 12 | Old globals; reserve pending audit |
| FF000–100000 | 4 | key_mac; preserve |

Main application store is 73 sectors =292 KiB. After four metadata sectors, 69 sectors =282624 bytes =276 KiB waveform storage. Without sector-rounding waste: 3.204s at 44100 PCM16 mono, 6.409s at 22050, 12.817s at 11025, 17.664s at 8000. Up to 64 one-sector samples fit. Actual capacity depends on sector rounding. Reserved project sectors are for active project and settings, not proven capacity for 64 complete provenance recipes; separate recipe library/optional provenance allocation requires design.

The loader has a recognized MASHINA-FM1-LIB96-MPS2-ABI-0001 transition that erases A0000–A2000 (two sectors). It is NOT a SYNTH transition. Old firmware can overwrite this entire window. Do not claim compatibility when switching firmware; backup before switching. Do not emit the old tag for SYNTH. A new explicit first-install policy is required. No old preset/project/autosave writer may remain active in a production SYNTH build.

## Directory
MSD1 two-copy snapshot: 32-byte header and 64 x 24-byte canonical entries, 1568 bytes per copy within a 4KiB erase sector. CRC covers magic, sequence, geometry and all entries; validity header programmed last after payload readback. Each entry carries first relative sector, count, frame count, loop boundaries, PCM CRC, sample rate. Empty entries canonical zero. Validates exact extent sizes, non-overlap, geometry/rates and sequence rollover; load never formats automatically. Failure of an I/O read blocks writes rather than guessing. Destructive sample overwrite must first durably commit an invalidated directory, then erase/write/verify PCM, then commit new record. This module is portable; physical flash callbacks, payload-CRC boot mapping, format confirmation, legacy writer removal and project journal are not wired. No actual flash writes authorized.

## RAM
Largest inherited allocations: trk 16536 B (six tracks, including retired voice state); project scratch 12876 B, user banks 6160 B, project wire 3840 B, mutation anchor 3840 B, upf 3728 B; legacy .noinit project slots 15360 B. Pool FX/UI: canvas 72000 B, delay 65536 B, slicer 32768 B, reverb 32768+9874 B, resampling table 15360 B, UAC 8192 B. Keep audio/UI buffers until new UX and effects policy is decided. Legacy code has cross-references and cannot safely be declared removed based on symbol sizes alone. Four-track compile probe reduces NPART from six to four, with no legacy-format compatibility promise, plus shrinks temporary demo waveform RAM from 8192 to 5120 bytes. Both are compile-only; actual storage removes the demo RAM entirely. Do not flash this probe. Next replace old project/settings/editor and track state, then enable physical backend behind explicit first-install guard.

## MSP2 revision
Four selectable projects use two redundant two-project sector pairs at 0x99000–0x9D000. Sample pool now 67 sectors (268 KiB), not the earlier single-project estimate. Earlier table above retained as audit history.
