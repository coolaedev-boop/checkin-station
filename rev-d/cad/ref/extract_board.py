"""Reduce the vendor STEP to a few BREP groups used by RevD_Case.FCMacro.

Run once (about 90 s) from the cad/ folder:
    /Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd -c "exec(open('ref/extract_board.py').read())"
Coordinates stay in the vendor frame: glass centre at X = Y = 0, glass face at Z = +3.0,
the board's USB-C ports at -Y, side buttons and microSD at +X.
"""
import json, os
import FreeCAD as App, Import, Part

HERE = os.path.join(os.getcwd(), "ref")
STEP = os.path.join(HERE, "ESP32-P4-WIFI6-Touch-LCD-5_3d-20260812.stp")
GROUPS = [  # (group, label prefixes)
    ("glass", ["5INCH-720X1280-TP"]),
    ("lcd", ["5INCH-HS050T070A", "EVA", "0_5MM-6PIN-F_SMT"]),
    ("pcb", ["BOARD-1417"]),
    ("usb", ["SOLID-764", "SOLID-623582", "SOLID-759490", "SOLID-754474"]),
    ("header", ["HEADER-SMD-F-2_54X40"]),
    ("standoffs", ["SMTSO-M2_5-4ET"]),
    ("keys", ["SWITCH-TS24CA"]),
    ("sd", ["SOLID-173954"]),
    # Labelled photo on Waveshare's product page: SPK (GH1.25, vertical) sits on the button side,
    # BAT (1.25 mm, horizontal, plugs in from the header edge) on the header side.
    ("spkconn", ["CONN-SMD_2P-P1_25_XYECO"]),
    ("batconn", ["HP1_25MM-2P-SMT-HORIZONTAL"]),
]

doc = App.newDocument("vendor")
Import.insert(STEP, doc.Name)
buckets = {g: [] for g, _ in GROUPS}
buckets["parts"] = []
for o in doc.Objects:
    if o.TypeId != "Part::Feature" or o.Shape.isNull() or not o.Shape.Solids:
        continue
    s = o.Shape.copy()
    s.Placement = o.getGlobalPlacement()
    group = next((g for g, prefixes in GROUPS if any(o.Label.startswith(p) for p in prefixes)), "parts")
    if group == "parts":
        b = s.BoundBox
        # Keep what matters for fit: real volume, deep parts, or parts near the board edge.
        if not (s.Volume > 1.0 or b.ZMin < -5.6 or abs(b.XMin) > 30.5 or abs(b.XMax) > 30.5
                or b.YMin < -59.5 or b.YMax > 54.5):
            continue
    buckets[group].append(s)
info = {}
for g, solids in buckets.items():
    c = Part.makeCompound(solids)
    c.exportBrep(os.path.join(HERE, f"board_{g}.brep"))
    b = c.BoundBox
    info[g] = {"solids": len(solids), "bbox": [round(v, 3) for v in (b.XMin, b.XMax, b.YMin, b.YMax, b.ZMin, b.ZMax)]}
with open(os.path.join(HERE, "board_groups.json"), "w") as f:
    json.dump(info, f, indent=1)
App.closeDocument(doc.Name)
print(json.dumps(info))
