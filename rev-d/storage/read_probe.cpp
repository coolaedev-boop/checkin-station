#include "read_probe.hpp"

#include <cerrno>
#include <cstdio>

namespace revd {

ReadProbe read_probe(const char* path, unsigned char (&scratch)[4096]) {
    std::FILE* file = std::fopen(path, "rb");
    if (!file) {
        return {ReadProbe::Status::open_error, 0, 0, errno};
    }
    ReadProbe result{ReadProbe::Status::complete, 0, 0, 0};
    std::uint32_t crc = 0xffffffffu;
    for (;;) {
        const auto count = std::fread(scratch, 1, sizeof(scratch), file);
        const int read_errno = errno;
        result.bytes += count;
        for (std::size_t i = 0; i < count; ++i) {
            crc ^= scratch[i];
            for (int bit = 0; bit < 8; ++bit) {
                crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
            }
        }
        if (count < sizeof(scratch)) {
            if (std::ferror(file)) {
                result.status = ReadProbe::Status::read_error;
                result.error_number = read_errno;
            }
            break;
        }
    }
    if (std::fclose(file) != 0 && result.status == ReadProbe::Status::complete) {
        result.status = ReadProbe::Status::close_error;
        result.error_number = errno;
    }
    result.crc32 = ~crc;
    return result;
}

}  // namespace revd
