#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build universal sparse MSU1 banks (64 slots) from mono PCM16 WAV files.
Supported rates: 44100, 22050, 11025 Hz; root MIDI 60. No resampling."""
import argparse
import struct
import wave
import zlib
from pathlib import Path

HEADER = 144

def pack_legacy(slots, frozen=False):
    count = 4 if frozen else 8
    header = 16 + 16 * count
    if not slots or any(not 1 <= k <= count for k in slots):
        raise ValueError(f"Specify at least one slot in range 1..{count}")
    index = bytearray(16 * count)
    payload = bytearray()
    for i in range(1,count+1):
        if i not in slots:
            continue
        raw,lo,hi = slots[i]
        if not raw or len(raw)%2:
            raise ValueError("PCM payload must be nonempty and even-sized")
        n=len(raw)//2
        if not (0<=lo<hi<=n or lo==hi==0):
            raise ValueError(f"Invalid loop in slot {i}")
        struct.pack_into("<IIII",index,(i-1)*16,header+len(payload),n,lo,hi)
        payload.extend(raw)
    body=index+payload
    return struct.pack("<4sIII",b"MFB1" if frozen else b"MSB1",16+len(body),zlib.crc32(body),0)+body

def pack(slots):
    if not slots or any(not 1 <= k <= 64 for k in slots):
        raise ValueError("Specify at least one slot in range 1..64")
    index = bytearray()
    payload = bytearray()
    for k, (raw, lo, hi, hz) in sorted(slots.items()):
        if hz not in (44100, 22050, 11025) or not raw or len(raw) % 2:
            raise ValueError("Requires mono PCM16 at 44100, 22050 or 11025 Hz")
        n = len(raw) // 2
        if not (0 <= lo < hi <= n or lo == hi == 0):
            raise ValueError("Invalid loop")
        shift = (44100, 22050, 11025).index(hz)
        index.extend(struct.pack("<IIII", (k-1) | shift << 8, n, lo, hi))
        payload.extend(raw)
    body = index + payload
    return struct.pack("<4sIII", b"MSU1", 16 + len(body), zlib.crc32(body), len(slots)) + body

def read_wav(path):
    with wave.open(str(path),"rb") as w:
        if (w.getnchannels(),w.getsampwidth(),w.getcomptype())!=(1,2,"NONE") or w.getframerate() not in (44100,22050,11025):
            raise ValueError(f"{path}: requires mono PCM16 44100, 22050 or 11025 Hz")
        raw=w.readframes(w.getnframes())
        if len(raw)!=w.getnframes()*2:
            raise ValueError(f"{path}: truncated PCM")
        return raw,w.getframerate()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("output",type=Path)
    p.add_argument("--slot",action="append",required=True,metavar="N=FILE")
    p.add_argument("--loop",action="append",default=[],metavar="N:START:END")
    a=p.parse_args()
    try:
        wavs={}
        loops={}
        for spec in a.slot:
            k,path=spec.split("=",1); k=int(k)
            if k in wavs or not 1<=k<=64: raise ValueError("Duplicate or invalid slot")
            wavs[k]=read_wav(Path(path))
        for spec in a.loop:
            k,lo,hi=map(int,spec.split(":"))
            if k not in wavs or k in loops: raise ValueError("Loop must reference a unique loaded slot")
            loops[k]=(lo,hi)
        bank=pack({k:(raw,*loops.get(k,(0,0)),hz) for k,(raw,hz) in wavs.items()})
    except (ValueError,OSError,wave.Error,struct.error) as exc:
        p.error(str(exc))
    a.output.write_bytes(bank)
    print(f"{len(wavs)} slots, {len(bank)} bytes -> {a.output}")

if __name__=="__main__":
    main()
