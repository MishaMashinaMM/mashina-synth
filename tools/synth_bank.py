#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build universal sparse MSU2 banks (64 slots) from mono WAV files; convert to PCM16.
Supported rates: 8000 through 44100 Hz; root MIDI 60. No resampling."""
import argparse
import math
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
        if not 8000 <= hz <= 44100 or not raw or len(raw) % 2:
            raise ValueError("Requires mono PCM16 at 8000–44100 Hz")
        n = len(raw) // 2
        if not (0 <= lo < hi <= n or lo == hi == 0):
            raise ValueError("Invalid loop")
        index.extend(struct.pack("<IIII", (k-1) | hz << 8, n, lo, hi))
        payload.extend(raw)
    body = index + payload
    return struct.pack("<4sIII", b"MSU2", 16 + len(body), zlib.crc32(body), len(slots)) + body

def read_wav(path):
    # Decode uncompressed mono integer PCM or IEEE floating-point RIFF WAV.
    # Read and convert offline; preserve sample rate and frame count exactly.
    blob=Path(path).read_bytes()
    if len(blob)<12 or blob[:4]!=b"RIFF" or blob[8:12]!=b"WAVE":
        raise ValueError(f"{path}: expected RIFF WAV")
    end=8+struct.unpack_from("<I",blob,4)[0]
    if end!=len(blob):
        raise ValueError(f"{path}: invalid RIFF length")
    pos=12
    fmt=raw=None
    while pos+8<=end:
        tag,n=struct.unpack_from("<4sI",blob,pos)
        pos+=8
        if n>end-pos:
            raise ValueError(f"{path}: truncated chunk")
        if tag==b"fmt ":
            if fmt is not None: raise ValueError("Duplicate fmt chunk")
            fmt=blob[pos:pos+n]
        elif tag==b"data":
            if raw is not None: raise ValueError("Duplicate data chunk")
            raw=memoryview(blob)[pos:pos+n]
        pos+=n+(n&1)
    if pos!=end or fmt is None or len(fmt)<16 or raw is None or not raw:
        raise ValueError(f"{path}: missing or malformed WAV chunks")
    code,channels,hz,byte_rate,align,bits=struct.unpack_from("<HHIIHH",fmt)
    if code==0xfffe:
        if len(fmt)<40 or struct.unpack_from("<H",fmt,16)[0]<22:
            raise ValueError("Invalid extensible WAV format")
        valid=struct.unpack_from("<H",fmt,18)[0]
        guid=fmt[24:40]
        if guid[4:]!=bytes.fromhex("00001000800000aa00389b71") or not 0<valid<=bits:
            raise ValueError("Unsupported extensible WAV subtype")
        code=struct.unpack_from("<I",guid)[0]
    if channels!=1 or not 8000<=hz<=44100:
        raise ValueError(f"{path}: requires mono WAV, 8000–44100 Hz")
    if not ((code==1 and bits in (8,16,24,32)) or (code==3 and bits in (32,64))):
        raise ValueError(f"{path}: requires uncompressed integer or float WAV")
    width=bits//8
    if align!=width or byte_rate!=hz*width or len(raw)%width:
        raise ValueError(f"{path}: invalid PCM frame layout")
    if code==1 and bits==16:
        return bytes(raw),hz
    out=bytearray(len(raw)//width*2)
    if code==1:
        for i in range(len(out)//2):
            n=int.from_bytes(raw[i*width:(i+1)*width],"little",signed=bits!=8)
            n=(n-128)<<8 if bits==8 else n>>(bits-16)
            struct.pack_into("<h",out,i*2,n)
    else:
        for i,(n,) in enumerate(struct.iter_unpack("<f" if bits==32 else "<d",raw)):
            if not math.isfinite(n):
                raise ValueError(f"{path}: nonfinite floating-point sample")
            struct.pack_into("<h",out,i*2,max(-32768,min(32767,round(n*32768))))
    return bytes(out),hz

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
