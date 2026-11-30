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


def emit(name, node, fmt, keep=lambda n, d: FULL, crop=None, pad=0, root_mode=None, under=None):
    path = os.path.join(out, name + ".svg")
    if under and root_mode is None:
        root_mode = "children"                                # not the frame's own white fill
    open(path, "w").write(R.svg(node, keep, pad=pad, root_mode=root_mode))
    spec.append({"name": name, "svg": path, "format": fmt, "crop": crop, "figma": gid(node["guid"]), "under": under})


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
emit("bg_app", check_in, "rgb565", on_pattern(check_in, app_keep(check_in, False)), under=PATTERN)

# ---- Bottom tabs, one opaque strip per state: the same static layers plus the tabs ----
# The active tab stands taller than the others, so the strip starts above it.
TAB_CROP = [0, 520, 450, 200]
for name, frame in (("tabs_check_in", "CheckIn"), ("tabs_check_out", "Checkout"), ("tabs_none", "Settings — Overview")):
    f = doc.frame(PAGE, frame)
    emit(name, f, "rgb565", on_pattern(f, app_keep(f, True)), crop=TAB_CROP, under=PATTERN)

# ---- Sign-in background: card, heading and field labels are static there -------------
signin = doc.frame(PAGE, "MainMenu")
form = doc.find(signin, "Sign-on form")
hide = ids(n for n in doc.children(signin) if is_status(n) or n.get("name") == "Group 3")
hide |= ids(c for c in doc.children(form) if c["type"] != "TEXT")    # chips, dropdowns, Create Project
emit("bg_signin", signin, "rgb565", on_pattern(signin, lambda n, d: SKIP if gid(n["guid"]) in hide else FULL), under=PATTERN)

# ---- Loading screen pieces (the wave is generated on the device) ---------------------
# Its background is the bare pattern down to the bottom of the wave strip (y 632 in
# LoadingScreen.cpp); the white wave covers everything below that.
loading = doc.frame(PAGE, "LoadingScreen")
emit("bg_loading", loading, "rgb565", lambda n, d: SKIP, crop=[0, 0, 1280, 632], under=PATTERN)
emit("logo_group", doc.find(loading, "Group 7"), "rgb565a8")
emit("loading_text", doc.find(loading, "Loading..", "TEXT"), "a8")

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

json.dump(spec, open(os.path.join(out, "spec.json"), "w"), indent=1)
print(f"{len(spec)} assets -> {out}")
