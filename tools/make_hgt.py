#!/usr/bin/env python3
"""Writes a synthetic SRTM3 tile (1201 x 1201 big-endian int16) with smooth hills, for manual tests.

    tools/make_hgt.py N52E021 out.hgt
"""
import math
import struct
import sys

name, out = sys.argv[1], sys.argv[2]
lat0 = int(name[1:3]) * (1 if name[0] == 'N' else -1)
lon0 = int(name[4:7]) * (1 if name[3] == 'E' else -1)
S = 1201
with open(out, 'wb') as f:
    for r in range(S):
        lat = lat0 + 1 - r / (S - 1)
        row = []
        for c in range(S):
            lon = lon0 + c / (S - 1)
            h = 100 + 40 * math.sin(lat * 120) * math.cos(lon * 90) + 15 * math.sin(lon * 400)
            row.append(int(round(h)))
        f.write(struct.pack('>%dh' % S, *row))
