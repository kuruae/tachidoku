#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "pb/dump.hpp"
#include "pb/wire.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span(data, size));
    auto reader = pb::ByteReader{bytes};
    std::ignore = pb::dump(reader);
    return 0;
}
