#pragma once

#include <cstddef>

namespace core::gunzip::limits {

// (1GiB)
inline constexpr auto max_compressed_size = std::size_t{1} << 30;

// (2GiB)
inline constexpr auto max_uncompressed_size = std::size_t{2} << 30;

} // namespace core::gunzip::limits

namespace pb::limits {

inline constexpr auto max_depth = 50zu;
}

namespace core::limits {

inline constexpr auto max_backup_manga = 100'000zu;
inline constexpr auto max_chapters_per_manga = 50'000zu;
inline constexpr auto max_history_per_manga = 50'000zu;
inline constexpr auto max_categories = 10'000zu;
inline constexpr auto max_sources = 10'000zu;
inline constexpr auto max_tracks_per_manga = 1'000zu;

} // namespace core::limits
