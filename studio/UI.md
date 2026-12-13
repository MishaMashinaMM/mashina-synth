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
