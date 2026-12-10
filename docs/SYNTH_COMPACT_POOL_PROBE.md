# Compact pool — integrated browser design (not production firmware)

**Current status:** C compact allocator, MSD5 directory, scratch/journal recovery, mixed-depth rendering, project storage and browser integration are implemented and validated in host and WASM tests. The original investigation below records design history; physical NOR safety and write authorization remain pending.

Baseline: faf723210500dbfdedaad166fdc93b6b171a1f20. Native image 512100 / 551568 bytes; only 6700 additional bytes above mandatory 32768-byte reserve.

## Candidate geometry
Keep 67 main sectors and 8 application-tail sectors. Keep the first retired sector (0xe5000) for samples; reserve 0xe6000 for scratch and 0xe7000 for journal, subject to physical ownership audit. Total waveform capacity 304 KiB (76 sectors), maximum individual extent 268 KiB. Allocation units 16 bytes, 19456 total units; uint16 first/count still sufficient. No physical discontinuity crossing. Maximum padding 15 bytes/slot. Directory magic and geometry must change; no migration required. Portable MSU4 payload does not need physical allocation fields.

## Transaction contract
- Global PANIC, serialized mutation, native audio/core parking when appropriate.
- Commit directory invalidation of destination before any waveform erase. Never invalidate a rendering source. Existing contract allows an empty destination after interruption, but no damage to other samples.
- Whole sectors covered by the destination extent may be erased directly. For a partially covered sector, stream an image into the dedicated erased scratch sector with only the destination interval masked to FF. Preserve all bytes outside that interval. Use small page-size RAM chunks; the model uses full sector arrays only for simulation.
- Verify scratch image, publish a journal with target address, image CRC, header CRC and separately programmed last marker. Real journal must validate geometry, ownership and correspondence to committed directory state before replay.
- Erase original sector, copy scratch to original, verify byte-for-byte. Erase and verify journal before any subsequent destination payload writes. A valid journal must be replayable repeatedly on reset; scratch must not be reused while a valid journal exists. No journal means no restore needed under the modeled ordering. Invalid/unexpected records and ambiguous I/O require explicit failure handling.
- Prepare all affected sectors, then stream destination payload, verify CRC, then commit directory entry. A power cut during payload transfer leaves destination absent. Deletion itself only needs durable invalidation.
- Recovery must happen before mapping/CRC validation of neighbouring samples. With hardware writes not authorized, do not replay physically; report recovery required and do not expose unverified mappings. No boot auto-format.
- Native HAL must support arbitrary byte offset maps and page-split programming, including non-sector-aligned PCM data. All accounting/UI/API consumers of sector counts need audit. Keep per-waveform bytes separate from aligned allocated bytes and physical reserved overhead. Best-fit placement and fragmentation checks are control-path only.

## Executed design probe
Run node synth/probe_compact_pool.mjs. Tested 1818 simulated interruption points/partial operations during preparation and payload writes and 39312 interrupted recovery cases. Covered single shared sector, both boundary sectors, intervening full sector, full-sector allocation, first and last allocation units. Checked that unrelated bytes survive and retry succeeds; 64 x 336 bytes allocate 21504 bytes. Prefix partial erase/program model only, abstract durable directory transaction; not native C, physical NOR timing, arbitrary bit corruption or full integrated transaction validation.

## Remaining before production
Verify physical arbitrary-offset/page-split NOR programming, ownership, real power-cut behavior, core parking, stack and writable image size, installation lock and hardware transfers. Keep 32 KiB engineering reserve. C recovery tests, mixed-depth playback/render, integrated storage and browser tests already run in CI. Do not authorize physical writes or ship an installer from this probe.
