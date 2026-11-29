"""Decode a Figma canvas.fig (fig-kiwi) into JSON. Usage: figdecode.py canvas.fig out.json"""
import json, struct, subprocess, sys, zlib, base64


def decompress(b):
    if b[:4] == b"\x28\xb5\x2f\xfd":
        return subprocess.run(["zstd", "-d", "-c"], input=b, capture_output=True, check=True).stdout
    return zlib.decompress(b, -15)


class R:
    def __init__(s, b):
        s.b, s.i = b, 0

    def byte(s):
        v = s.b[s.i]; s.i += 1; return v

    def vu(s):
        v = sh = 0
        while True:
            c = s.byte(); v |= (c & 127) << sh; sh += 7
            if not c & 128: return v

    def vi(s):
        v = s.vu(); return ~(v >> 1) if v & 1 else v >> 1

    def f(s):
        c = s.byte()
        if c == 0: return 0.0
        bits = c | (s.byte() << 8) | (s.byte() << 16) | (s.byte() << 24)
        bits = ((bits << 23) | (bits >> 9)) & 0xFFFFFFFF
        return struct.unpack("<f", struct.pack("<I", bits))[0]

    def s(s):
        j = s.b.index(0, s.i); v = s.b[s.i:j].decode("utf8", "replace"); s.i = j + 1; return v


def schema(b):
    r = R(b); defs = []
    for _ in range(r.vu()):
        name = r.s(); kind = r.byte(); fields = []
        for _ in range(r.vu()):
            fields.append(dict(name=r.s(), type=r.vi(), arr=r.byte(), val=r.vu()))
        defs.append(dict(name=name, kind=kind, fields=fields))
    return defs


def decode(defs, b, root="Message"):
    r = R(b); byname = {d["name"]: d for d in defs}

    def one(t):
        if t == -1: return bool(r.byte())
        if t == -2: return r.byte()
        if t == -3: return r.vi()
        if t == -4: return r.vu()
        if t == -5: return r.f()
        if t == -6: return r.s()
        if t == -7: return r.vi()
        if t == -8: return r.vu()
        return val(defs[t])

    def field(fd):
        if fd["arr"]:
            n = r.vu()
            if fd["type"] == -2:
                v = r.b[r.i:r.i + n]; r.i += n; return {"$bytes": len(v), "b64": base64.b64encode(v).decode()}
            return [one(fd["type"]) for _ in range(n)]
        return one(fd["type"])

    def val(d):
        if d["kind"] == 0:
            v = r.vu()
            for fd in d["fields"]:
                if fd["val"] == v: return fd["name"]
            return v
        out = {}
        if d["kind"] == 1:
            for fd in d["fields"]: out[fd["name"]] = field(fd)
            return out
        bv = {fd["val"]: fd for fd in d["fields"]}
        while True:
            v = r.vu()
            if v == 0: return out
            fd = bv[v]; out[fd["name"]] = field(fd)

    return val(byname[root])


def main(src, dst):
    b = open(src, "rb").read()
    assert b[:8] in (b"fig-kiwi", b"fig-jam."), b[:8]
    i = 12; chunks = []
    while i < len(b):
        n = struct.unpack("<I", b[i:i + 4])[0]; chunks.append(b[i + 4:i + 4 + n]); i += 4 + n
    defs = schema(decompress(chunks[0]))
    msg = decode(defs, decompress(chunks[1]))
    json.dump(msg, open(dst, "w"))
    print("nodes", len(msg.get("nodeChanges", [])), "blobs", len(msg.get("blobs", [])))


if __name__ == "__main__":
    main(*sys.argv[1:3])
