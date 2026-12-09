[← Back to AVTF B.E.S.T. Root](../README.md)

# Read-only asset probe

A small, portable C++ utility used by both host tests and `firmware/panel` to verify microSD reads by comparing byte length and IEEE CRC-32 against a known fixture without writing to the card.

Build from the repository root and run against an existing regular file on your computer or mounted card.

```sh
c++ -std=c++17 -O2 storage/read_probe.cpp storage/probe_main.cpp -o /tmp/revd-read-probe
python3 storage/test_probe.py /tmp/revd-read-probe
/tmp/revd-read-probe 'design/Background.jpg'
```

The tool opens the file in binary read mode and reports byte count, IEEE CRC-32 and elapsed time for open, read, checksum and close together. Compare length and CRC for a known fixture across media. Measure raw SD read latency separately from checksum processing. A failed read returns a nonzero exit code.

For device integration, compile read_probe.cpp in the storage component, mount the card with formatting on mount failure disabled, and pass a known fixture path and a worker-owned 4 KiB buffer to revd::read_probe. Only compare results with Status::complete. Use a bounded-size test fixture and run the probe off the UI task. Opening or reading a file tests the mounted filesystem; card detection and mounting belong to the board adapter.
