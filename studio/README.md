# MASHINA STUDIO — stage 1: ANALOG render probe

Experimental branch of MASHINA SYNTH. No changes to SYNTH main, no hardware
installer, no storage format, no public release. The first goal is reliable
24 simultaneous sounds (32 stretch), ultimately five melodic tracks plus
one percussion track with sequencer and Bluetooth active.

The inherited MASHINA ANALOG is already in this tree, but SYNTH's build
replaces its note/render path with the sample graph. This probe deliberately
does not apply either SYNTH bridge script. The disposable preparation script
connects only ANALOG in the legacy engine table and compiles a separate lean
render path alongside the original. No sample pool, grain graph, render/freeze
or SYNTH project UI is used by the probe. Legacy source/declarations remain
where the host harness needs them. This is not yet a physical flash/RAM audit
or removal of those files from the repository.

Lean path: SAW/SQR/TRI/SIN/PWM, optional second oscillator, detune/interval,
noise, existing low-pass, ADSR and inherited note controls. No SYNC/RING/SAW3,
wave morph, per-voice drive or extended filters. An explicit open-filter case
skips the per-voice filter, with a deliberate timbral difference. The test
patches are static. Track distortion remains inherited; lo-fi, simplified
modulation and percussion are subsequent work.
The old renderer remains the comparison baseline. Both use the original
44.1 kHz clock and mixer in the baseline build. STUDIO's new standard is a fixed 22,050 Hz internal clock for all voices, tracks and mixer buses, with 44,100 Hz stereo output after a single stateful linear interpolation stage. There is no per-voice rate switch or full-rate fallback. The generated pitch, envelope, LFO and filter tables follow the internal clock. Filter cutoff is capped at 9,922.5 Hz, and above-Nyquist oscillators are silenced rather than folded into false fundamentals. CTL stays 32 internal frames, so the control tick is now about 1.45 ms; inherited fixed-tick and FX constants require audit before device integration. All six tracks in this first test are melodic.

## Reproduce (fresh disposable checkout only)

```sh
python3 -m pip install Pillow fonttools
python3 -c 'from tools.build import generate; generate()'
python3 tools/studio_analog_probe.py
cc -O2 -w -std=gnu99 -DFELUCCA_NO_SEQUENCER=1 -DMASHINA_WEIGHTED_POLY=1 \
  -Ibuild/gen -Ifirmware/src tests/studio_analog_probe.c -lm -o build/studio_probe
for n in 24 32; do
  build/studio_probe reference "$n"
  build/studio_probe lean "$n"
done
mkdir -p build/studio22
STUDIO_INTERNAL_RATE=22050 python3 tools/gen_tables.py build/studio22/felucca_tables.h
cc -O2 -w -std=gnu99 -DFELUCCA_NO_SEQUENCER=1 -DMASHINA_WEIGHTED_POLY=1 \
  -Ibuild/studio22 -Ibuild/gen -Ifirmware/src tests/studio_analog_probe.c -lm -o build/studio22_probe
for n in 24 32; do
  build/studio22_probe lean "$n"
done
```

The host fixture explicitly raises the synthetic admission budget and uses
the inherited simulated second core (serial execution). It checks sustained
note counts, audible output, no steals during the sustained test, and note-off
cleanup; prints host timing per 44.1 kHz output frame for comparison, not FM1 timing. The output-rate test checks pitch-table calibration and interpolation continuity across block boundaries. Neither the host
test nor allocated voice slots demonstrate real-time capacity. Next stages:
validate the fixed-rate mixer on FM1 and optimize oscillators; independent drum renderer;
target compile/link report and read-only hardware timing build with normal
governor protections and real deadline measurements; then sequencing.
