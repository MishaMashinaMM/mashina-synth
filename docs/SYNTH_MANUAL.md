# MASHINA SYNTH — User manual

**Validated browser development preview for the M-VAVE FM1. No hardware installer yet.**

Open the [Web Emulator](https://mishamashinamm.github.io/mashina-synth/emu/), press Switch on and allow audio. This manual describes SYNTH, not the six-track MASHINA Performance firmware, MASHINA DRUMS, MASHINA SEQUENCER or JIANT. Do not install inherited packages.

## 1. Quick start: make a layered instrument

The first browser session has 16 starter waveforms (S01 BASS and S02 LEAD are user-supplied PCM8, S03–S16 are generated fixtures) and a simple T1 patch. T2–T4 have no enabled oscillators. These are test fixtures, not the final factory collection.

1. Open SEL. Turn ALGORITHM to select T2 (check the T2 label at the top of the display). On a touch screen drag the knob up/down; with a mouse drag or use the wheel. Left/right keyboard arrows also select tracks.
2. On SEL 1/2, turn K1 clockwise from OFF to select a populated sample, e.g. S01 BASS. K2–K4 assign additional oscillators of that same track.
3. Open EDIT. PRESETS selects OSC 1–4 or PATCH. Use SELECT to move through the target's pages. Change oscillator mode, level and pitch; use ENV to set amplitude attack, decay, sustain and release.
4. Open GLO 1/8 (MIXER). Select T2 with ALGORITHM. Set K1 MIDI channel to match your controller (use the same channel as T1 to layer them), K2 volume, K3 pan and K4 STATE. Turn K4 left for MUTE, right for ON. ACT at the right indicates note activity; it is read-only.
5. Play the built-in keys or send external MIDI. GLO 6/8 K3 KEYS=ALL plays eligible unmuted tracks; SEL plays only the selected track. For external MIDI, use K4 MIDI=CH for independent channel routing or SEL for selected-track routing.
6. SAVE 1/2: K1 selects A–D, K4 arms SAVE, OCT+ confirms. Export a complete .SYNTH file from the browser library to keep a separate backup.

## 2. Panel and navigation

| Control | Function |
| --- | --- |
| ALGORITHM | Select track T1–T4 on track pages. Dedicated function in REC and some menus. |
| SELECT | Page navigation; REC mapping row selection. Pages begin at 1 and remember their last position during the session. |
| PRESETS | EDIT oscillator/PATCH; LFO modulation route; SEQ sample list. |
| K1–K4 | Edit labeled controls. In tables, edit the highlighted track. |
| HOME | Live synthesis controls. Hold HOME for device settings. |
| FX | Track/shared effects pages. |
| SEL | Oscillator sources and SYNTH/DIRECT playback. |
| ENV / LFO | Amplitude, modulation envelopes, LFOs and modulation matrix. |
| EDIT | Oscillator and PATCH synthesis editing. |
| GLO | Mixer, routing and settings. Hold for performance shortcuts. |
| ARP | Per-track arpeggiator. |
| SEQ | Sample browser, not a sequencer. |
| PLAY | RENDER a new waveform, not song playback. |
| SAVE | Projects and initialization/copy tools. |
| REC | CC macros; long press for A–D live recall. |
| OCT− / OCT+ | Keyboard octave, or cancel/confirm/audition where labeled. |

The golden track row is selected; muted track names are dimmed. Section LEDs are brighter for the foreground/held button. On the computer, up/down arrows turn SELECT, left/right turn ALGORITHM. Shift-click holds a button in the emulator; release it after using the shortcut.

## 3. Samples, oscillators and PATCH

All four tracks share 64 sample addresses S01–S64. A PATCH is an editable four-oscillator synthesis recipe; it references samples rather than copying their data. A PROJECT contains the four tracks and performance settings. A sample may be referenced by any number of tracks.

SEL 1/2 SOURCES: K1–K4 OFF or populated sample slots, one per oscillator. SEL 2/2 PLAYBACK: K1 chooses SYNTH or DIRECT; K2 chooses the DIRECT sample. DIRECT plays the sample without the oscillator graph; your editable PATCH remains available when you return to SYNTH. Empty patches are valid and silent.

HOME 1/2 CONTROLS: LEVEL, CUTOFF, ATTACK, RELEASE. HOME 2/2 OSC MIX: four oscillator gains. The latter is inactive for OFF sources and DIRECT tracks. Level and envelope edits are live; structural edits may stop the track's notes. Retrigger to hear the new graph.

EDIT: PRESETS chooses OSC 1–4 or PATCH; SELECT changes the target page. Enable a source first in SEL. Common oscillator controls are MODE, LEVEL, COARSE and FINE.

- PCM: ordinary sample playback with START, END, LOOP and DIRECTION.
- TABLE: wavetable playback with START, power-of-two SIZE, CYCLES and SCAN. Source must have enough frames; changing a sample can suspend an incompatible oscillator rather than silently altering geometry.
- GRAIN: granular playback with SIZE, POSITION, SPREAD, SCAN, DENSITY, PITCH JIT, REVERSE and WINDOW.
- PATCH: resonant filter (type, cutoff, resonance, drive), oscillator pair interaction (ADD, RING, AM, DIFF, XFADE), pair mix and wavefolding. A single oscillator can pass through its pair.

ENV 1/5 AMPLITUDE: attack, decay, sustain, release. ENV 2–5: four modulation envelopes, ATTACK/HOLD/DECAY/END. LFO 1–2/3–4: four LFO shape/rate pairs across pages 1–2; page 3 MOD MATRIX has 16 routes. PRESETS selects route, K1 SOURCE, K2 DEST, K3 UNIT, K4 AMOUNT. OFF disables a route. Unavailable destinations are skipped; stored incompatible routes suspend until their targets become valid. FX pages adjust track and shared effects (the GLO sends control how much of each track reaches them).

## 4. GLO — mixer and performance

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 MIXER | MIDI 1–16 | VOL 0–127 | PAN −64…63 | STATE MUTE/ON |
| 2 ZONES | MIN note | MAX note | VMN velocity | VMX velocity |
| 3 TUNING | TRN ±36 semitones | FINE ±50 cents | DLY 0–50 ms | VEL OFF/1–127 |
| 4 SENDS | DIST | CHOR | DLY | REV |
| 5 EQ | LOW | MID | HIGH | EQ ON/OFF |
| 6 PERFORMANCE | BPM 40–240 | TUNE ±50 cents | KEYS ALL/SEL | MIDI CH/SEL |
| 7 SYSTEM | LOAD ECO/LITE/FULL | AUDIO OUT | SPEEDUP | TRACKS (read-only 4) |
| 8 BLUETOOTH | Bluetooth panel | | | |

MIXER ACT is a fifth, read-only activity column, not assigned to a knob. Muting stops that track's notes and pending triggers, preserves its volume and patch, and leaves other tracks playing. Unmute and play a new note; old notes are not retriggered. Shared FX tails can continue. Mute states are saved with the project.

Hold GLO and press one of the first four black keys (F#3, G#3, A#3, C#4) to toggle T1–T4. This changes the same STATE as K4. Hold GLO plus OCT− for PANIC (stop notes). Release GLO before playing normally.

Example split: assign T1 and T2 the same MIDI channel, set T1 MAX=B3 and T2 MIN=C4; adjust volume independently. Example layer: same channel and overlapping note/velocity zones. For independent multitimbral playback, give tracks distinct channels and use MIDI=CH. The local KEYS setting is separate from external MIDI routing.

GLO EQ is musical pre-effects EQ; SPEAKER EQ in HOME settings is final output correction. Bluetooth on the emulator is simulated; physical pairing, CPU performance and external hardware MIDI clock behavior still require device validation.

## 5. ARP and REC

ARP 1/2 PATTERN: MODE, RATE, OCT, GATE. ARP 2/2 FEEL: SWING, PROB, HOLD, ORDER. Settings are per track, tempo is shared GLO PERFORMANCE BPM. HOLD can keep an arpeggio running after key release; PANIC clears latched notes. All original live arpeggio modes except TRNS are available.

REC: up to 32 CC mappings per project. Select a row with SELECT; OCT+ arms capture. Send a supported MIDI CC from your controller, navigate to the parameter and turn its knob to capture the target (capture detent does not edit it). ALGORITHM enables/disables a mapping; K1 RANGE/TOGGLE, K2/K3 endpoints (0–127), K4 reverses direction. OCT− deletes with confirmation. Supported destinations include synthesis/live controls, compatible modulation, FX, mixer level/pan, sends and EQ; source selection and structural edits are excluded. STATE itself is not a REC target. Incompatible targets suspend without losing their mapping.

Hold REC to enter live recall (about 700 ms): FX=A, SEL=B, ENV=C, LFO=D. Hold REC again to exit. Recalling a saved slot replaces unsaved working edits and stops old notes; an empty slot leaves the current project intact.

## 6. SAVE and settings

SAVE 1/2 PROJECT: K1 A–D, K2 LOAD, K3 ERASE, K4 SAVE. Arm the action with its knob, OCT+ confirms, OCT− cancels. LOAD recalls the saved project. ERASE removes that saved slot, not its samples or the current working patch. SAVE replaces the selected slot with the current four-track configuration.

SAVE 2/2 TOOLS: K1 INIT TRACK, K2 INIT PATCH, K3 INIT PROJECT, K4 COPY TRACK (choose destination; ALGORITHM selects source). Confirm with OCT+. INIT PATCH clears synthesis settings, preserving routing; INIT TRACK resets the whole track. INIT PROJECT resets the working configuration, not the sample bank or other saved slots. COPY TRACK duplicates settings/references, not waveform data.

Hold HOME for CONTROLS (hold time, speedup, sleep, load), AUDIO (speaker EQ, stereo/mono, USB audio/level), SYSTEM (cores, clock, calibration, about). RESTORE LAST is always on: boot restores the most recently saved/recalled available project, or the first valid saved slot. Working edits are not automatically saved. Physical settings shown in the emulator do not prove hardware support.

## 7. SEQ and PLAY

SEQ 1/2 SAMPLES shows only populated slots, names, raw bytes and reference counts. PRESETS selects a sample; K1 ALL/USED/UNUSED/USE, K2 SLOT/NAME/SIZE/USAGE, K3 exact reference count in USE mode. Page 2 DETAILS displays waveform, rate, duration, PCM format, allocated/raw bytes, loop and track references. OCT+ auditions the raw sample, OCT− stops. No destructive actions here.

PLAY opens RENDER for the selected SYNTH track. Page 1 K1 DEST, K2 LENGTH (1–10000 ms), K3 RATE (11.025/22.05/44.1 kHz), K4 LOOP. Page 2 K1 LOOP START, K2 XFADE, K3 FORMAT PCM16/PCM8. OCT+ starts; overwriting an eligible occupied destination needs a second confirmation; OCT− cancels. RENDER produces a dry C4 waveform; does not overwrite the patch or switch to DIRECT. Live amplitude ADSR, HOME controls, mixer and FX remain independent. Choose the output sample in SEL to reuse it. RENDER protects sources referenced by live and saved projects. Cancelled/failed writes can leave a confirmed destination empty.

## 8. Web Library and backups

The library below the emulator works with the virtual FM1 only. Select a slot and import WAV, choose original or supported resampling rate and PCM16 (default) or PCM8 (half the byte cost, lower resolution). Names are limited to 15 printable ASCII characters; sample data is mono at 8–44.1 kHz. 304 KiB shared waveform capacity; allocations round up to 16 bytes, maximum one contiguous sample 268 KiB. Fragmentation can prevent an allocation even with enough total free space. All resources refer to logical slots, not sample names.

| File | Contents | Import behavior |
| --- | --- | --- |
| .SMP | Sparse sample bank, names, loops, rates, PCM8/16 | Merge listed slots; other slots remain. |
| .PATCH | One editable synthesis patch, live controls, ADSR | Replace synthesis on chosen working track; retain routing, FX, mixer, ARP. Select SYNTH. |
| .PROJECT | All four tracks, project-wide settings and macros | Import into saved A–D destination; recall separately. |
| .SYNTH | Complete bank, A–D including empties, working project, active/last project, optional device preferences | Replace entire collection after confirmation and isolated verification. |

Export all .SYNTH before upgrades or experiments. To import, choose the file, decide whether to restore device preferences and confirm the summary. A successful import also restores unsaved working edits to RAM; SAVE them to retain them after a reload. A refused restore leaves the running collection intact. Missing sample dependencies remain missing, with a warning; individual PATCH/PROJECT files cannot verify waveform identity. Keep their matching bank. Sample replacement/deletion/bank import stops notes globally, preserves patch references, and suspends affected oscillators until compatible waves return. Browser saves are local to this origin and browser, not cloud backups. Private mode or storage quota can prevent persistence; keep downloaded files.

## 9. Troubleshooting and release status

- Only T1 sounds: select T2–T4 via ALGORITHM; assign their sources in SEL, check STATE=ON, channel/zone, level and KEYS/MIDI routing.
- No sound: Switch on, check MASTER, HOME LEVEL, oscillator gains, source presence, ADSR, VOL and STATE. Try raw sample audition. If HOLD is active, use PANIC.
- Cannot render/import: check free space and contiguous extent, protected source references, format and whether render is already running.
- Lost changes on reload: project edits must be saved explicitly; check browser storage and import your .SYNTH backup.
- Physical FM1: no hardware installer or device Web Library connection is authorized yet. Never flash a compile-only probe or the inherited installer. Firmware updates will be clean installs; back up first.

The current browser preview passed native memory, synthesis/UI, storage, portable collection and real-browser regression tests. Final factory samples and default Project A will follow hardware testing. Physical flash safety, external transfer and real device timing are still pending.
