# Four project slots (MSP6)

A–D each hold four 388-byte track records (PATCH, DIRECT selection and fingerprint, live controls, ADSR, mixer level/pan/enable, MIDI channel and zones, tuning, delay, velocity, FX and eight ARP fields) plus 352 bytes of metadata (selected track, local mode, 56 global fields, EQ, 32 seven-byte CC macros). Project payload is 1904 bytes. A/B and C/D each use two redundant 4 KiB sectors in [0x99000,0x9D000); presence masks distinguish empty slots; 32-byte group header plus two records = 3840 bytes. A save preserves the sibling, verifies bytes, commits the header last. No migration from earlier development formats.

S01–S64 are shared logical references, never copied PCM. Compact MSD5 pool capacity 304 KiB, allocation unit 16 B. Sample replacement can alter a referenced sound, suspend incompatible sources or leave a missing reference; RENDER protects live and saved references.

SAVE: PROJECT K1 slot A–D, K2 LOAD, K3 ERASE, K4 SAVE; OCT+ confirms, OCT− cancels. TOOLS INIT TRACK / INIT PATCH / INIT PROJECT / COPY TRACK. Erase affects saved slot only. Recall replaces the working configuration and stops old notes, without autosaving edits. REC held (~700 ms) toggles live recall; FX/SEL/ENV/LFO select A/B/C/D. Empty or invalid slots leave live state unchanged.

RESTORE LAST is hardcoded on: boot recalls last successfully saved/recalled valid slot or first valid project. The separate browser-only preferences journal at FC000/FD000 stores settings and last project; these sectors are not authorized physical storage.

Portable MSJ1 .PROJECT (1924 B) and MSK1 .PATCH (408 B) use canonical fields, not raw NOR. MSA1 .SYNTH stores all saved slots and the distinct working project plus bank and optional preferences. Full browser restore stages into a new emulator, verifies and swaps; save working edits explicitly for reboot persistence. See [portable resources](SYNTH_PORTABLE_RESOURCES.md) and [user manual](SYNTH_MANUAL.md).

Native read-only build and emulator validated. Actual device storage writes, timing and transfer remain unapproved.
