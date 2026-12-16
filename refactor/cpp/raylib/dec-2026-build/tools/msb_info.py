"""Print a summary of an .msb bundle (mesh names, kinds, vertex counts, bounds)."""
import struct, sys, zlib
from collections import defaultdict
import numpy as np

def read(path):
    raw = open(path, "rb").read()
    assert raw[:4] == b"MSBZ"
    data = zlib.decompress(raw[8:], -15)
    (n,), off = struct.unpack_from("<I", data), 4
    out = []
    for _ in range(n):
        (ln,) = struct.unpack_from("<H", data, off); off += 2
        name = data[off:off + ln].decode(); off += ln
        kind, nv = struct.unpack_from("<BI", data, off); off += 5
        rec = np.frombuffer(data, dtype=[("p", "<f4", 3), ("c", "u1", 4)], count=nv, offset=off); off += nv * 16
        out.append((name, kind, rec))
    return out

if __name__ == "__main__":
    ms = read(sys.argv[1])
    agg = defaultdict(lambda: [0, 0])
    for name, kind, rec in ms:
        k = name.split("_")[0] + f"/k{kind}"
        agg[k][0] += 1; agg[k][1] += len(rec)
    for k, (c, v) in sorted(agg.items()): print(f"{k:24s} meshes={c:4d} verts={v}")
    for name, kind, rec in ms:
        if len(sys.argv) > 2 and sys.argv[2] in name:
            p = rec["p"]; print(name, kind, len(rec), p.min(0), p.max(0), rec["c"][:3].tolist())
