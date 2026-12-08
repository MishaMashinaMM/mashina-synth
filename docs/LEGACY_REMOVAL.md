# Legacy engine removal

Remove every one of the fourteen MASHINA engines, their factory sound data, engine-specific editor/UI pages, migrations and dedicated voice state. Keep useful hardware and live-performance infrastructure; there is no old-preset compatibility requirement.

Baseline CI 48109244359: app 566948/584336 bytes; main data+BSS 93552/98304; pool allocation 310396 B, 9088 B free after second-core stacks.
Eight named legacy engine state objects total 30048 B: fm6_note, drw_v, drum_overlap_voice, drum_kit, drumlab_state, ac_state, drum_kit12 and ind_state. This is inventory, not verified reclaimed space. trk is 16536 B; legacy slicer sl_buf is 32768 B. Display and delay/reverb buffers are separate decisions.

First pass: sever the legacy engine table in a disposable CI checkout and link for measurement only. Direct references to legacy helpers still remain, so this is not a functioning firmware. Do not flash. Use remaining linked-symbol inventory and source consumer report to replace those dependencies, then remove the original eng_*.c implementations from the active target. The independent SYNTH DSP prototype contains no old synthesis engines.

The first unified native prototype supports slot-indexed recipes, one to four PCM readers, static additive and ring mixing, and one-rendered-oscillator freeze for matching sample geometry at unity rate. Live level, cutoff and amplitude attack/release remain outside the rendered cache. Bank generations reject stale caches within a running process; persistent content identity remains to be implemented. No on-device voice pool, modulation matrix, USB bank transfer or firmware integration yet.
