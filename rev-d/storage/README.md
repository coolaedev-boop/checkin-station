# Read-only asset probe

Build from the repository root and run against an existing regular file on your computer or mounted card.

```sh
c++ -std=c++17 -O2 rev-d/storage/read_probe.cpp rev-d/storage/probe_main.cpp -o /tmp/revd-read-probe
python3 rev-d/storage/test_probe.py /tmp/revd-read-probe
/tmp/revd-read-probe 'Design/Check In Screen.png'
```

The tool opens the file in binary read mode and reports byte count, IEEE CRC-32 and elapsed time for open, read, checksum and close together. Compare length and CRC for a known fixture across media. Measure raw SD read latency separately from checksum processing. A failed read returns a nonzero exit code.

For device integration, compile read_probe.cpp in the storage component, mount the card with formatting on mount failure disabled, and pass a known fixture path and a worker-owned 4 KiB buffer to revd::read_probe. Only compare results with Status::complete. Use a bounded-size test fixture and run the probe off the UI task. Opening or reading a file tests the mounted filesystem; card detection and mounting belong to the board adapter.
