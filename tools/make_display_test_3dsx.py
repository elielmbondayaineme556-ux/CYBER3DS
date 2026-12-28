#!/usr/bin/env python3
"""Generate a synthetic CYBER3DS 3DSX display test (not a real 3DS service)."""
import argparse
import struct
from pathlib import Path


def build():
    base = 0x00100000  # native prototype code base
    # A32: load name and payload pointers, size, dispatch twice, exit.
    words = [
        0xE59F0018,  # ldr r0, [pc, #24] -> literal at 32
        0xE59F1018,  # ldr r1, [pc, #24] -> literal at 36
        0xE3A02018,  # mov r2, #24
        0xEF00002A,  # synthetic service
        0xE59F1010,  # ldr r1, [pc, #16] -> literal at 40
        0xEF00002A,
        0xEF000003,  # prototype exit
        0xE1A00000,  # padding
        base + 44, base + 56, base + 80,
    ]
    code = bytearray(struct.pack("<11I", *words))
    code.extend(b"disp:sim\0")
    code.extend(b"\0" * (56 - len(code)))
    # screen, x, y, width, height, RGBA
    code.extend(struct.pack("<6I", 0, 20, 20, 160, 80, 0x39A8FFFF))
    code.extend(struct.pack("<6I", 1, 30, 30, 120, 70, 0x36B888FF))
    header = struct.pack("<4sHH6I", b"3DSX", 32, 8, 0, 0, len(code), 0, 0, 0)
    return header + bytes(24) + code  # three empty relocation headers


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_bytes(build())
