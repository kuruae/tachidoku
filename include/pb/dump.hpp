#pragma once

#include <cstddef>
#include <expected>
#include <string>

#include "pb/wire.hpp"

namespace pb {

struct DumpResult {
    std::string text;
    std::expected<void, Error> status;
};

[[nodiscard]] auto dump(ByteReader reader, std::size_t indent = 0, std::size_t depth = 0)
    -> DumpResult;

} // namespace pb
