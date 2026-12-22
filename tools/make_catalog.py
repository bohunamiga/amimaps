#!/usr/bin/env python3
"""Builds an AmigaOS locale catalog (IFF FORM CTLG) from catalogs/<language>.txt.

    tools/make_catalog.py polski out/AmiMaps.catalog

Ids come from the order of X(...) entries in src/amiga/strings.h. Every id must be translated,
and the printf conversions must match the English text, or the build stops.
"""
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CODEPAGES = {'polski': ('iso-8859-2', 4)}   # name -> (encoding, IANA MIBenum)


def english():
    text = open(os.path.join(ROOT, 'src/amiga/strings.h'), encoding='utf-8').read()
    return re.findall(r'X\((MSG_\w+), "((?:[^"\\]|\\.)*)"\)', text)


def conversions(s):
    return re.findall(r'%[-0-9.]*[a-z]', s)


def chunk(tag, data):
    out = tag + struct.pack('>I', len(data)) + data
    return out + (b'\0' if len(data) & 1 else b'')


def main():
    lang, out = sys.argv[1], sys.argv[2]
    enc, mib = CODEPAGES[lang]
    tr = {}
    for line in open(os.path.join(ROOT, 'catalogs', lang + '.txt'), encoding='utf-8'):
        line = line.rstrip('\n')
        if not line or line.startswith('#'):
            continue
        key, _, val = line.partition('=')
        tr[key] = val.replace('\\n', '\n')
    ids = english()
    strs = b''
    for n, (key, en) in enumerate(ids):
        if key not in tr:
            sys.exit('missing translation: ' + key)
        en = en.encode().decode('unicode_escape')
        if conversions(en) != conversions(tr[key]):
            sys.exit('format mismatch in ' + key)
        s = tr[key].encode(enc) + b'\0'
        strs += struct.pack('>II', n, len(s)) + s + b'\0' * (-len(s) & 3)
    extra = set(tr) - {k for k, _ in ids}
    if extra:
        sys.exit('unknown ids: ' + ', '.join(sorted(extra)))
    body = b'CTLG'
    body += chunk(b'FVER', b'$VER: AmiMaps.catalog 2.0 (22.12.2026)\0')
    body += chunk(b'LANG', lang.encode() + b'\0')
    body += chunk(b'CSET', struct.pack('>I', mib) + b'\0' * 28)
    body += chunk(b'STRS', strs)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, 'wb') as f:
        f.write(b'FORM' + struct.pack('>I', len(body)) + body)
    print('%s: %d strings' % (out, len(ids)))


main()
