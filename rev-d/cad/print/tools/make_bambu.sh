#!/bin/sh
# Rebuild every Bambu Studio project for a Bambu A1 (0.4 nozzle, textured PEI) from out/stl.
# Run after RevD_Case.FCMacro, from anywhere:   sh rev-d/cad/print/tools/make_bambu.sh
#
#   print/<Camera|NoCamera>/<PLA|PETG>/RevD_<version>_<material>_Full_A1.3mf
#        case + POWER button in that material (plate 1), TPU bumper (plate 2)
#   print/<Camera|NoCamera>/<PLA|PETG>/RevD_<version>_<material>_CaseOnly_A1.3mf
#        just plate 1, if you print the bumper separately
#   print/Bumper/RevD_Bumper_A1.3mf               just the bumper (fits every case)
# Each comes with a .gcode.3mf: the same project already sliced. Presets are kept in tools/presets.
set -e
TOOLS="$(cd "$(dirname "$0")" && pwd)"
PRINT="$(dirname "$TOOLS")"
OUT="$(cd "$PRINT/../out" && pwd)"
B=/Applications/BambuStudio.app/Contents/MacOS/BambuStudio
P="$TOOLS/presets"
W="$(mktemp -d)"            # the CLI also writes plate G-code and result.json; keep them out of the way
trap 'rm -rf "$W"' EXIT
mkdir -p "$P" "$PRINT/Bumper"
for d in Camera/PLA Camera/PETG NoCamera/PLA NoCamera/PETG; do mkdir -p "$PRINT/$d"; done
(cd "$P" && python3 "$TOOLS/make_presets.py")
cp "$OUT/stl/Case.stl" "$OUT/stl/Case_NoCam.stl" "$OUT/stl/Power_button.stl" "$OUT/stl/Bumper.stl" "$W/"
RED_Z=$(python3 -c "import json,sys; print(json.load(open(sys.argv[1]))['two_tone']['first_red_layer_top_mm'])" "$OUT/validation.json")
cd "$W"

# Rewrites a project: tidy object names, and add the white -> red filament change on plate 1.
fix_3mf() {  # fix_3mf <file.3mf> <add colour change: 1|0> [red colour]
python3 - "$1" "$2" "$RED_Z" "${3:-#C12E1F}" <<'PY'
import sys, zipfile, shutil
f, add, red_z, red = sys.argv[1], sys.argv[2] == "1", float(sys.argv[3]), sys.argv[4]
change = f'''<?xml version="1.0" encoding="utf-8"?>
<custom_gcodes_per_layer>
<plate>
<plate_info id="1"/>
<layer top_z="{red_z:.2f}" type="2" extruder="2" color="{red}" extra="" gcode="tool_change"/>
<mode value="MultiAsSingle"/>
</plate>
</custom_gcodes_per_layer>
'''
names = ((b"Case_NoCam.stl", b"Case (no camera)"), (b"Case.stl", b"Case (camera)"), (b"Power_button.stl", b"Power button"),
         (b"Bumper.stl", b"Bumper"), (b'"Case_NoCam_1"', b'"Case (no camera)"'), (b'"Case_1"', b'"Case (camera)"'),
         (b'"Power_button_1"', b'"Power button"'), (b'"assemble_1"', b'"Power button"'), (b'"Bumper_1"', b'"Bumper"'))
src = zipfile.ZipFile(f); tmp = f + ".tmp"
dst = zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED)
for info in src.infolist():
    if info.filename == "Metadata/custom_gcode_per_layer.xml":
        continue
    data = src.read(info.filename)
    if info.filename in ("Metadata/model_settings.config", "Metadata/slice_info.config", "Metadata/plate_1.json"):
        for a, b in names:
            data = data.replace(a, b)
    dst.writestr(info, data)
if add:
    dst.writestr("Metadata/custom_gcode_per_layer.xml", change)
dst.close(); src.close(); shutil.move(tmp, f)
PY
}

# 1 + 2, for each material: case-only projects (case + POWER button, white then red) and the full projects (both
#    prints in one file: plate 1 case + POWER button, filaments 1 white and 2 red from the colour split up;
#    plate 2 the bumper with its USB-C plug, TPU on filament 3, with its own TPU settings on the object).
for m in "pla:PLA:#C12E1F" "petg:PETG:#C8102E"; do
  key=${m%%:*}; rest=${m#*:}; mat=${rest%%:*}; red=${rest#*:}
  for v in "Case:Camera:with camera" "Case_NoCam:NoCamera:no camera"; do
    stl=${v%%:*}; rest=${v#*:}; ver=${rest%%:*}; label=${rest#*:}
    name="RevD_${ver}_${mat}_CaseOnly_A1"
    "$B" --outputdir "$W" --arrange 1 --orient 0 \
      --load-settings "$P/machine.json;$P/process_case_$key.json" \
      --load-filaments "$P/filament_white_$key.json;$P/filament_red_$key.json" \
      --export-3mf "$name.3mf" "$W/$stl.stl" "$W/Power_button.stl"
    fix_3mf "$name.3mf" 1 "$red"
    name="RevD_${ver}_${mat}_Full_A1"
    cat > assemble.json <<JSON
{"plates": [
  {"plate_name": "1 Case ($label) - $mat white + red", "need_arrange": true, "objects": [
    {"path": "$W/$stl.stl", "count": 1, "filaments": [1], "assemble_index": [0]},
    {"path": "$W/Power_button.stl", "count": 1, "filaments": [1], "assemble_index": [1]}]},
  {"plate_name": "2 Bumper - TPU 95A black", "need_arrange": true, "objects": [
    {"path": "$W/Bumper.stl", "count": 1, "filaments": [3], "assemble_index": [0],
     "print_params": {"layer_height": "0.2", "wall_loops": "4", "sparse_infill_density": "100%",
                      "sparse_infill_pattern": "zig-zag", "top_shell_layers": "6", "bottom_shell_layers": "6"}}]}
]}
JSON
    "$B" --outputdir "$W" --arrange 1 --orient 0 \
      --load-settings "$P/machine.json;$P/process_case_$key.json" \
      --load-filaments "$P/filament_white_$key.json;$P/filament_red_$key.json;$P/filament_tpu.json" \
      --load-assemble-list "$W/assemble.json" \
      --export-3mf "$name.3mf"
    fix_3mf "$name.3mf" 1 "$red"
  done
done
"$B" --outputdir "$W" --arrange 1 --orient 0 \
  --load-settings "$P/machine.json;$P/process_bumper.json" \
  --load-filaments "$P/filament_tpu.json" \
  --export-3mf RevD_Bumper_A1.3mf "$W/Bumper.stl"
fix_3mf RevD_Bumper_A1.3mf 0

# 3. Slice every project (all plates), then file each pair into its folder.
JOBS="Bumper:RevD_Bumper_A1"
for ver in Camera NoCamera; do for mat in PLA PETG; do for kind in Full CaseOnly; do
  JOBS="$JOBS $ver/$mat:RevD_${ver}_${mat}_${kind}_A1"
done; done; done
for v in $JOBS; do
  dir=${v%%:*}; name=${v#*:}
  "$B" --outputdir "$W" --slice 0 --export-3mf "$name.gcode.3mf" "$W/$name.3mf"
  mv -f "$W/$name.3mf" "$W/$name.gcode.3mf" "$PRINT/$dir/"
done
echo "wrote print/Camera/{PLA,PETG}, print/NoCamera/{PLA,PETG} and print/Bumper (.3mf and .gcode.3mf)"
