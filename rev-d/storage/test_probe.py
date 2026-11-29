"""Check the compiled host probe against independently computed CRCs."""

import pathlib
import subprocess
import sys
import tempfile
import zlib


def test_probe(binary, directory):
    path = directory / "fixture.bin"
    for data in (b"", b"123456789", bytes(range(256)) * 16, bytes(range(256)) * 33 + b"!"):
        path.write_bytes(data)
        result = subprocess.run([binary, path], capture_output=True, text=True, check=True)
        size, checksum, _timing = result.stdout.split()
        assert size == f"bytes={len(data)}"
        assert checksum == f"crc32={zlib.crc32(data):08x}"
        assert path.read_bytes() == data

    missing = directory / "absent.bin"
    result = subprocess.run([binary, missing], capture_output=True, text=True)
    assert result.returncode == 1 and "open failed" in result.stderr
    assert not missing.exists()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as workspace:
        test_probe(pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(workspace))
    print("Read probe passed four fixture checks and missing-file recovery.")
