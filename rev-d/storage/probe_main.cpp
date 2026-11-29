#include "read_probe.hpp"

#include <chrono>
#include <cinttypes>
#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: read-probe FILE\n");
        return 2;
    }
    unsigned char scratch[4096];
    const auto start = std::chrono::steady_clock::now();
    const auto result = revd::read_probe(argv[1], scratch);
    const auto elapsed = std::chrono::steady_clock::now() - start;
    if (result.status != revd::ReadProbe::Status::complete) {
        const char* operation = "read";
        if (result.status == revd::ReadProbe::Status::open_error) operation = "open";
        if (result.status == revd::ReadProbe::Status::close_error) operation = "close";
        std::fprintf(stderr, "%s failed, errno=%d after %" PRIu64 " bytes\n",
                     operation, result.error_number, result.bytes);
        return 1;
    }
    std::printf("bytes=%" PRIu64 " crc32=%08" PRIx32 " read_and_crc_ms=%.3f\n",
                result.bytes, result.crc32, std::chrono::duration<double, std::milli>(elapsed).count());
}
