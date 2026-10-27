#pragma once
#include "pb/wire.hpp"

namespace pb {

[[nodiscard]] auto dump(ByteReader reader, std::size_t indent = 0, std::size_t depth = 0)
    -> std::expected<void, Error>;

} // namespace pb
