#!/bin/sh
# Rebuild the Bambu Studio project (A1, 0.4 nozzle, Bambu PLA Matte, textured PEI) from out/stl.
# Run from cad/print after re-running RevD_Case.FCMacro.
set -e
cd "$(dirname "$0")"
B=/Applications/BambuStudio.app/Contents/MacOS/BambuStudio
HERE="$(pwd)"
python3 make_presets.py
cp ../out/stl/Case.stl ../out/stl/Power_button.stl .
for target in RevD_Case_A1.3mf RevD_Case_A1.gcode.3mf; do
  slice=""; [ "$target" = RevD_Case_A1.gcode.3mf ] && slice="--slice 0"
  # --outputdir matters: without it the CLI writes into the app bundle.
  "$B" --outputdir "$HERE" --arrange 1 --orient 0 $slice \
    --load-settings "$HERE/machine.json;$HERE/process.json" --load-filaments "$HERE/filament.json" \
    --export-3mf "$target" "$HERE/Case.stl" "$HERE/Power_button.stl"
done
python3 - <<'PY'
import zipfile, shutil
for f in ("RevD_Case_A1.3mf", "RevD_Case_A1.gcode.3mf"):
    src = zipfile.ZipFile(f); tmp = f + ".tmp"
    dst = zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED)
    for info in src.infolist():
        data = src.read(info.filename)
        if info.filename in ("Metadata/model_settings.config", "Metadata/slice_info.config", "Metadata/plate_1.json"):
            data = data.replace(b"Case.stl", b"Case").replace(b"Power_button.stl", b"Power button")
        dst.writestr(info, data)
    dst.close(); src.close(); shutil.move(tmp, f)
PY
rm -f Case.stl Power_button.stl
echo "wrote RevD_Case_A1.3mf and RevD_Case_A1.gcode.3mf"
