"""Syntax-check Cloud.cpp in both backend modes using local PlatformIO editor metadata.
Not a link, flash, or hardware test. Requires PlatformIO's generated .vscode config.
"""
import json
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[2]
if (root / 'include/power_platform.local.h').exists():
    raise SystemExit('Temporarily move your private local header aside yourself before this synthetic-config check.')
text = (root / '.vscode/c_cpp_properties.json').read_text()
config = json.loads(text[text.index('{'):])['configurations'][0]
args = [config['compilerPath'].replace('elf-gcc', 'elf-g++'), '-fsyntax-only', '-std=gnu++17']
args += [x for x in config.get('compilerArgs', []) if x]
args += ['-I' + p for p in config['includePath'] if p and '*' not in p]
args += ['-D' + d for d in config['defines'] if d]
for mode in [0, 1]:
    options = ['-DSTATION_POWER_PLATFORM=' + str(mode)]
    if mode:
        options += ['-DPOWER_AUTOMATE_URL="https://example.invalid/"',
                    '-DPOWER_AUTOMATE_DEVICE_TOKEN="compile-test-only"',
                    '-DPOWER_AUTOMATE_ROOT_CA="compile-test-only"']
    result = subprocess.run(args + options + ['src/Cloud.cpp'], cwd=root,
                            capture_output=True, text=True, timeout=60)
    print(('Microsoft' if mode else 'Google') + ' transport: ' + ('PASS' if result.returncode == 0 else 'FAIL'))
    if result.stderr:
        print(result.stderr)
    if result.returncode:
        raise SystemExit(result.returncode)
