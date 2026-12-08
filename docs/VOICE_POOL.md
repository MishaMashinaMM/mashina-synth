# Dedicated sample voice pool

The standalone DSP target no longer depends on legacy engine allocation. The note pool (24 entries) and sample reader pool (48 entries) are separate fixed-size arrays, with adjustable admission budgets. These are build-time engineering ceilings, not actual FM1 polyphony claims. An unfrozen four-oscillator note consumes four readers; a frozen note consumes one. No allocation in the audio path.

Four tracks store their own slot-indexed recipes, live controls, channel, note/velocity ranges and volume/pan. Note off releases a note; repeated note on replaces the same pitch on that track. Admission may reclaim released notes, quietest first; if all remaining notes are held, reject new notes rather than cut held ones. Admission rejection leaves other voices unchanged. Tail reclamation and same-note retrigger currently cut immediately; a bounded fade reserve is a later improvement. Changing a patch stops that track before modifying referenced state.

Bank replacement stops all notes, clears derived cache references and recompiles retained recipes by slot index. A generation mismatch stops playback. The caller must stop playback before freeing any source or frozen cache data. No automatic persistent identity or flash writing yet.

The pool offers mono per-track block output for integration into the existing track mixer and shared FX, and a standalone stereo mix for host tests. It must be serialized by the caller; no concurrent core renders or MIDI mutation are authorized yet. Root MIDI note 60 and matching sample/output rate are temporary conventions. No actual FM1 hardware benchmark or package is produced by the native tests.
