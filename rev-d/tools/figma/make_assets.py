"""Bake the AVTF BESS OS Figma file into LVGL assets for v2026.2.

Usage: python3 -I make_assets.py <decoded.json> <images_dir> <build_dir>
Writes one SVG per asset plus build_dir/spec.json for render_assets.js.

What gets baked and what stays live:
  Everything that never changes on a screen (the bottom wave, card bodies with
  their large soft shadows, the logo, the gear button) is flattened into one opaque
  RGB565 background per layout. Shadows are the most expensive thing LVGL can draw, so
  they are drawn once here instead of every frame on the P4. Text, buttons, lists and
  status icons stay live LVGL objects on top.

  The background: every frame's "Background" layer is a white to #FFBEBE gradient, which
  bands in 16-bit color. It's replaced by design/Background.jpg, the same gradient
  pre-dithered as a pattern of pink dots. render_assets.js puts each baked screen on top
  of that image and copies the image's pixels unchanged wherever nothing covers it.
"""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import figsvg
from figsvg import FULL, SELF, SKIP, gid

doc_json, images_dir, out = sys.argv[1:4]
PATTERN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "design", "Background.jpg")
os.makedirs(out, exist_ok=True)
doc = figsvg.Doc(json.load(open(doc_json)), images_dir)
# One border weight for every outlined control (keep in step with Theme::BORDER in app/ui/Theme.h).
# The design mixed 1, 3 and 6 px outlines; everything is redrawn at BORDER.
BORDER = 5
R = figsvg.Renderer(doc, lambda n: BORDER if n.get("name") in ("Vector 5", "Vector 6") and n.get("strokeWeight", 0) != BORDER else None)
PAGE = "Real UI"
spec = []


def pos(n):
    return n["transform"]["m02"], n["transform"]["m12"]


def emit(name, node, fmt, keep=lambda n, d: FULL, crop=None, pad=0, root_mode=None, under=None, compress=False):
    path = os.path.join(out, name + ".svg")
    if under and root_mode is None:
        root_mode = "children"                                # not the frame's own white fill
    open(path, "w").write(R.svg(node, keep, pad=pad, root_mode=root_mode))
    spec.append({"name": name, "svg": path, "format": fmt, "crop": crop, "figma": gid(node["guid"]), "under": under,
                 "compress": compress})


def on_pattern(frame, keep):
    """Draw a whole frame over the dithered background image instead of its gradient layer."""
    gradient = ids(c for c in doc.children(frame) if c.get("name") == "Background")
    return lambda n, d: SKIP if gid(n["guid"]) in gradient else keep(n, d)


def is_status(n):          # Bluetooth / Wi-Fi / cloud / battery icons and the battery percent
    x, y = pos(n)
    return y < 50 and x > 1030 and n.get("name") != "Rectangle 15"


def is_tab(n):             # Check In / Check Out / Log Out tabs, bottom left
    x, y = pos(n)
    return x < 450 and y >= 500 and n.get("name") not in ("Background", "Rectangle 13")


def ids(nodes):
    return {gid(n["guid"]) for n in nodes}


# ---- App background: shared by Check In, Check Out and every Settings page ----------
CARDS = ("Item details", "Checkout item list and preview", "Settings panel")


def app_keep(frame, with_tabs):
    """Static layers of an app frame: card bodies only, no live text, status or session pill."""
    top = doc.children(frame)
    hide = ids(n for n in top if is_status(n) or n.get("name") == "Name, class and project" or (is_tab(n) and not with_tabs))
    for parent in ("Sign On Label", "Group 8"):               # keep the red marker and the gear, not their text
        hide |= ids(c for c in doc.children(doc.find(frame, parent)) if c["type"] == "TEXT")
    cards = ids(n for n in top if n.get("name") in CARDS)
    return lambda n, d: SKIP if gid(n["guid"]) in hide else SELF if gid(n["guid"]) in cards else FULL


check_in = doc.frame(PAGE, "CheckIn")
top = doc.children(check_in)
emit("bg_app", check_in, "rgb565", on_pattern(check_in, app_keep(check_in, False)), under=PATTERN, compress=True)

# ---- Bottom tabs, one opaque strip per state: the same static layers plus the tabs ----
# The active tab stands taller than the others, so the strip starts above it.
TAB_CROP = [0, 520, 450, 200]
for name, frame in (("tabs_check_in", "CheckIn"), ("tabs_check_out", "Checkout"), ("tabs_none", "Settings — Overview")):
    f = doc.frame(PAGE, frame)
    emit(name, f, "rgb565", on_pattern(f, app_keep(f, True)), crop=TAB_CROP, under=PATTERN, compress=True)

# ---- Sign-in background: card, heading and field labels are static there -------------
signin = doc.frame(PAGE, "MainMenu")
form = doc.find(signin, "Sign-on form")
hide = ids(n for n in doc.children(signin) if is_status(n) or n.get("name") == "Group 3")
hide |= ids(c for c in doc.children(form) if c["type"] != "TEXT")    # chips, dropdowns, Create Project
emit("bg_signin", signin, "rgb565", on_pattern(signin, lambda n, d: SKIP if gid(n["guid"]) in hide else FULL), under=PATTERN,
     compress=True)

# ---- Loading screen pieces (the wave is generated on the device) ---------------------
# Its background is the bare pattern down to the bottom of the wave strip (y 632 in
# LoadingScreen.cpp); the white wave covers everything below that.
loading = doc.frame(PAGE, "LoadingScreen")
emit("bg_loading", loading, "rgb565", lambda n, d: SKIP, crop=[0, 0, 1280, 632], under=PATTERN, compress=True)
emit("logo_group", doc.find(loading, "Group 7"), "rgb565a8")
emit("loading_text", doc.find(loading, "Loading..", "TEXT"), "a8")

# ---- Portrait (720x1280) ---------------------------------------------------------------
# There are no portrait frames in the design, so these are composed from the landscape
# frames' own layers: the top bar narrowed, the status pill moved right-aligned, the bottom
# wave narrowed and moved down with the tabs, the logo (85%) and gear bottom right, and the
# cards redrawn at their portrait size with the design's fill, edge and shadow. Keep these
# numbers in step with the portrait layouts in app/ui (Theme.cpp and the screens).
PW, PH = 720, 1280
DOWN = PH - 720                                               # bottom-anchored layers move this far
APP_CARD_P = (24, 112, 672, 938)
SIGNIN_CARD_P = (40, 96, 640, 840)
LOGO_P = (532, 1138, 0.85)                                    # top left, scale
TABS_SCALE_P = 0.78                                           # the tab group, smaller on the narrow screen
GEAR_P = (414, 1196)                                          # gear circle's top left, between tabs and logo
TAB_CROP_P = [0, PH - 156, 352, 156]                          # 450 x 200 at 78%
LOADING_BOTTOM_P = 1172                                       # LoadingScreen.cpp: portrait strip bottom


def card_svg(node, x, y, w, h):
    """A Figma card (fill, 1 px inside edge, drop shadow) redrawn at another size."""
    fill, fa = R.paint(node["fillPaints"][0], w, h)
    filt = R.effects(node)
    r = node.get("cornerRadius", 0)
    edge = ""
    strokes = [p for p in (node.get("strokePaints") or []) if p.get("visible", True)]
    if strokes:
        sc, sa = R.paint(strokes[0], w, h)
        sw = node.get("strokeWeight", 1)
        edge = (f'<rect x="{x + sw / 2}" y="{y + sw / 2}" width="{w - sw}" height="{h - sw}" rx="{r - sw / 2}" '
                f'fill="none" stroke="{sc}" stroke-opacity="{sa:.4f}" stroke-width="{sw}"/>')
    return f'<g{filt}><rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}" fill-opacity="{fa:.4f}"/></g>{edge}'


def compose(name, parts, extra="", crop=None, w=PW, h=PH):
    """Layers placed by an SVG transform each: (node, keep, transform). extra (the card): drawn first."""
    R.defs = []
    body = [extra() if callable(extra) else extra]
    for node, keep, tf in parts:
        k = keep if callable(keep) else (lambda n, d, mode=keep: mode)
        g = R.node(node, k, depth=1)
        body.append(f'<g transform="{tf}">{g}</g>' if tf else g)
    path = os.path.join(out, name + ".svg")
    open(path, "w").write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">'
                          f'<defs>{"".join(R.defs)}</defs>{"".join(body)}</svg>')
    spec.append({"name": name, "svg": path, "format": "rgb565", "crop": crop, "figma": "portrait", "compress": True,
                 "under": {"file": PATTERN, "portrait": True}})


def at(node, x, y):
    """Transform that moves a frame's top-level layer so its top left lands on x, y."""
    nx, ny = pos(node)
    return f"translate({x - nx:g} {y - ny:g})"


def logo_tf(node):
    nx, ny = pos(node)
    x, y, k = LOGO_P
    return f"translate({x} {y}) scale({k}) translate({-nx:g} {-ny:g})"


def chrome_parts(frame, with_title_text):
    """Top bar, status pill, title marker, bottom wave and logo of a frame, portrait-placed."""
    top = doc.children(frame)
    by = lambda name: [n for n in top if n.get("name") == name]
    label = by("Sign On Label")[0]
    label_keep = FULL if with_title_text else (lambda n, d: SKIP if n["type"] == "TEXT" else FULL)
    logo = [n for n in top if n["type"] == "FRAME" and pos(n)[0] > 1000 and pos(n)[1] > 500 and n.get("name", "").startswith("Group")
            and n.get("name") != "Group 8"][0]
    return [
        (by("Rectangle 14")[0], FULL, f"scale({PW / 1280:g} 1)"),              # top bar: same gradient, narrower
        (by("Rectangle 15")[0], FULL, f"translate({PW - 1280} 0)"),             # status pill, right edge
        (label, label_keep if callable(label_keep) else (lambda n, d: FULL), ""),
        (by("Rectangle 13")[0], FULL, f"translate(0 {DOWN}) scale({PW / 1280:g} 1)"),   # bottom wave
        (logo, FULL, logo_tf(logo)),
    ]


def app_portrait(frame, with_tabs):
    top = doc.children(frame)
    card = [n for n in top if n.get("name") in CARDS][0]
    gear = [n for n in top if n.get("name") == "Group 8"][0]
    parts = chrome_parts(frame, False)
    parts.append((gear, lambda n, d: SKIP if n["type"] == "TEXT" else FULL, at(gear, *GEAR_P)))
    if with_tabs:
        # scaled about the bottom-left corner, so the tabs still sit on the screen's bottom edge
        parts += [(n, FULL, f"translate(0 {PH}) scale({TABS_SCALE_P}) translate(0 -720)") for n in top if is_tab(n)]
    return parts, lambda: card_svg(card, *APP_CARD_P)


parts, card = app_portrait(check_in, False)
compose("bg_app_p", parts, card)
for name, frame in (("tabs_check_in_p", "CheckIn"), ("tabs_check_out_p", "Checkout"), ("tabs_none_p", "Settings — Overview")):
    parts, card = app_portrait(doc.frame(PAGE, frame), True)
    compose(name, parts, card, crop=TAB_CROP_P)

# Sign-in: one column. Field labels baked like landscape; the live chips, dropdowns and
# Continue are placed by SignOnScreen.cpp at the same portrait coordinates.
SIGNIN_LABELS_P = {"Class label": (80, 190), "Your name label": (80, 430), "Your project label": (80, 580)}
form_x, form_y = pos(form)
sparts = chrome_parts(signin, True)
heading = doc.find(signin, "Sign In!", "TEXT")
sparts.append((heading, FULL, at(heading, (PW - heading["size"]["x"]) / 2, SIGNIN_CARD_P[1] + 13)))
for c in doc.children(form):
    if c.get("name") in SIGNIN_LABELS_P:
        x, y = SIGNIN_LABELS_P[c["name"]]
        cx, cy = pos(c)
        sparts.append((c, FULL, f"translate({x - cx:g} {y - cy:g})"))
compose("bg_signin_p", sparts, lambda: card_svg(doc.find(signin, "Rectangle 16"), *SIGNIN_CARD_P))

# Loading: the bare pattern down to the bottom of the portrait wave strip
compose("bg_loading_p", [], "", crop=[0, 0, PW, LOADING_BOTTOM_P])

# ---- Icons: alpha masks, tinted at runtime -------------------------------------------
status = {round(pos(n)[0]): n for n in top if is_status(n)}
emit("ic_bluetooth", status[1044], "a8", pad=3)
emit("ic_wifi", status[1066], "a8", root_mode="children")
emit("ic_cloud", status[1103], "a8", root_mode="children")
battery_bars = ids(c for c in doc.children(status[1175]) if c["size"]["x"] < 0.5)
emit("ic_battery", status[1175], "a8", lambda n, d: SKIP if gid(n["guid"]) in battery_bars else FULL, root_mode="children")
emit("ic_chevron", doc.find(signin, "Dropdown chevron"), "a8", pad=2)
emit("ic_arrow", [c for c in doc.children(doc.find(signin, "Group 3")) if c["type"] == "VECTOR" and c["size"]["x"] < 100][0], "a8")
bt_page = doc.frame(PAGE, "Settings — Bluetooth options")
emit("ic_check", doc.find(bt_page, "✓", "TEXT"), "a8")

# ---- Tabler icons (MIT, @tabler/icons in package.json): status, panel and battery screen ----
TABLER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "node_modules", "@tabler", "icons", "icons")


def tabler(name, icon, size, style="outline", stroke=None, halo=0):
    """A Tabler icon as an A8 mask (tinted at runtime). stroke: line width in its 24-unit
    grid; halo: extra outline around a filled icon, so it reads over a colour."""
    src = open(os.path.join(TABLER, style, icon + ".svg")).read()
    src = src.replace('width="24"', f'width="{size}"', 1).replace('height="24"', f'height="{size}"', 1)
    src = src.replace('stroke="currentColor"', 'stroke="#000"').replace('fill="currentColor"', 'fill="#000"')
    if stroke:
        src = src.replace('stroke-width="2"', f'stroke-width="{stroke}"')
    if halo:
        src = src.replace('<svg ', f'<svg stroke="#000" stroke-width="{halo}" stroke-linejoin="round" ', 1)
    path = os.path.join(out, name + ".svg")
    open(path, "w").write(src)
    spec.append({"name": name, "svg": path, "format": "a8", "crop": None, "figma": "tabler " + icon})


tabler("ic_battery_t", "battery", 40, stroke=1.8)                 # status bar: Chrome draws the fill inside it
tabler("ic_bolt", "bolt", 18, style="filled")                     # charging, over the fill
tabler("ic_bolt_halo", "bolt", 18, style="filled", halo=3)        # white edge under it
for icon in ("battery", "wifi", "bluetooth", "cloud"):            # status panel rows
    tabler("ic_row_" + icon, icon, 30)
tabler("ic_battery_big", "battery", 220, stroke=1.4)              # the low-battery screen
tabler("ic_bolt_big", "bolt", 96, style="filled")

# ---- Layout numbers the firmware must share with the art above ----------------------------
json.dump({"BESS_TABS_SCALE_P_PERCENT": round(TABS_SCALE_P * 100), "BESS_GEAR_P_X": GEAR_P[0], "BESS_GEAR_P_Y": GEAR_P[1],
           "BESS_APP_CARD_P_X": APP_CARD_P[0], "BESS_APP_CARD_P_Y": APP_CARD_P[1],
           "BESS_APP_CARD_P_W": APP_CARD_P[2], "BESS_APP_CARD_P_H": APP_CARD_P[3]},
          open(os.path.join(out, "layout.json"), "w"), indent=1)

json.dump(spec, open(os.path.join(out, "spec.json"), "w"), indent=1)
print(f"{len(spec)} assets -> {out}")
