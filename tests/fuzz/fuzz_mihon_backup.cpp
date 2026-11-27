#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "formats/mihon/backup.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span(data, size));
    std::ignore = mihon::parse_backup(bytes);
    return 0;
}
