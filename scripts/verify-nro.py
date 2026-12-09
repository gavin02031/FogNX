#!/usr/bin/env python3
"""Validate the NRO header and segment ranges, not runtime compatibility."""
import pathlib
import struct
import sys

def verify(data):
    if len(data) < 0x80 or data[0x10:0x14] != b"NRO0":
        raise ValueError("missing NRO0 header")
    size, = struct.unpack_from("<I", data, 0x18)
    if not 0x80 <= size <= len(data):
        raise ValueError("invalid declared NRO size")
    last = 0
    for offset in (0x20, 0x28, 0x30):
        start, length = struct.unpack_from("<II", data, offset)
        if offset == 0x20 and (start != 0 or length < 0x80):
            raise ValueError("text segment must contain the NRO header")
        if start < last or start + length > size:
            raise ValueError("invalid or overlapping segment")
        last = start + length
    return size

if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("usage: verify-nro.py FILE [FILE ...]")
    for name in sys.argv[1:]:
        p = pathlib.Path(name)
        print(f"{p}: NRO0 header valid, declared size={verify(p.read_bytes())}")
