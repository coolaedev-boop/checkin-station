"""Flatten Bambu Studio system presets (resolve 'inherits') and apply Rev D overrides."""
import json, os, sys
SYS = os.path.expanduser("~/Library/Application Support/BambuStudio/system/BBL")

def load(kind, name):
    with open(os.path.join(SYS, kind, name + ".json")) as f:
        d = json.load(f)
    parent = d.get("inherits")
    base = load(kind, parent) if parent else {}
    base.update(d)
    return base

def flat(kind, name, overrides, new_name, system=False):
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
    path = f"{kind}.json"
    with open(path, "w") as f:
        json.dump(d, f, indent=1)
    return path

flat("machine", "Bambu Lab A1 0.4 nozzle", {}, "Bambu Lab A1 0.4 nozzle", system=True)
flat("process", "0.16mm Optimal @BBL A1", {
    "wall_loops": "3",
    "sparse_infill_density": "20%",
    "sparse_infill_pattern": "gyroid",
    "top_shell_layers": "5",
    "bottom_shell_layers": "4",
    "enable_support": "0",
    "brim_type": "no_brim",
    "seam_position": "back",
    "curr_bed_type": "Textured PEI Plate",
}, "0.16mm Optimal @BBL A1 - Rev D")
flat("filament", "Bambu PLA Matte @BBL A1", {"filament_colour": ["#1C1C1E"], "default_filament_colour": ["#1C1C1E"]},
     "Bambu PLA Matte @BBL A1", system=True)
print("ok")
