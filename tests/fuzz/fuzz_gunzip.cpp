#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "core/gunzip.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span(data, size));
    std::ignore = core::gunzip::decompress(bytes);
    return 0;
}
