# Building MASHINA SYNTH

**Emulator and compile-only native audits, not a hardware release.** Do not run inherited packaging commands to create or flash a SYNTH installer.

## Browser build

Use Linux, Python 3 with Pillow/fonttools, a C compiler, Node.js and Emscripten 3.1.64. In a fresh disposable checkout:

```sh
python3 -m pip install Pillow fonttools
python3 -c 'from tools.build import generate; generate()'
sh tools/fetch_ble_experiment.sh
python3 tools/synth_engine_removal_probe.py --sever
python3 tools/synth_bridge_probe.py --web
MASHINA_EMU_BLE=1 EMU_VERSION="SYNTH-$(git rev-parse --short=7 HEAD)" sh web/emu/build.sh
node web/emu/synth_probe_test.mjs
python3 -m http.server 8765 --directory build/emu
```

Open http://localhost:8765. Code-generation scripts modify the disposable source tree; run from a clean checkout. Do not commit generated bridge changes as a substitute for the source scripts.

## CI

The SYNTH emulator compile workflow generates assets, runs native host tests and WASM regression and uploads a standalone preview. The publish workflow retrieves the exact passing artifact, runs Chromium playback, sample import/export, collection restoration, reload and mobile layout checks, then deploys GitHub Pages. Native audit uses the pinned JieLi AC79 toolchain/SDK, with writes disabled and a mandatory 32 KiB app reserve. Compact recovery workflow models interrupted NOR writes and mixed-depth DSP.

See [.github/workflows](.github/workflows) for exact pinned prerequisites and commands. The current CI result is a read-only compile audit, not an installable hardware package. See [installation policy](docs/SYNTH_INSTALL_POLICY.md).
