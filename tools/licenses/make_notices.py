#!/usr/bin/env python3
"""Collect every third-party license that ships inside the B.E.S.T. station firmware.

Writes rev-d/compliance/THIRD_PARTY_LICENSES.txt. Ship that file with every unit (print it in
the manual or host it at a URL printed on the box) and re-run this script after any change to
the component list. Apache-2.0 section 4 and the MIT/BSD/zlib/FTL/OFL licenses all require the
license text and copyright notices to travel with the binary.

Usage: python3 rev-d/tools/licenses/make_notices.py [--idf ~/.cache/rev-d-esp-idf]
"""
import argparse
import pathlib
import re
import sys

REV_D = pathlib.Path(__file__).resolve().parents[2]
OUT = REV_D / "compliance" / "THIRD_PARTY_LICENSES.txt"
LICENSE_NAMES = re.compile(r"^(licen[cs]e|copying|notice)(\.(txt|md|rst))?$", re.I)

# Sources that are not ESP-IDF managed components.
EXTRA = [
    ("ZXing-C++ 3.1.1 (vendored, readers only; built by firmware/bess/components/zxing)",
     REV_D / "third_party" / "zxing-cpp"),
    ("esp_lvgl_adapter (Espressif, Apache-2.0; MODIFIED by the B.E.S.T. project for runtime rotation)",
     REV_D / "firmware" / "bess" / "components" / "esp_lvgl_adapter"),
    ("Lexend typeface (SIL Open Font License 1.1; glyphs baked into app/assets/generated/fonts)",
     REV_D / "tools" / "figma" / "node_modules" / "@fontsource" / "lexend"),
]


def license_files(folder):
    return sorted(p for p in folder.iterdir() if p.is_file() and LICENSE_NAMES.match(p.name))


def version_of(folder):
    yml = folder / "idf_component.yml"
    if yml.exists():
        m = re.search(r"^version:\s*['\"]?([^'\"\n]+)", yml.read_text(errors="replace"), re.M)
        if m:
            return m.group(1).strip()
    return "unknown"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--idf", default=str(pathlib.Path.home() / ".cache" / "rev-d-esp-idf"))
    args = ap.parse_args()

    entries = []
    managed = REV_D / "firmware" / "bess" / "managed_components"
    for comp in sorted(p for p in managed.iterdir() if p.is_dir()):
        entries.append((f"{comp.name} {version_of(comp)}", comp))
    entries += EXTRA

    missing = []
    parts = [
        "B.E.S.T. (Barcode Equipment Station Tracker) station firmware\n"
        "Third-party software notices\n\n"
        "This product contains the open-source software listed below. Each component is\n"
        "used under the license reproduced with it. FreeType is used under the FreeType\n"
        "License (FTL): Portions of this software are copyright (c) The FreeType Project\n"
        "(www.freetype.org). All rights reserved.\n"
        "Components marked ESPRESSIF MIT are licensed for use with Espressif chips, which\n"
        "this product uses.\n"
    ]
    for title, folder in entries:
        files = license_files(folder) if folder.is_dir() else []
        if not files:
            missing.append(title)
            continue
        parts.append("\n" + "=" * 78 + f"\n{title}\n" + "=" * 78 + "\n")
        for f in files:
            parts.append(f"--- {f.name} ---\n{f.read_text(errors='replace').rstrip()}\n")

    idf_copyright = pathlib.Path(args.idf).expanduser() / "docs" / "en" / "COPYRIGHT.rst"
    if idf_copyright.exists():
        parts.append("\n" + "=" * 78 + "\nESP-IDF v5.5.5 and its bundled libraries "
                     "(FreeRTOS, lwIP, Mbed TLS, NimBLE, newlib and others)\n" + "=" * 78 + "\n")
        parts.append(idf_copyright.read_text(errors="replace").rstrip() + "\n"
                     "ESP-IDF itself is Apache-2.0: https://www.apache.org/licenses/LICENSE-2.0\n")
    else:
        missing.append(f"ESP-IDF COPYRIGHT.rst (looked in {idf_copyright})")

    OUT.write_text("".join(parts))
    print(f"wrote {OUT.relative_to(REV_D.parent)} ({len(entries) - len(missing)} components)")
    if missing:
        print("NO LICENSE FILE FOUND, check by hand:", *missing, sep="\n  ", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
