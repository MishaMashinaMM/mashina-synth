# Legacy asset removal stage

The compile-only bridge disables factory sound fallback and VOICE speech dictionary processing. Both belong exclusively to removed engines. CI verifies the two linked data symbols `LY_EN_DICT` and `mashina_factory_packed` are absent. The old editor, preset library, lyric text fields and their compatibility callers still exist; the final dedicated target must remove them, not retain these temporary stubs.

The slicer buffer is shared by the inherited live REPEAT, TAPE, GLITCH and SHUFFLE effects. It is not exclusively engine RAM. Do not count its 32 KiB as reclaimed until the performance effects are removed or redesigned; keep the decision separate from removing all fourteen sound engines.

No packaging, deployment or hardware flash permitted by this compile-only workflow.
