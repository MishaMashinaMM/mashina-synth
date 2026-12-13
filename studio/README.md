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
44.1 kHz clock and mixer in the baseline build. STUDIO's new standard is a fixed 22,050 Hz internal clock for all voices, tracks and mixer buses, with 44,100 Hz stereo output after a single stateful linear interpolation stage. There is no per-voice rate switch or full-rate fallback. The generated pitch, envelope, LFO and filter tables follow the internal clock. Filter cutoff is capped at 9,922.5 Hz, and above-Nyquist oscillators are silenced rather than folded into false fundamentals. CTL stays 32 internal frames, so the control tick is now about 1.45 ms; inherited fixed-tick and FX constants require audit before device integration. All six tracks in the original ANALOG regression remain melodic; the separate combined test uses five melodic tracks plus the percussion track.

## Compact oscillator experiment

The 22 kHz table path uses seven octave-spaced saw tables with 64, 32,
16, 8, 4, 2 and 1 harmonics, totaling 3,598 bytes of constant waveform
data (no PCM instrument bank or runtime table allocation). Square and PWM
reuse two phase-shifted reads from the same table. Sine and triangle keep
the inherited implementation. Bank selection uses each oscillator's
actual phase increment, once per block, to stay below Nyquist; modulation
can switch banks at block boundaries. This is a deliberate timbral change:
finite harmonic count, linear interpolation, fixed amplitude headroom and
potential bank-transition artifacts. No claim of exact anti-aliasing;
interpolation images and the inherited triangle are not eliminated.
The old 22 kHz BLEP path remains available for comparative tests only.
Select the faster acceptable renderer after host and target benchmarks.

The host regression checks harmonic content, bank thresholds, wrap,
DC balance, square/PWM equivalence, pitch tables and output continuity.
The previous fixed-rate CI passed: 135.43/166.48 ns per output frame at
24/32 voices, versus 280.86/344.66 ns for original 44.1 kHz ANALOG.
These are host-only measurements, not device performance.

The oscillator comparison CI at fc77c85 passed. Same-run 22 kHz
BLEP/table timings were 103.88/104.71 ns per output frame at 24 voices
and 128.67/129.37 at 32. The difference is below 1%; no clear host
advantage. Keep both candidates for target tests; table data are not
a mandatory production dependency yet.

## Filter cost experiment

Cache the exact inherited T-SVF coefficients by effective cutoff and
resonance, using four unused per-voice state words. No extra voice RAM,
no shared mutable cache between cores. Invalidate at note-on; changing
cutoff or resonance recomputes coefficients. The host checks coefficient
equality and full rendered PCM digests against uncached reference on
24/32-voice mixed and low-resonance workloads.

An optional second candidate replaces only nonresonant, non-bypassed
filters with two cascaded fixed-point one-poles. 128 Q15 cutoff entries
(256 bytes), calibrated approximately to combined -3 dB cutoff.
Resonant patches keep the original T-SVF and exact cache, including acid
and resonant plucks. This changes response and phase for nonresonant
patches; it is not yet a production choice. Filter topology transition
resets states; live edit smoothing remains to be developed. The test
checks bounded step response at every integer cutoff and compares
sustained low-resonance performance. No hardware timing claim.

## Native 22 kHz compile audit and dual-core partition

Filter CI f1550b5 passed: exact cache audio digests matched all four
reference workloads. Low-resonance 32-voice original/cache/fastfilter
timings were 130.38/129.47/125.11 ns per output frame on the host.
Select the calculated oscillator and exact cached T-SVF as the conservative
native baseline; no quality-changing filter or table oscillator is mandatory.

The native probe preserves the I2S DMA geometry: 128 stereo frames per
half at nominal 44.1 kHz (actual codec clock approximately 44.118 kHz).
Two internal blocks of 32 frames at 22.05 kHz produce 128 output frames.
The hardware interrupt still owns output scaling, metronome, mono and
scope. The CPU load/peak meters and all deadline thresholds use the
44.1 kHz output domain, not the new synthesis FS. Existing two-core
dispatch, join, timeout/fault handling, adaptive weighted governor and
emergency shedding remain in place. Dual-core ceiling is 32, admission
still starts at the inherited 12 reference voices; no host test budget
override in native code. Native build intentionally disables USB audio,
flash persistence, OTA and BLE to establish a compile-only baseline;
wired MIDI and CDC remain selected. These are probe exclusions, not final
STUDIO feature decisions. No loader, package, installer or deploy job.

The scheduler chooses the minimum predicted peak workload over all
whole-track assignments, accounting for shared FX on core 1 and using
existing smoothed track timing and voice estimates. Ties retain the
previous assignment. This does not split voices within one track.
The host checks 20,000 cost distributions against exhaustive reference,
plus a split-versus-serial PCM digest with the same admission cap.
Real parallel execution, scheduler overhead, and CPU timing still
require device validation.

Remaining rate audit before a playable build: inherited delay/reverb
line lengths and modulation constants (fx.c), duck hold (1103 samples),
global EQ tail (192 blocks), envelope and glide fixed-tick constants,
MIDI clock measurement and timing queues, USB audio resampler and
metronome integration, UI display/console timing, old startup/engine
menus and boot storage. Some are already expressed in FS, others assume
44.1 kHz or 32-frame hardware blocks. Do not treat this compile audit as
a complete hardware or sound-quality validation. Existing source for
unreachable legacy engines remains and linked symbols will reveal what
must be removed for a later dedicated UI. No sequencing or drum engine
yet.

Native compile-only reproduction (fresh disposable checkout with
JieLi toolchain installed and JIELI_TOOLCHAIN set):

```sh
python3 tools/studio_native_probe.py
python3 tools/build_studio_native.py
```

The build calls only the inherited application generator/compiler/linker
and checks, including MMIO, RAM and pool headroom, call reach and XIP slot.
No installable image is distributed; CI uploads logs and symbol inventory.

## Procedural percussion prototype

Independent 22,050 Hz fixed-point kit with eight one-shot voice slots,
no sample ROM and no heap. Nine sound families: kick, snare, clap, tom,
closed/open hats, crash, ride and miscellaneous percussion. Incoming
notes use a small GM-compatible drum map; hats choke with a short decay,
and overload replaces the quietest envelope. The standalone host test
checks each voice's tail, audible energy, choke behavior, eight concurrent
hits and repeated-hit stress under undefined-behavior sanitizer. Standalone test passed: 332 bytes kit state, 40 bytes per standalone voice.
The integrated adapter now uses track 6 and the existing voice_t state
words instead of a second kit allocator. Reserved ID 14 is used only in
these disposable STUDIO checkouts; no legacy preset compatibility.
The new drum descriptor uses the common weighted governor, one-shot
note behavior, fade/panic and mix path. Drum voice weight stays at the
conservative ANALOG reference cost until target timing is available.
Native startup is five ANALOG tracks plus DRUM; the engine selection
handler enforces the track roles. This remains a compile-only inherited
UI, not the final sequencer interface. The combined test refreshes
20+4 and 24+8 simultaneous voices and verifies shared budget reduction,
panic, tail cleanup and hat choke. Sounds are initial approximations,
not 808/909 replicas; timbre, relative levels and target performance
require hardware tests. Effects are off in the combined benchmark.
The 32-slot count is a ceiling, not a real-time guarantee.

## Sequencer specification and storage audit

See [SEQUENCER.md](SEQUENCER.md) for the agreed MOTIF/SONG-only
workflow, six-track grid, note editor, audition, recording/backing and
library management. No CC automation, repeat modifiers or per-occurrence
transpose/velocity. The Q-80 manual was checked for reference playback
and no-overlap semantics. See [STORAGE.md](STORAGE.md) for flash geometry,
adaptive note encoding, four-byte references and conservative dual-bank
capacity estimates. `python3 studio/storage_probe.py` exercises a host
reference model. This is not a final database format or flash writer.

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
python3 tools/gen_studio_waves.py build/studio22/studio_waves.h
cc -O2 -w -std=gnu99 -DFELUCCA_NO_SEQUENCER=1 -DMASHINA_WEIGHTED_POLY=1 \
  -Ibuild/studio22 -Ibuild/gen -Ifirmware/src tests/studio_analog_probe.c -lm -o build/studio22_probe
for n in 24 32; do
  build/studio22_probe lean "$n"
  build/studio22_probe table "$n"
  build/studio22_probe cache "$n"
  build/studio22_probe cache "$n" serial
  for mode in lean cache fastfilter; do
    build/studio22_probe "$mode" "$n" lowres
  done
done
```

The host fixture explicitly raises the synthetic admission budget and uses
the inherited simulated second core (serial execution). It checks sustained
note counts, audible output, no steals during the sustained test, and note-off
cleanup; prints host timing per 44.1 kHz output frame for comparison, not FM1 timing. The output-rate test checks pitch-table calibration and interpolation continuity across block boundaries. Neither the host
test nor allocated voice slots demonstrate real-time capacity. Next stages:
audit rate-dependent timing and establish a native build; dual-core scheduling and independent drum renderer;
target compile/link report and read-only hardware timing build with normal
governor protections and real deadline measurements; then sequencing.
