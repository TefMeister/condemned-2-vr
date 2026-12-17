#!/usr/bin/env python3
"""Read / rebuild a decompressed Condemned 2 (Xbox 360, LithTech Jupiter EX) level bundle (*.bndl).

Layout (measured 2026-12-17 on a decompressed worlds\\sp\\mission_01\\m01_0000.bndl; big-endian):
  0x00 magic "LDNB" ("BNDL" byte-swapped), u32 version (3), u32 names_size, u32 0, u32 0, u32 count
  0x18 names: names_size bytes of NUL-terminated resource paths
  then `count` resources, each: u32 name_offset (into names), u32 size, size bytes of data, NO padding
  (all 810 entries of m01_0000 end exactly at the end of the file).
  Data begins with the resource's own magic, e.g. "HSEM" (MESH) for .mesh/.wldmsh, u32 3 for .tex.

Usage:  bndl.py list <file.bndl> [regex]
        bndl.py get  <file.bndl> <regex> <outdir>       write matching resources as separate files
        bndl.py roundtrip <file.bndl> <out.bndl>        parse and write back; reports byte-identity
        bndl.py swap <file.bndl> <resource path> <new data file> <out.bndl>   replace one resource
Works on the user's own extracted files in a scratch folder; no game content in this file.
"""
import os, re, struct, sys


def parse(d):
    if d[:4] != b'LDNB':
        raise SystemExit(f'not a bundle: {d[:4]!r}')
    ver, ns, z1, z2, cnt = struct.unpack('>5I', d[4:24])
    names = d[24:24 + ns]
    o = 24 + ns
    res = []
    broken = None
    for i in range(cnt):
        noff, sz = struct.unpack('>II', d[o:o + 8])
        if noff >= ns or o + 8 + sz > len(d):
            broken = f'entry {i} at {o:#x} unreadable (noff {noff:#x} size {sz:#x}): damaged decompression?'
            break
        nm = names[noff:names.index(b'\0', noff)].decode('latin1')
        res.append(dict(name=nm, noff=noff, off=o + 8, size=sz))
        o = o + 8 + sz
    return dict(ver=ver, z=(z1, z2), names=names, res=res, end=o, total=len(d), broken=broken)


def build(h, datas):
    out = bytearray(b'LDNB' + struct.pack('>5I', h['ver'], len(h['names']), h['z'][0], h['z'][1], len(h['res'])))
    out += h['names']
    for r, data in zip(h['res'], datas):
        out += struct.pack('>II', r['noff'], len(data)) + data
    return bytes(out)


def main():
    if len(sys.argv) < 3:
        print(__doc__); return
    cmd, path = sys.argv[1], sys.argv[2]
    d = open(path, 'rb').read()
    h = parse(d)
    if cmd == 'list':
        rx = re.compile(sys.argv[3], re.I) if len(sys.argv) > 3 else None
        print(f"# version {h['ver']} resources {len(h['res'])} parsed_to {h['end']:#x} of {h['total']:#x}")
        if h['broken']:
            print('#', h['broken'])
        for r in h['res']:
            if rx and not rx.search(r['name']):
                continue
            print(f"{r['size']:>10} {r['off']:#010x} {d[r['off']:r['off'] + 4].hex()} {r['name']}")
    elif cmd == 'get':
        rx = re.compile(sys.argv[3], re.I); outdir = sys.argv[4]
        for r in h['res']:
            if rx.search(r['name']):
                dst = os.path.join(outdir, *r['name'].split('\\'))
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                open(dst, 'wb').write(d[r['off']:r['off'] + r['size']])
                print('wrote', dst)
    elif cmd == 'roundtrip':
        out = build(h, [d[r['off']:r['off'] + r['size']] for r in h['res']])
        open(sys.argv[3], 'wb').write(out)
        print('identical' if out == d else f'DIFFERENT (in {len(d)} out {len(out)})')
    elif cmd == 'swap':
        target, newf, outp = sys.argv[3], sys.argv[4], sys.argv[5]
        new = open(newf, 'rb').read()
        datas, hit = [], 0
        for r in h['res']:
            if r['name'].lower() == target.lower():
                datas.append(new); hit += 1
            else:
                datas.append(d[r['off']:r['off'] + r['size']])
        if not hit:
            raise SystemExit('resource not found')
        open(outp, 'wb').write(build(h, datas))
        print('swapped', hit)


if __name__ == '__main__':
    main()
