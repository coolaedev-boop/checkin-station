"""Flatten Bambu Studio system presets (resolve 'inherits') and apply the Rev D overrides.

Case plate, in two materials: Bambu PLA Basic or Bambu PETG HF, white for the back half, red from the colour split up.
Bumper plate: Bambu TPU 95A HF, black.
"""
import json, os
SYS = os.path.expanduser("~/Library/Application Support/BambuStudio/system/BBL")


def load(kind, name):
    with open(os.path.join(SYS, kind, name + ".json")) as f:
        d = json.load(f)
    parent = d.get("inherits")
    base = load(kind, parent) if parent else {}
    base.update(d)
    return base


def flat(kind, name, overrides, new_name, path, system=False):
    d = load(kind, name)
    d.pop("inherits", None)
    d.update(overrides)
    d["name"] = new_name
    if system:  # unchanged system preset, flattened so the CLI doesn't need to resolve parents
        d["from"] = "system"
    else:
        d["from"] = "User"
        d["inherits"] = name       # keeps the link to the system preset when opened in Bambu Studio
    d.pop("setting_id", None)
    d["instantiation"] = "true"
    with open(path, "w") as f:
        json.dump(d, f, indent=1)


COMMON = {"enable_support": "0", "brim_type": "no_brim", "seam_position": "back", "curr_bed_type": "Textured PEI Plate"}
# Bambu now ships the A1's own start/end/filament-change G-code as separate "template" presets. Without
# them the flattened machine falls back to a generic start (no A1 homing, wipe or bed levelling).
A1_GCODE = {}
for key in ("machine_start_gcode", "machine_end_gcode", "change_filament_gcode", "layer_change_gcode", "time_lapse_gcode"):
    t = os.path.join(SYS, "machine", f"Bambu Lab A1 0.4 nozzle template {key}.json")
    if os.path.exists(t):
        with open(t) as fh:
            A1_GCODE[key] = json.load(fh)[key]
if "machine_start_gcode" not in A1_GCODE:
    raise SystemExit("A1 start G-code template not found: update Bambu Studio's system presets")
flat("machine", "Bambu Lab A1 0.4 nozzle", A1_GCODE, "Bambu Lab A1 0.4 nozzle", "machine.json", system=True)
CASE = {"wall_loops": "3", "sparse_infill_density": "20%", "sparse_infill_pattern": "gyroid",
        "top_shell_layers": "5", "bottom_shell_layers": "4"}
# (material, Bambu filament preset, white, red). Bambu's own colours for each line.
MATERIALS = (("pla", "PLA", "Bambu PLA Basic @BBL A1", "#FFFFFF", "#C12E1F"),
             ("petg", "PETG", "Bambu PETG HF @BBL A1", "#F2F2EE", "#C8102E"))
for key, label, preset, white, red in MATERIALS:
    flat("process", "0.16mm Optimal @BBL A1", dict(COMMON, **CASE), f"0.16mm Optimal @BBL A1 - Rev D {label}",
         f"process_case_{key}.json")
    for path, colour in ((f"filament_white_{key}.json", white), (f"filament_red_{key}.json", red)):
        flat("filament", preset, {"filament_colour": [colour], "default_filament_colour": [colour]}, preset, path, system=True)
# TPU: solid walls everywhere (the bumper is all skin), slow and steady, back band down.
flat("process", "0.20mm Standard @BBL A1", dict(COMMON, **{
    "wall_loops": "4", "sparse_infill_density": "100%", "sparse_infill_pattern": "zig-zag",
    "top_shell_layers": "6", "bottom_shell_layers": "6",
}), "0.20mm Standard @BBL A1 - Rev D TPU", "process_bumper.json")
flat("filament", "Bambu TPU 95A HF @BBL A1", {"filament_colour": ["#161616"], "default_filament_colour": ["#161616"]},
     "Bambu TPU 95A HF @BBL A1", "filament_tpu.json", system=True)
print("ok")
