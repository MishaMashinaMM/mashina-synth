#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Active SYNTH native model tests. Full browser and recovery tests run in CI.
cd "$(dirname "$0")/.."
set -eu
for t in pcm engine pool freeze table four stream space grain vertical env filter pair cost pcm_edit local_keys catalog rate render_page directory nor_store project_store control_pages; do
  cc -std=c11 -O2 -Wall -Wextra -Werror -Wno-missing-field-initializers -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie synth/pcm.c synth/engine.c synth/pool.c synth/freeze.c synth/freeze_slots.c synth/freeze_stream.c synth/space.c synth/grain_page.c synth/env_page.c synth/filter_page.c synth/pair_page.c synth/pcm_page.c synth/bank.c synth/catalog.c synth/render_page.c synth/directory.c synth/nor_store.c synth/project_store.c synth/control_pages.c synth/test_$t.c -o /tmp/test-$t
  /tmp/test-$t
done

