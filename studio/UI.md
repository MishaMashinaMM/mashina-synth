# STUDIO UI — first design pass

Trial 07+ retains the hardware-tested editor gestures and the 240x240 panel.
Theme: STUDIO teal, dark background; top header with screen, object ID,
name, dirty mark and inherited battery/external-power indicator. Bottom
footer describes the relevant actions. Active button bright; others dim.

Implemented first pass:
- SEL: K1 preset, K2 volume, K3 pan (L/C/R), K4 mute.
- SEL subpages OSC and FILTER: four vertical value columns; unused slots
  visibly disabled. Full preset name on the second header row.
- ENV, LFO, FX: matching vertical columns; bipolar modulation fills from
  zero. Existing parameter ranges/engine mapping unchanged.
- ARP / ROUTING: MIDI CH, transpose, read-only engine, unused fourth column.
- GLO MIXER: BPM, volume, pan, mute; same columns.
- Header battery on native pages, including storage/format and modals.
- MOTIF, SONG, REC, libraries, SAVE and MONITOR retain their specialized
  layouts. Common footer rule where room permits.

Still to discuss page by page: REC/BACKING/REVIEW layout, editor pitch/time
density and footer values, library paging, HOME navigation, GLO subpages,
monitor readability and live page navigation. Do not treat the first pass
as a final hardware-validated UI. Storage schema unchanged.

## SEL refinement (Trial 08)
- Three pages: SEL 1/3 (preset, volume, pan, mute), OSC 2/3
  (wave, detune, oscillator mix, noise), FLT 3/3
  (cutoff, resonance, interval, unavailable K4).
- SELECT moves directly between the three subpages. Short SEL cycles
  them when already inside SEL; from another screen it recalls the last
  subpage for this session. Hold SEL to return to 1/3.
- ALGORITHM selects T1–T6. All six tracks appear in the instrument header;
  selected track has accent fill; muted tracks have an underline.
- Preset name remains visible. An asterisk next to it identifies a patch
  differing from the preset defaults. Song dirty state remains separate.
- T6 remains a fixed kit; only its supported controls are editable.
- No DSP, song format, factory bank or maximum capacity changes.
- Instrument edits while transport runs remain locked for now; safe live
  page navigation and live mixing will be handled in a separate pass.

## EDIT / MOTIF refinement (Trial 09)
- Keep the proven 16 pitches x 16 time divisions; no reduction in
  scrolling range, note count, PPQN, or motif duration.
- Exact quarter-beat and bar guides even on triplet grids; darker
  out-of-range cells, highlighted cursor pitch, velocity-shaded blocks,
  white selected-note outline and separate corner cursor. Amber playhead
  above the note blocks, sampled once per LCD frame.
- Current monitor track, visible bar, motif length, note count when idle
  and PLAY / NEXT LOOP when running. All four knob values shown at bottom:
  duration in ticks, velocity, musical grid name, offset in ticks. Exact
  note start (AT) and pitch; NEW indicates insertion defaults, NOTE an
  existing note. Selected note offset relative to its own grid anchor;
  insertion offset relative to cursor (clipped at motif edges).
- Drum monitoring labels match the actual procedural kit note families.
- Actual selected-note changes during playback mark NEXT LOOP until the
  new snapshot becomes active. Empty-cell defaults do not rebuild playback.
- Existing button/knob assignments retained; insert/delete still stopped
  transport operations. Storage and DSP unchanged.

## SEQ / SONG refinement (Trial 10)
- Retain six tracks and eight one-bar columns. Track selection is filled,
  muted rows underlined and their motif blocks dimmed. Motif IDs remain
  visible even in one-bar blocks (five digits split across two lines).
- Amber audible playhead within the current bar, current bar/beat at top,
  pass count at bottom. Separate white K1 start marker and corner edit
  cursor; whole selected occurrence outlined. Playback does not move the
  editor cursor or scroll its viewport.
- Pending motif ID, name and length; selected occurrence ID and length,
  insertion bar and readiness/overlap/capacity status. A thin lower rail
  previews pending motif span in the selected track, clipped to viewport,
  amber-red when insertion is invalid. The same pure placement check is
  used by rendering and actual insertion.
- K1 start, K2 ONCE/LOOP/REPEAT, K3 repeat count. K4 remains unassigned.
  Preserve PRESET motif selection, OCT+ insert/advance, OCT- whole block
  deletion and long OCT+ audition. Arrangement editing remains locked
  while playing/auditioning. No new saved fields or changes to scheduling.

## REC / BACKING / REVIEW refinement (Trial 11)
- REC 1/2: compact four-column controls (length, quantize, count-in,
  mode); target track, tempo, backing state, readiness, count-in
  and recording state; four beat lamps and pass progress, note count,
  CPU/voice/steal diagnostics. Settings visibly locked while recording.
- BCK 2/2: song ID, start/end inclusive bar range, backing switch,
  song name and range length when idle. Idle BPM reflects enabled
  backing song's tempo. SELECT changes page even during capture,
  without changing take parameters. Hold REC retains page-toggle shortcut.
- REVIEW: current vs last complete take (when available), notes, passes,
  mode and length, explicit empty replacement warning. OCT+ accepts
  into unsaved MOTIF editor (retaining recording track for monitoring),
  OCT- discards, hold REC retries immediately using existing settings.
  Short REC does not discard a take. SAVE remains explicit.
- No recording-clock, capture algorithm, DSP or storage schema changes.

## HOME / GLO / MONITOR (Trial 12)
- HOME: current motif/song context, six tracks with preset names, volume
  settings (not audio level meters), mute marks and active voice counts,
  CPU, cores and steals. Short HOME opens overview; short HOME again
  returns to the prior page. Hold HOME remains panic. Boot still restores
  the existing editor path. HOME does not switch objects or write data.
- GLO 1/3 MIX: BPM (song only), volume, pan, mute, ALGORITHM track.
  Standalone mixer also works with motif context; fixed 120 BPM preview
  displayed read-only. 2/3 STORAGE: actual object heap usage and counts.
  3/3 SYSTEM: firmware version, CPU/cores, internal audio rate, MIDI
  capabilities, panic/UBOOT shortcuts. SELECT or GLO changes page; recall
  last page in session. No fake writable CPU, BLE or system settings.
- Hold GLO opens MONITOR, with CPU meter, audible bar/beat/pass and
  per-track voice counts, steals, late count, queue depth, timing faults.
  Refresh even when stopped for live keyboard testing. Short GLO/HOME
  returns to previous page. HOME and MONITOR can be visited during motif
  or song playback without restarting it; PLAY from HOME returns to
  editor and performs its transport action. REC active/review/preview
  stays in REC to protect routing and take ownership.
- GLO mixer changes remain stopped-transport only. No new saved fields.

## SAVE and libraries (Trial 13)
- EDIT/SEQ library pages keep eight rows and their existing filters.
  Selected item's full name, matching count, current editor ID marker,
  separate remembered filter/selection/page for MOTIF and SONG. Explicit
  short OCT+ opens, hold OCT+ creates, OCT- returns to the editor. Empty
  filtered lists cannot create a new object by an accidental short press.
- SAVE lists the current object, its saved/unsaved state and all six
  actions, with short contextual action hints. Cancellation returns to
  the calling page; canceled naming/dirty/delete dialogs retain context.
  SAVE AS NEW allocates the next free ID, RENAME remains unsaved until
  explicit SAVE. DELETE still requires clean saved object and confirmation.
- Delete dialog names its target and preserves the existing warning about
  affected songs/references. No changes to data format or storage limits.
- Updated WASM and browser tests for GLO's MIX-first and HOME navigation.
