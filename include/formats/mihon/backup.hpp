#pragma once
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "pb/wire.hpp"

// a field absent from the wire means "default value"

namespace mihon {

enum struct UpdateStrategy : std::int32_t {
    AlwaysUpdate = 0,
    OnlyFetchOnce = 1,
};

struct Chapter {
    std::string url;                      // = 1
    std::string name;                     // = 2
    std::optional<std::string> scanlator; // = 3
    bool read = false;                    // = 4
    bool bookmark = false;                // = 5
    std::int64_t last_page_read = 0;      // = 6
    std::int64_t date_fetch = 0;          // = 7
    std::int64_t date_upload = 0;         // = 8
    float chapter_number = 0.0F;          // = 9
    std::int64_t source_order = 0;        // = 10
    // 11: lastModifiedAt (legacy sync artifact)
    // 12: version (legacy sync artifact)
    std::vector<std::byte> memo; // = 13
};

struct Tracking {
    std::int32_t sync_id = 0;               // = 1
    std::int64_t library_id = 0;            // = 2
    std::int32_t media_id_int = 0;          // = 3 (deprecated)
    std::string tracking_url;               // = 4
    std::string title;                      // = 5
    float last_chapter_read = 0.0F;         // = 6
    std::int32_t total_chapters = 0;        // = 7
    float score = 0.0F;                     // = 8
    std::int32_t status = 0;                // = 9
    std::int64_t started_reading_date = 0;  // = 10
    std::int64_t finished_reading_date = 0; // = 11
    bool is_private = false;                // = 12
    std::int64_t media_id = 0;              // = 100
};

struct History {
    std::string url;                // = 1
    std::int64_t last_read = 0;     // = 2
    std::int64_t read_duration = 0; // = 3
};

struct Category {
    std::string name;       // = 1
    std::int64_t order = 0; // = 2
    std::int64_t id = 0;    // = 3
    std::int64_t flags = 0; // = 100
};

struct Source {
    std::string name;           // = 1
    std::int64_t source_id = 0; // = 2
};

struct Manga {
    std::int64_t source = 0;                  // = 1
    std::string url;                          // = 2
    std::string title;                        // = 3
    std::optional<std::string> artist;        // = 4
    std::optional<std::string> author;        // = 5
    std::optional<std::string> description;   // = 6
    std::vector<std::string> genre;           // = 7
    std::int32_t status = 0;                  // = 8
    std::optional<std::string> thumbnail_url; // = 9
    // 10: customCover (1.x unused)
    // 11: lastUpdate (1.x unused)
    // 12: lastInit (1.x unused)
    std::int64_t date_added = 0; // = 13
    std::int32_t viewer = 0;     // = 14
    // 15: flags (1.x unused)
    std::vector<Chapter> chapters;        // = 16
    std::vector<std::int64_t> categories; // = 17
    std::vector<Tracking> tracking;       // = 18
    bool favorite = true;                 // = 100
    std::int32_t chapter_flags = 0;       // = 101
    // 102: brokenHistory (legacy unused)
    std::optional<std::int32_t> viewer_flags;         // = 103
    std::vector<History> history;                     // = 104
    std::int32_t update_strategy = 0;                 // = 105
    std::optional<std::int64_t> last_modified_at;     // = 106 (legacy sync artifact)
    std::optional<std::int64_t> favorite_modified_at; // = 107
    std::vector<std::string> excluded_scanlators;     // = 108
    std::optional<std::int64_t> version;              // = 109 (legacy sync artifact)
    std::string notes;                                // = 110
    bool initialized = false;                         // = 111
    std::vector<std::byte> memo;                      // = 112
    std::int64_t next_update = 0;                     // = 113
};

struct Backup {
    std::vector<Manga> backup_manga;         // = 1
    std::vector<Category> backup_categories; // = 2
    // 100: brokenSources (legacy unused)
    std::vector<Source> backup_sources; // = 101
    // 104: preferences
    // 105: sourcePreferences
    // 106: extensionStores
};

[[nodiscard]] auto parse_backup(std::span<const std::byte> bytes)
    -> std::expected<Backup, pb::Error>;

} // namespace mihon
