#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/*
 * All timestamps / dates are seconds since UNIX epoch
 */
namespace ir {

enum struct PublishingStatus : std::uint8_t {
    Unknown,
    Ongoing,
    Completed,
    Cancelled,
    Hiatus,
};

enum struct BackupFormat : std::uint8_t {
    Unknown,
    Tachiyomi,
    Aidoku,
};

enum struct Viewer : std::uint8_t {
    Default,
    RightToLeft,
    LeftToRight,
    Vertical,
    Webtoon,
};

enum struct ContentRating : std::uint8_t {
    Safe,
    Suggestive,
    Nsfw,
};

enum struct TrackerService : std::uint8_t {
    Unknown,
    MyAnimeList,
    AniList,
    Kitsu,
    Shikimori,
    Bangumi,
    Komga,
    MangaUpdates,
};

struct Chapter {
    std::string id;
    std::string title;
    std::optional<std::string> scanlator;
    std::optional<std::string> lang;
    std::optional<float> chapter_number;
    std::optional<float> volume_number;
    std::optional<std::int64_t> date_uploaded;
    std::int64_t source_order = 0;
    bool is_read = false;
    std::int64_t last_page_read = 0;
    bool is_bookmark = false;
};

struct TrackItem {
    TrackerService tracker_service = TrackerService::Unknown;
    std::optional<std::string> remote_id;
    std::string title;
    float last_chapter_read = 0.0F;
    std::int32_t total_chapters = 0;
    float score = 0.0F;
    std::int32_t status = 0;
    std::optional<std::int64_t> started_reading_date;
    std::optional<std::int64_t> finished_reading_date;
};

struct HistoryEntry {
    std::string chapter_id;
    std::optional<std::int64_t> date_read;
    std::int64_t read_duration = 0;
    std::int32_t progress_page = 0;
    bool completed = false;
};

struct Manga {
    std::string id;        // source-specific identifier / key (e.g. url)
    std::string source_id; // source identifier
    std::string title;
    std::optional<std::string> author;
    std::optional<std::string> artist;
    std::optional<std::string> description;
    std::vector<std::string> tags;
    std::optional<std::string> cover_url;
    PublishingStatus status = PublishingStatus::Unknown;
    Viewer viewer = Viewer::Default;
    ContentRating content_rating = ContentRating::Safe;

    // Library & update state
    bool in_library = false;
    std::optional<std::int64_t> date_added;
    std::vector<std::string> scanlator_filter;

    // Resolved category titles for library membership
    std::vector<std::string> category_names;

    // Associated items
    std::vector<Chapter> chapters;
    std::vector<TrackItem> tracking;
    std::vector<HistoryEntry> history;
};

struct Category {
    std::string name;
    std::int64_t order = 0;
};

struct Source {
    std::string id;
    std::string name;
    BackupFormat format = BackupFormat::Unknown;
    std::optional<std::string> lang;
};

struct Library {
    std::vector<Manga> manga;
    std::vector<Category> categories;
    std::vector<Source> sources;
    std::optional<std::int64_t> created_at;
    BackupFormat source_format = BackupFormat::Unknown;
    std::optional<std::string> name;
    std::optional<std::string> version;
};

struct Issue {
    std::string context;
    std::string message;
};

struct ConversionResults {
    Library library;
    std::vector<Issue> issues;
};

} // namespace ir
