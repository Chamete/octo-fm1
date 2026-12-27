"""The projects as app/project.c keeps them, read from its 34 sectors. Nothing here writes to an FM-1.
projects.py IMAGE: lists those of a whole flash image."""
import struct, sys, zlib
AT = [0xD6, 0xDE, *range(0xD5, 0xC7, -1), *range(0xA9, 0x9F, -1), *range(0x9D, 0x97, -1), 0xDB, 0xDA]
CLIPS, SONG = 16 * 3776, 136
def head(d):                             # a whole sector's header, or None
    if d[:4] != b"OPRJ" or len(d) < 4096 or zlib.crc32(d[:60]) != struct.unpack_from("<I", d, 60)[0]: return None
    seq, i, part, parts, form, n = struct.unpack_from("<IBBBBH", d, 4)
    if form != 1 or not i or n > 3584 or zlib.crc32(d[256:256 + n]) != struct.unpack_from("<I", d, 28)[0]: return None
    return dict(seq=seq, id=i, part=part, parts=parts, name=d[16:24].split(b"\0")[0].decode(), data=d[256:256 + n])
def unpack(z, size, k=0):
    o = bytearray()
    while len(o) < size:
        c = z[k]; k += 1
        if c < 128: o += z[k:k + c + 1]; k += c + 1; continue
        m = (c & 127) + 4
        if m == 131:
            while True:
                m += z[k]; k += 1
                if z[k - 1] != 255: break
        at = z[k] | z[k + 1] << 8; k += 2
        assert 0 < at <= len(o)
        for _ in range(m): o.append(o[-at])
    assert len(o) == size
    return bytes(o), k
def projects(sectors):                   # {id: the newest whole save: name, seq, parts, clips [16], song}
    g = {}
    for h in filter(None, map(head, sectors)): g.setdefault((h["id"], h["seq"], h["parts"]), {})[h["part"]] = h
    r = {}
    for (i, seq, parts), p in sorted(g.items(), key=lambda x: x[0][1]):
        if sorted(p) != list(range(parts)): continue
        z = b"".join(p[k]["data"] for k in range(parts)); c, k = unpack(z, CLIPS); s, k = unpack(z, SONG, k)
        assert k == len(z)
        r[i] = dict(name=p[0]["name"], seq=seq, parts=parts, clips=[c[n * 3776:][:3776] for n in range(16)], song=s)
    return r
def text(p, now=0): return ", ".join(f"{x['name']}{' (open)' if i == now else ''}: {sum(c[16] == 0 for c in x['clips'])} clips, {x['parts']} sector(s)" for i, x in sorted(p.items())) or "none"
if __name__ == "__main__":
    d = open(sys.argv[1], "rb").read(); print(text(projects([d[a << 12:(a + 1) << 12] for a in AT])))
