# STUDIO native engineering trial

The native application links the sequencer, storage, instrument snapshots, panel, display, internal keyboard, USB/TRS MIDI input and actual 22.05 kHz sound engine. The DAC path interpolates to 44.1 kHz. The first OTA-enabled linked audit fits the existing application slot with 320,776 bytes free. This does not authorize reclaiming the unused application slot or establish real-device audio performance.

## Candidate and recovery

The separate STUDIO one-device trial workflow produces an unpublished candidate (identity FM-1_921), only after native compilation and real-package simulated loader checks. It does not deploy to Pages or modify SYNTH main. It contains the package, local installer and integrity manifest.

Back up and verify the existing firmware's data first. Keep another FM1 on known-good firmware and retain its installer. Extract the candidate ZIP, run `python -m http.server 8765` in that directory, open `http://localhost:8765/` in Chrome, detect one FM1, and follow the installer instructions. Do not disconnect during transfer. The new loader preserves the previous data area during transfer, except for normal update-record cleanup. The data formats are incompatible. First boot without a valid STUDIO root presents FORMAT; short OCT+ arms, hold OCT+ confirms, OCT- cancels. Formatting makes old data inaccessible. A read failure must not be treated as permission to format. Both OCT buttons held five seconds retain UBOOT recovery. Return to the previous firmware and restore the verified backup if needed.

## First physical checks

1. Boot, display, panel response and recovery before formatting.
2. Confirm format only after backup; create/save a motif and song, restart and reload.
3. Internal keys, USB/TRS note input, note releases, panic, six-track playback.
4. Recording and editing, song patch persistence, distortion and FX, sustained polyphony.
5. Report resets, stuck notes, audio gaps or LCD flicker.

Temporary panel mappings: SCL selects SEL/OSC/FILTER, ARP selects ROUTING, HOME returns (long press panic). EDIT and SEQ select motif and song editors. ENV/LFO/FX select instrument controls, SAVE and GLO select management screens. OCT keys are contextual. LEDs and display polish are incomplete.

Eight starter ANALOG patches are included; songs save their six editable sound snapshots. A full named preset library and portable Web Library are not yet implemented. Standalone monitor patches are volatile. Bluetooth, outbound MIDI and USB audio are disabled for this first trial. Physical timing, polyphony and storage-write reliability remain unvalidated. No device is flashed by CI.
