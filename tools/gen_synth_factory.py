#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Generate exact signed PCM8 for browser factory slots S01 and S02."""
import hashlib
import io
import lzma
from pathlib import Path
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
SOURCES = (
    ("bass", "d614a210a63685a7f68377572c40f298072e04590fb1d3fd7c7e4e37806783b0"),
    ("lead", "d37757064cd5a3efe70f4e37c961c59d6e1823fd05b31f7d84db73a32d7cb733"),
)

def generate(out):
    lines = ["/* Generated from supplied lossless WAV assets; do not edit. */"]
    for name, digest in SOURCES:
        raw = lzma.decompress((ROOT / "factory/synth" / (name + ".wav.xz")).read_bytes())
        if hashlib.sha256(raw).hexdigest() != digest:
            raise ValueError("Original WAV digest mismatch: " + name)
        with wave.open(io.BytesIO(raw), "rb") as w:
            assert (w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()) == (1, 1, 11025, 11036)
            pcm = bytes(x ^ 128 for x in w.readframes(w.getnframes()))
        lines.append("static const uint8_t ms_factory_" + name + "[] = {")
        for p in range(0, len(pcm), 24):
            lines.append("    " + ",".join(map(str, pcm[p:p+24])) + ",")
        lines.append("};")
        print(f"Factory {name.upper()}: {len(pcm)} PCM8 bytes at 11025 Hz, source SHA-256 verified")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(lines) + "\n")

if __name__ == "__main__":
    generate(Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build/gen/synth_factory_pcm.h")
