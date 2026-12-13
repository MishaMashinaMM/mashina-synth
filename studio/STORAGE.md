# STUDIO persistent storage — first audit and reference model

## Physical geometry (existing firmware sources)
Sources: firmware/hal/fm1_flash.h FL_DATA/FL_OTA/FL_GLOB/FL_AUTO/FL_VBANK,
firmware/src/storage.c legacy map, firmware/app.ld and tools/fm1pkg_make.py.
The main NOR data region is [0x97000,0xE0000): 73 x 4096-byte sectors =
299008 bytes (292 KiB). It currently holds legacy project, preset, song
and other data; it is NOT empty on installed devices. STUDIO must own a
distinct format and require explicit backup/format at installation.
Keep OTA staging 0xE0000–0xE4FFF, autosave/voice-bank margin 0xE5000–
0xE7FFF, stock VM backup from 0xE8000, globals 0xFC000–0xFEFFF and
other reserved ranges out of the new storage allocator. Do not assume
unused application flash is persistent storage. Native probe compiled
397480/551568 application bytes; 59104/98304 main RAM, 43200 pool spare,
20992 LOWBUF spare; these figures exclude restoration of essential
features. RAM regions have separate purposes and are not additive
guaranteed free heap.

## Conservative candidate geometry (NOT approved flash write map)
- A: [0x97000,0xBB000), 144 KiB.
- B: [0xBB000,0xDF000), 144 KiB.
- Spare: [0xDF000,0xE0000), 4 KiB (reserved, no use yet).
- Budget 136 KiB logical content within either bank, allowing 8 KiB
  per-bank margin for evolving format, settings, bookkeeping and recovery.
  Metadata assumptions below are estimates, not fixed preallocated quotas.
- Commit whole database snapshot to inactive bank, CRC covering generation,
  length and payload, verify complete data, commit marker written last.
  On boot choose valid newest generation using wrap-aware comparison.
  Keep old bank intact until next transaction; do not erase active bank.
  Cascading motif deletion and song cleanup committed in same generation.
  Stream snapshot generation with bounded scratch, not 144 KiB in RAM.
  Never do erase/program during recording or playback. Edits stay volatile
  until successful save. Reject out-of-space before writes. Warn on
  unrecognized existing format; never silently format or migrate.
- Hardware HAL has 4 KiB erase and <=256 B program pages. Reference model
  does not test electrical failures, NOR busy time, endurance, arbitrary
  partial sector erase, or bootloader/update interactions. Full-snapshot
  save is deliberately conservative but potentially slow and write-heavy;
  evaluate sector-level journal/compaction or incremental copy-on-write
  before production. Do not enable persistence until protection and
  installation policy are validated. Do not promise 292 KiB usable.

## Note and occurrence encoding
Initial 4/4, 480 PPQN, 1–32 bars; max motif length 61440 ticks.
Fixed note: absolute start u16 + duration u16 + MIDI pitch u8 + velocity
u8 = 6 bytes. Sorted alternative: delta start varuint + duration varuint +
pitch/velocity = often 4–5 bytes; select shorter encoding per motif, so
never above 6 B/note overall. No CC events, no note-off duplicates.
Duration bounded by motif end in this model (recording boundary policy
still to be finalized). Exact MIDI timing retained. Empty motifs valid.
One occurrence = zero-based start bar u16 + motif ID u16 = 4 bytes;
track implicit from list. ID zero invalid. No repeat modifier, no
per-reference transpose/velocity. 16-bit fields are encoding limits, not
promised UI capacities. References validated for existence and overlap.
No fixed slot reservation; directory overhead grows with object count.
Stable IDs for live objects; recycle only after all references deleted
and transaction committed, never renumber other objects.

## Capacity examples
136 KiB planning budget = 139264 bytes. Model 32 bytes metadata per motif,
512 bytes per song including compact instrument/mixer data, and 4 bytes
per occurrence. These metadata sizes require confirmation against final
patch representation; global settings and format overhead in margin.
Examples use 6 tracks x 64 references per song, not a per-song limit.
| motifs | songs | references | notes @ 4 B | @ 5 B | @ 6 B |
|---:|---:|---:|---:|---:|---:|
|256|8|3072|28672|22937|19114|
|512|12|4608|24576|19660|16384|
|512|16|6144|22528|18022|15018|
|1000|16|6144|18624|14899|12416|

512 motifs, 12 songs and 4608 occurrences fit at an average 32 notes
per motif even at 6 bytes/note, under these assumptions. 16 songs at the
same reference density trade some note capacity. A single 32-note motif
at 16 occurrences takes 192 + 64 = 256 bytes worst-case note/ref data,
versus 3072 bytes for 512 duplicated fixed-width notes (metadata excluded).
Actual capacity depends on note count/density, song count, patch data and
reference count; these are estimates, not firmware guarantees.

## RAM and playback strategy
Do not load the whole database in RAM. Immutable active snapshot in NOR,
small directory/index and bounded read-ahead buffers for up to six song
tracks. Recording/editor uses decoded notes for current motif; REPLACE
needs original (can remain on flash), last completed and current take;
undo needs separate delta or checkpoint. A 2048-note decoded 6-byte
buffer is 12 KiB, two takes 24 KiB; actual C layout and additional indexes,
live-note tables, scheduling queues and Bluetooth costs need measurement.
Do not set a 2048-note hard cap until RAM budget is tested. Never put
flash erase/program in audio ISR. Flash reads and storage scheduling
need device timing tests with BLE, USB and shared audio governor. Avoid
destructive changes to references while playback reads old snapshot.
MIDI export should expand occurrences on demand, not allocate a linear
copy of a whole song in RAM.

## Host prototype
Run python3 studio/storage_probe.py. Tests randomized note round trips,
adaptive encoding bound, canonical variable integer validation,
arrangement conflicts and cascading deletion, CRC corruption, generation
wrap and simulated interruption after each erase/page-program operation
and each final marker byte. Snapshot payload in this probe is illustrative
serialization; complete on-disk object schema, firmware codec, directory,
write HAL, fault injection on real hardware and installer not implemented.
