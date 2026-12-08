# MASHINA SYNTH

Experimental sample-based synthesis firmware for the M-VAVE FM1. Under development; no installable release yet.

Derived from [MASHINA FM1 Performance Firmware](https://github.com/MishaMashinaMM/mashina-fm1-fw) at commit `c3c31aec99da9eb2edd9c1bbfed41b7bfa7eabf1`, itself based on JIANT by Juan Ignacio Antonucci and Felucca by Hügelton Instruments and contributors. GPL-3.0-only; upstream credits and license files are retained during the foundation import.

The goal is one configurable synthesis engine, eight replaceable source sample slots, deep modulation and reversible freeze for live performance. It is not an X5D clone.

See [architecture and initial milestones](docs/SYNTH_ARCHITECTURE.md). The standalone C prototype in `synth/` is not yet connected to the firmware audio path. No inherited MASHINA binary should be installed as MASHINA SYNTH.

[Development CI](https://github.com/MishaMashinaMM/mashina-synth/actions) imports the pinned foundation and runs native DSP tests and a baseline flash/RAM measurement. The original MASHINA repository remains unchanged.

Current architecture: four independent synthesis tracks, eight shared source slots and four generated sample caches. Target 24-note frozen polyphony (six per track); hardware performance not yet verified. See [four-track performance architecture](docs/FOUR_TRACK_PERFORMANCE.md).
