#pragma once

#include <cstddef>

namespace core::gunzip {

// (1GiB)
inline constexpr auto max_compressed_size = std::size_t{1} << 30;

// (2GiB)
inline constexpr auto max_uncompressed_size = std::size_t{2} << 30;

} // namespace core::gunzip

namespace core::limits {

inline constexpr std::size_t max_backup_manga = 100'000;
inline constexpr std::size_t max_chapters_per_manga = 50'000;
inline constexpr std::size_t max_history_per_manga = 50'000;
inline constexpr std::size_t max_categories = 10'000;
inline constexpr std::size_t max_sources = 10'000;
inline constexpr std::size_t max_tracks_per_manga = 1'000;

} // namespace core::limits
