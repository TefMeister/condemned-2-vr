#!/usr/bin/env python3
"""List / extract the LithTech Jupiter EX archives of Condemned 2 (Xbox 360, *.Arch02).

Format (read 2026-12-17 from the headers on disk and the public QuickBMS script condemned2.bms 0.2.1a,
psxrestore/QuickBMS-For-Recomps): the PC "LTAR" archive (.Arch00, FEAR) written big-endian, so the
magic reads "RATL".
  header 0x30 bytes: magic, version(3), names_size, dir_count, file_count, 3 x u32, 16-byte hash
  names: names_size bytes at 0x30 (offsets below are relative to 0x30)
  files: file_count x 32 bytes: name_off u32, data_off u64, zsize u64, size u64, compression u32
         (big-endian; compression 9 seen on packed files, 0 on stored)
  dirs:  dir_count  x 16 bytes: name_off, first_subdir, next_sibling, file_count  (files listed in dir order)
  compressed data: chunks of [u32 zsize][data], zsize & 0xF0000000 = stored; else XMemCompress (LZX)
  chunk, 0x10000 bytes out each, 4-byte aligned. Decompressing needs an XMem/LZX decoder (QuickBMS
  "xmemdecompress"); this tool only extracts STORED files itself and lists the rest.

Usage:  arch02.py list <archive> [regex]      one line per file: size zsize stored/packed offset path
        arch02.py get  <archive> <regex> <outdir>   copy out stored files matching regex
        arch02.py raw  <archive> <regex> <outdir>   copy out the PACKED bytes (+ '.size' with the
                   unpacked size) for unlzx.exe (staging: unlzx.c linked with libmspack lzxd.c)
No game content is kept in this file.
"""
import os, re, struct, sys


def read_toc(path):
    with open(path, 'rb') as f:
        h = f.read(0x30)
        magic = h[:4]
        if magic not in (b'RATL', b'LTAR'):
            raise SystemExit(f"not an LTAR/RATL archive: {magic!r}")
        e = '>' if magic == b'RATL' else '<'
        ver, names_size, ndirs, nfiles = struct.unpack(e + '4I', h[4:20])
        names = f.read(names_size)
        files = [struct.unpack(e + 'I3QI', f.read(32)) for _ in range(nfiles)]
        dirs = [struct.unpack(e + '4I', f.read(16)) for _ in range(ndirs)]
        total = os.path.getsize(path)

    def name(o):
        z = names.find(b'\0', o)
        return names[o:z].decode('latin1')

    out = []
    fi = 0
    for (noff, _sub, _nxt, nsub) in dirs:
        d = name(noff)
        for _ in range(nsub):
            n_off, off, zsize, size, comp = files[fi]
            fi += 1
            full = (d + '\\' if d else '') + name(n_off)
            bad = zsize >= total or off > total
            out.append(dict(path=full, off=off, zsize=zsize, size=size, stored=(zsize == size), comp=comp, bad=bad))
    return dict(version=ver, ndirs=ndirs, nfiles=nfiles, files=out)


def main():
    if len(sys.argv) < 3:
        print(__doc__); return
    cmd, arc = sys.argv[1], sys.argv[2]
    toc = read_toc(arc)
    rx = re.compile(sys.argv[3], re.I) if len(sys.argv) > 3 else None
    if cmd == 'list':
        print(f"# version {toc['version']} dirs {toc['ndirs']} files {toc['nfiles']}")
        for e in toc['files']:
            if rx and not rx.search(e['path']):
                continue
            kind = 'BAD' if e['bad'] else ('stored' if e['stored'] else 'packed')
            print(f"{e['size']:>11} {e['zsize']:>11} {kind:6} {e['off']:#012x} {e['path']}")
    elif cmd == 'raw':
        outdir = sys.argv[4]
        with open(arc, 'rb') as f:
            for e in toc['files']:
                if not rx.search(e['path']) or e['bad']:
                    continue
                dst = os.path.join(outdir, e['path'].replace('\\', '__') + '.raw')
                os.makedirs(outdir, exist_ok=True)
                f.seek(e['off'])
                with open(dst, 'wb') as o:
                    o.write(f.read(e['zsize']))
                print(e['size'], dst)
    elif cmd == 'get':
        outdir = sys.argv[4]
        with open(arc, 'rb') as f:
            for e in toc['files']:
                if not rx.search(e['path']) or e['bad']:
                    continue
                if not e['stored']:
                    print('packed (needs xmem decoder), skipped:', e['path']); continue
                dst = os.path.join(outdir, *e['path'].split('\\'))
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                f.seek(e['off'])
                with open(dst, 'wb') as o:
                    o.write(f.read(e['size']))
                print('wrote', dst)


if __name__ == '__main__':
    main()
