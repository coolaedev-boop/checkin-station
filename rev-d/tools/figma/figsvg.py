"""Figma node tree -> SVG, for baking design layers into LVGL images.

Works on the JSON that figdecode.py writes. Text is drawn from the glyph outlines
Figma stores in the file, so no fonts are needed to render it.
"""
import base64, collections, math, re, struct

SKIP, FULL, SELF = "skip", "full", "self"   # keep() answers: drop it, draw it all, draw it without children


class Doc:
    def __init__(self, doc, images_dir):
        self.nodes = doc["nodeChanges"]
        self.blobs = [base64.b64decode(b["bytes"]["b64"]) for b in doc.get("blobs", [])]
        self.images_dir = images_dir
        self.by_id = {gid(n["guid"]): n for n in self.nodes}
        self.kids = collections.defaultdict(list)
        for n in self.nodes:
            if n.get("parentIndex"):
                self.kids[gid(n["parentIndex"]["guid"])].append(n)
        for k in self.kids.values():
            k.sort(key=lambda n: n["parentIndex"]["position"])

    def children(self, n):
        return self.kids[gid(n["guid"])]

    def frame(self, canvas, name):
        page = [n for n in self.nodes if n["type"] == "CANVAS" and n.get("name") == canvas][0]
        return [n for n in self.children(page) if n.get("name") == name][0]

    def find(self, root, name, type_=None):
        """First node under root (depth first) with this name."""
        for c in self.children(root):
            if c.get("name") == name and (type_ is None or c["type"] == type_):
                return c
            hit = self.find(c, name, type_)
            if hit:
                return hit
        return None

    # ---- geometry ------------------------------------------------------------------
    def path_d(self, blob, sx=1.0, sy=1.0, ox=0.0, oy=0.0):
        b = self.blobs[blob]; i = 0; out = []
        while i < len(b):
            c = b[i]; i += 1
            n = {0: 0, 1: 2, 2: 2, 3: 4, 4: 6}.get(c)
            if n is None:
                break
            vals = []
            for k in range(n):
                v = struct.unpack_from("<f", b, i)[0]; i += 4
                vals.append(v * sx + ox if k % 2 == 0 else v * sy + oy)
            if c == 0 and (not out or out[-1] == "Z"):
                continue
            out.append("ZMLQC"[c] + " ".join("%.3f" % v for v in vals))
        return "".join(out)


def gid(g):
    return f'{g["sessionID"]}:{g["localID"]}'


def rgba(c, op=1.0):
    return "#%02x%02x%02x" % tuple(round(max(0, min(1, c[k])) * 255) for k in "rgb"), c.get("a", 1) * op


class Renderer:
    def __init__(self, doc, stroke_width=None):
        self.doc = doc
        self.stroke_width = stroke_width      # node -> replacement stroke width, or None to keep the design's
        self.defs = []
        self.uid = 0

    def _id(self, p):
        self.uid += 1
        return f"{p}{self.uid}"

    def paint(self, p, w, h):
        op = p.get("opacity", 1); t = p["type"]
        if t == "SOLID":
            return rgba(p["color"], op)
        if t.startswith("GRADIENT"):
            m = p["transform"]
            a, b, c, d, e, f = m["m00"], m["m01"], m["m02"], m["m10"], m["m11"], m["m12"]
            det = a * e - b * d or 1e-9
            inv = lambda x, y: ((e * (x - c) - b * (y - f)) / det, (-d * (x - c) + a * (y - f)) / det)
            stops = "".join('<stop offset="%.4f" stop-color="%s" stop-opacity="%.4f"/>' % ((s["position"],) + rgba(s["color"])) for s in p["stops"])
            i = self._id("g")
            if t == "GRADIENT_LINEAR":
                (x1, y1), (x2, y2) = inv(0, .5), inv(1, .5)
                self.defs.append(f'<linearGradient id="{i}" gradientUnits="userSpaceOnUse" x1="{x1*w:.2f}" y1="{y1*h:.2f}" x2="{x2*w:.2f}" y2="{y2*h:.2f}">{stops}</linearGradient>')
            else:
                (cx, cy), (rx, ry) = inv(.5, .5), inv(1, .5)
                r = math.hypot((rx - cx) * w, (ry - cy) * h)
                self.defs.append(f'<radialGradient id="{i}" gradientUnits="userSpaceOnUse" cx="{cx*w:.2f}" cy="{cy*h:.2f}" r="{r:.2f}">{stops}</radialGradient>')
            return f"url(#{i})", op
        if t == "IMAGE":
            hsh = p.get("image", {}).get("hash")
            if isinstance(hsh, dict):
                name = base64.b64decode(hsh["b64"]).hex()
                try:
                    data = base64.b64encode(open(f"{self.doc.images_dir}/{name}", "rb").read()).decode()
                except OSError:
                    return None, 0
                i = self._id("p")
                self.defs.append(f'<pattern id="{i}" patternUnits="userSpaceOnUse" width="{w}" height="{h}"><image href="data:image/png;base64,{data}" width="{w}" height="{h}" preserveAspectRatio="xMidYMid slice"/></pattern>')
                return f"url(#{i})", op
        return None, 0

    def effects(self, n):
        parts = []
        for e in n.get("effects", []):
            if not e.get("visible", True):
                continue
            if e["type"] == "DROP_SHADOW":
                c, a = rgba(e["color"])
                parts.append('<feDropShadow dx="%g" dy="%g" stdDeviation="%g" flood-color="%s" flood-opacity="%.3f"/>' % (e["offset"]["x"], e["offset"]["y"], e.get("radius", 0) / 2, c, a))
            elif e["type"] == "LAYER_BLUR":
                parts.append('<feGaussianBlur stdDeviation="%g"/>' % (e.get("radius", 0) / 2))
        if not parts:
            return ""
        i = self._id("f")
        self.defs.append(f'<filter id="{i}" x="-50%" y="-50%" width="200%" height="200%" color-interpolation-filters="sRGB">{"".join(parts)}</filter>')
        return f' filter="url(#{i})"'

    def geoms(self, geoms, paints, w, h):
        out = []
        for g in geoms:
            d = self.doc.path_d(g["commandsBlob"])
            rule = "evenodd" if g.get("windingRule") == "ODD" else "nonzero"
            for p in paints:
                if not p.get("visible", True):
                    continue
                fill, a = self.paint(p, w, h)
                if fill:
                    out.append(f'<path d="{d}" fill="{fill}" fill-opacity="{a:.4f}" fill-rule="{rule}"/>')
        return out

    def text(self, n):
        dt = n.get("derivedTextData") or {}
        w, h = n["size"]["x"], n["size"]["y"]
        d = "".join(self.doc.path_d(g["commandsBlob"], g["fontSize"], -g["fontSize"], g["position"]["x"], g["position"]["y"])
                    for g in dt.get("glyphs", []) if "commandsBlob" in g)
        out = []
        if d:
            for p in n.get("fillPaints", []):
                if p.get("visible", True):
                    fill, a = self.paint(p, w, h)
                    if fill:
                        out.append(f'<path d="{d}" fill="{fill}" fill-opacity="{a:.4f}"/>')
        return out

    def network_d(self, n):
        """Centerline of a vector, from Figma's vector network (vertices + bezier segments)."""
        vd = n["vectorData"]
        b = self.doc.blobs[vd["vectorNetworkBlob"]]
        nv, ns = struct.unpack_from("<II", b, 0)
        sx = n["size"]["x"] / (vd["normalizedSize"]["x"] or 1)
        sy = n["size"]["y"] / (vd["normalizedSize"]["y"] or 1)
        radius_of = {s["styleID"]: s.get("cornerRadius", 0) for s in vd.get("styleOverrideTable", [])}
        o = 12
        verts, radii = [], []
        for _ in range(nv):
            style, x, y = struct.unpack_from("<Iff", b, o); o += 12
            verts.append((x * sx, y * sy))
            radii.append(radius_of.get(style, n.get("cornerRadius", 0)) if style else n.get("cornerRadius", 0))
        segs = []
        for _ in range(ns):
            _, a, tax, tay, e, tex, tey = struct.unpack_from("<IIffIff", b, o); o += 28
            segs.append((a, (tax * sx, tay * sy), e, (tex * sx, tey * sy)))
        # Chains of segments that meet end to start; corners between two straight
        # segments get the vertex's corner radius, as Figma draws them.
        chains, cur = [], []
        for s in segs:
            if cur and cur[-1][2] != s[0]:
                chains.append(cur); cur = []
            cur.append(s)
        if cur:
            chains.append(cur)
        straight = lambda s: s[1] == (0, 0) and s[3] == (0, 0)
        out = []
        for ch in chains:
            closed = ch[-1][2] == ch[0][0]
            cut = {}                       # vertex -> (point before corner, c1, c2, point after corner)
            for i, s in enumerate(ch):
                nxt = ch[(i + 1) % len(ch)] if (closed or i + 1 < len(ch)) else None
                v = s[2]
                if not nxt or not straight(s) or not straight(nxt) or radii[v] <= 0:
                    continue
                (px, py), (vx, vy), (qx, qy) = verts[s[0]], verts[v], verts[nxt[2]]
                ux, uy = px - vx, py - vy; wx, wy = qx - vx, qy - vy
                lu, lw = math.hypot(ux, uy), math.hypot(wx, wy)
                if not lu or not lw:
                    continue
                ux, uy, wx, wy = ux / lu, uy / lu, wx / lw, wy / lw
                theta = math.acos(max(-1, min(1, ux * wx + uy * wy)))
                if theta < 1e-3 or theta > math.pi - 1e-3:
                    continue
                t = min(radii[v] / math.tan(theta / 2), lu / 2, lw / 2)
                r = t * math.tan(theta / 2)
                k = 4 / 3 * math.tan((math.pi - theta) / 4) * r
                a_ = (vx + ux * t, vy + uy * t); b_ = (vx + wx * t, vy + wy * t)
                cut[v] = (a_, (a_[0] - ux * k, a_[1] - uy * k), (b_[0] - wx * k, b_[1] - wy * k), b_)
            first = ch[0][0]
            start = cut[first][3] if closed and first in cut else verts[first]
            out.append("M%.3f %.3f" % start)
            for s in ch:
                a, ta, e, te = s
                p0 = cut[a][3] if a in cut else verts[a]
                end = cut[e][0] if e in cut else verts[e]
                if straight(s):
                    out.append("L%.3f %.3f" % end)
                else:
                    out.append("C%.3f %.3f %.3f %.3f %.3f %.3f" % (p0[0] + ta[0], p0[1] + ta[1], end[0] + te[0], end[1] + te[1], end[0], end[1]))
                if e in cut:
                    (_, c1, c2, after) = cut[e]
                    out.append("C%.3f %.3f %.3f %.3f %.3f %.3f" % (c1 + c2 + after))
            if closed:
                out.append("Z")
        return "".join(out)

    def restroke(self, n, width, w, h):
        """Draw a node's stroke at a different width than the design (same color, same alignment)."""
        d = self.network_d(n) if n.get("vectorData") else self.doc.path_d(n["fillGeometry"][0]["commandsBlob"])
        align = n.get("strokeAlign", "CENTER")
        sw = width * 2 if align in ("INSIDE", "OUTSIDE") else width
        clip = ""
        if align == "INSIDE" and n.get("fillGeometry"):
            i = self._id("s")
            self.defs.append(f'<clipPath id="{i}"><path d="{self.doc.path_d(n["fillGeometry"][0]["commandsBlob"])}"/></clipPath>')
            clip = f' clip-path="url(#{i})"'
        out = []
        for p in n["strokePaints"]:
            if p.get("visible", True):
                c, a = self.paint(p, w, h)
                if c:
                    out.append(f'<path d="{d}" fill="none" stroke="{c}" stroke-opacity="{a:.4f}" stroke-width="{sw}" '
                               f'stroke-linejoin="{n.get("strokeJoin", "MITER").lower()}"{clip}/>')
        return out

    def node(self, n, keep, root=False, depth=0):
        mode = keep(n, depth)
        if root and mode in (SKIP, None):
            mode = FULL
        if mode == SKIP or n.get("visible") is False:
            return ""
        w, h = n.get("size", {}).get("x", 0), n.get("size", {}).get("y", 0)
        body = []
        if mode != "children":
            body += self.text(n) if n["type"] == "TEXT" else self.geoms(n.get("fillGeometry", []), n.get("fillPaints", []), w, h)
            width = self.stroke_width(n) if self.stroke_width else None
            if width and n.get("strokePaints") and (n.get("vectorData") or n.get("fillGeometry")):
                body += self.restroke(n, width, w, h)
            else:
                body += self.geoms(n.get("strokeGeometry", []), n.get("strokePaints", []), w, h)
        if mode != SELF:
            kids = "".join(self.node(c, keep, depth=depth + 1) for c in self.doc.children(n))
            if kids:
                if n["type"] in ("FRAME", "INSTANCE", "SYMBOL") and not n.get("frameMaskDisabled", False) and not root and n.get("fillGeometry"):
                    i = self._id("c")
                    self.defs.append(f'<clipPath id="{i}"><path d="{self.doc.path_d(n["fillGeometry"][0]["commandsBlob"])}"/></clipPath>')
                    kids = f'<g clip-path="url(#{i})">{kids}</g>'
                body.append(kids)
        if not body:
            return ""
        t = n["transform"]
        attrs = "" if root else ' transform="matrix(%g %g %g %g %g %g)"' % (t["m00"], t["m10"], t["m01"], t["m11"], t["m02"], t["m12"])
        op = n.get("opacity", 1)
        if op != 1:
            attrs += f' opacity="{op:.4f}"'
        if mode != "children":
            attrs += self.effects(n)
        return f'<g{attrs}>{"".join(body)}</g>'

    def svg(self, n, keep=lambda n, d: FULL, pad=0, root_mode=None):
        """SVG of node n in its own coordinates (0,0 = its top left), padded on every side."""
        self.defs = []
        w, h = n["size"]["x"], n["size"]["y"]
        k = (lambda m, d: root_mode if d == 0 else keep(m, d)) if root_mode else keep
        g = self.node(n, k, root=True)
        W, H = math.ceil(w + 2 * pad), math.ceil(h + 2 * pad)
        return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="{-pad} {-pad} {W} {H}">'
                f'<defs>{"".join(self.defs)}</defs>{g}</svg>')
