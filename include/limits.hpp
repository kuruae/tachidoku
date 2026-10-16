#pragma once

#include <cstddef>

namespace gunzip {

// (1GiB)
inline constexpr auto max_compressed_size = std::size_t{1} << 30;

// (2GiB)
inline constexpr auto max_uncompressed_size = std::size_t{2} << 30;

} // namespace gunzip
