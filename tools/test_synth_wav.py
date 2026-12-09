#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
import struct
import tempfile
from pathlib import Path
from synth_bank import read_wav, pack

def riff(code,bits,raw,hz=16000,channels=1,extra=b""):
    align=bits//8*channels
    fmt=struct.pack("<HHIIHH",code,channels,hz,hz*align,align,bits)+extra
    def chunk(tag,data):
        return tag+struct.pack("<I",len(data))+data+(b"\0" if len(data)&1 else b"")
    body=b"WAVE"+chunk(b"fmt ",fmt)+chunk(b"JUNK",b"abc")+chunk(b"data",raw)
    return b"RIFF"+struct.pack("<I",len(body))+body

with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"test.wav"
    for code,bits,raw in (
        (1,8,bytes([0,128,255])),
        (1,16,struct.pack("<hhh",-32768,0,32767)),
        (1,24,bytes.fromhex("000080000000ffff7f")),
        (1,32,struct.pack("<iii",-2147483648,0,2147483647)),
        (3,32,struct.pack("<fff",-1,0,1)),
        (3,64,struct.pack("<ddd",-1,0,1)),
    ):
        p.write_bytes(riff(code,bits,raw,12345))
        pcm,hz=read_wav(p)
        assert hz==12345
        assert struct.unpack("<hhh",pcm)==(-32768,0,32512 if bits==8 else 32767)
        assert pack({64:(pcm,0,0,hz)})[:4]==b"MSU2"
    ext=struct.pack("<HHI",22,24,4)+bytes.fromhex("0100000000001000800000aa00389b71")
    p.write_bytes(riff(0xfffe,24,bytes.fromhex("000080000000ffff7f"),extra=ext))
    assert struct.unpack("<hhh",read_wav(p)[0])==(-32768,0,32767)
    for data in (riff(1,16,b"\0\0",7999),riff(1,16,b"\0\0",44101),
                 riff(1,16,b"\0\0\0\0",channels=2),riff(3,32,struct.pack("<f",float("nan")))):
        p.write_bytes(data)
        try: read_wav(p)
        except ValueError: pass
        else: raise AssertionError("invalid WAV accepted")
print("Mono WAV conversion: integer PCM 8/16/24/32, float 32/64, extensible PCM and validation passed")
