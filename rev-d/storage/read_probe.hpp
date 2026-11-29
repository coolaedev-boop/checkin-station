#pragma once

#include <cstddef>
#include <cstdint>

namespace revd {

struct ReadProbe {
    enum class Status { complete, open_error, read_error, close_error };
    Status status;
    std::uint64_t bytes;
    std::uint32_t crc32;
    int error_number;
};

// Use on a known fixture after mounting the volume. Run on a storage worker.
// Scratch belongs to the caller so the device can keep it off the task stack.
ReadProbe read_probe(const char* path, unsigned char (&scratch)[4096]);

}  // namespace revd
