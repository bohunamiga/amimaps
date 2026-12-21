#!/usr/bin/env python3
"""Writes icons/AmiMaps.info: a classic 4-colour Workbench tool icon (works on every OS 3.x).

Colours are Workbench pens 0-3: 0 grey (background), 1 black, 2 white, 3 blue.
Usage: tools/make_icon.py [output]                       tool icon (the program itself)
       tools/make_icon.py --project TOOL output [TOOLTYPE...]  project icon started by TOOL
Put "--at X Y" first to store a desktop position (Directory Opus hides icons without one).
"""
import struct
import sys

ART = """
................................................
....111111111111111111111111111111111111111.....
....122222222222222222322222222222222222221.....
....122222222222222223222222222222222222221.....
....122222222222222223222222222111222222221.....
....122222211111222223222222221333122222221.....
....122222222222222232222222213333312222221.....
....122222222222222232222222213313312222221.....
....122222222222222322222222213333312222221.....
....122222211111111322222222221333122222221.....
....122222222222223222222222222131222222221.....
....122222222222232222222222222131222222221.....
....122222222222322222222222222212222222221.....
....122222222223222222221111111111111222221.....
....122222222232222222222222222222222222221.....
....122222222232222222222222222222222222221.....
....122111111132222222222222222222222222221.....
....122222222232222222222222222111111222221.....
....122222222223222222222222222222222222221.....
....122222222222322222222222222222222222221.....
....122222222222232222222222222222222222221.....
....122222222222223322222222222222222222221.....
....122222222222222233222222222222222222221.....
....111111111111111111111111111111111111111.....
................................................
""".strip().splitlines()


def planes(rows, depth=2):
    w = len(rows[0])
    words = (w + 15) // 16
    out = b""
    for plane in range(depth):
        for row in rows:
            bits = [((int(c) if c != "." else 0) >> plane) & 1 for c in row] + [0] * (words * 16 - w)
            for i in range(0, len(bits), 8):
                out += bytes([int("".join(map(str, bits[i:i + 8])), 2)])
    return out


def string(text):
    data = text.encode("latin-1") + b"\0"
    return struct.pack(">I", len(data)) + data


def icon(rows, tool=None, tooltypes=(), pos=None):
    w, h = len(rows[0]), len(rows)
    gadget = struct.pack(">IhhHHHHHIIIIIHI",
                         0, 0, 0, w, h,
                         0x0005,        # GFLG_GADGIMAGE | GFLG_GADGHBOX... complement highlight
                         0x0003,        # RELVERIFY | GADGIMMEDIATE
                         0x0001,        # BOOLGADGET
                         1, 0, 0, 0, 0,  # GadgetRender present, no select image
                         0,
                         1)             # UserData: icon revision 1 (OS 2+)
    head = struct.pack(">HH", 0xE310, 1) + gadget
    head += struct.pack(">BBIIiiIII",
                        4 if tool else 3, 0,      # WBPROJECT / WBTOOL
                        1 if tool else 0, 1 if tooltypes else 0,
                        *(pos or (-0x80000000, -0x80000000)),  # NO_ICON_POSITION unless given
                        0, 0,
                        65536)          # stack
    image = struct.pack(">hhhhhIBBI", 0, 0, w, h, 2, 1, 3, 0, 0)
    data = head + image + planes(rows)
    if tool:
        data += string(tool)
    if tooltypes:
        data += struct.pack(">I", (len(tooltypes) + 1) * 4) + b"".join(string(t) for t in tooltypes)
    return data


if __name__ == "__main__":
    args, pos = sys.argv[1:], None
    if len(args) > 2 and args[0] == "--at":
        pos, args = (int(args[1]), int(args[2])), args[3:]
    if len(args) > 2 and args[0] == "--project":
        out, data = args[2], icon(ART, args[1], args[3:], pos)
    else:
        out = args[0] if args else "icons/AmiMaps.info"
        data = icon(ART, pos=pos)
    with open(out, "wb") as f:
        f.write(data)
    print(f"{out}: {len(data)} bytes")
