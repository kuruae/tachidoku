#pragma once

#include <cstdint>
#include <glaze/glaze.hpp>
#include <optional>
#include <string>
#include <vector>

namespace aidoku {

enum struct MangaContentRating : std::int32_t {
    Safe = 0,
    Suggestive = 1,
    Nsfw = 2,
};

enum struct MangaViewer : std::int32_t {
    Default = 0,
    RTL = 1,
    LTR = 2,
    Vertical = 3,
    Scroll = 4,
};

enum struct MangaStatus : std::int32_t {
    Unknown = 0,
    Ongoing = 1,
    Completed = 2,
    Cancelled = 3,
    Hiatus = 4,
};

struct Library {
    std::int64_t last_opened = 0;
    std::int64_t last_updated = 0;
    std::optional<std::int64_t> last_read;
    std::int64_t date_added = 0;
    std::vector<std::string> categories;
    std::string manga_id;
    std::string source_id;
};

struct History {
    std::optional<std::int32_t> progress;
    std::optional<std::int32_t> total;
    std::string manga_id;
    std::string chapter_id;
    bool completed = false;
    std::string source_id;
    std::int64_t date_read = 0;
};

struct Manga {
    std::string id;
    std::string source_id;
    std::string title;
    std::optional<std::string> author;
    std::optional<std::string> artist;
    std::optional<std::string> desc;
    std::optional<std::vector<std::string>> tags;
    std::optional<std::string> cover;
    std::optional<std::string> url;
    std::int32_t status = 0;
    std::int32_t nsfw = 0;
    std::int32_t viewer = 0;
};

struct Chapter {
    std::string source_id;
    std::string manga_id;
    std::string id;
    std::optional<std::string> title;
    std::optional<std::string> scanlator;
    std::string lang;
    std::optional<float> chapter;
    std::optional<float> volume;
    std::optional<std::int64_t> date_uploaded;
    std::int32_t source_order = 0;
};

struct TrackItem {
    std::string id;
    std::string tracker_id;
    std::string manga_id;
    std::string source_id;
    std::optional<std::string> title;
};

struct Backup {
    std::vector<Library> library;
    std::vector<History> history;
    std::vector<Manga> manga;
    std::vector<Chapter> chapters;
    std::vector<std::string> sources;
    std::vector<std::string> categories;
    std::vector<TrackItem> track_items;
    std::int64_t date = 0;
    std::optional<std::string> name;
    std::string version = "0.0.1";
};

} // namespace aidoku

template <>
struct glz::meta<aidoku::Library> {
    using T = aidoku::Library;
    static constexpr auto value = object("lastOpened",
                                         &T::last_opened,
                                         "lastUpdated",
                                         &T::last_updated,
                                         "lastRead",
                                         &T::last_read,
                                         "dateAdded",
                                         &T::date_added,
                                         "categories",
                                         &T::categories,
                                         "mangaId",
                                         &T::manga_id,
                                         "sourceId",
                                         &T::source_id);
};

template <>
struct glz::meta<aidoku::History> {
    using T = aidoku::History;
    static constexpr auto value = object("progress",
                                         &T::progress,
                                         "total",
                                         &T::total,
                                         "mangaId",
                                         &T::manga_id,
                                         "chapterId",
                                         &T::chapter_id,
                                         "completed",
                                         &T::completed,
                                         "sourceId",
                                         &T::source_id,
                                         "dateRead",
                                         &T::date_read);
};

template <>
struct glz::meta<aidoku::Manga> {
    using T = aidoku::Manga;
    static constexpr auto value = object("id",
                                         &T::id,
                                         "sourceId",
                                         &T::source_id,
                                         "title",
                                         &T::title,
                                         "author",
                                         &T::author,
                                         "artist",
                                         &T::artist,
                                         "desc",
                                         &T::desc,
                                         "tags",
                                         &T::tags,
                                         "cover",
                                         &T::cover,
                                         "url",
                                         &T::url,
                                         "status",
                                         &T::status,
                                         "nsfw",
                                         &T::nsfw,
                                         "viewer",
                                         &T::viewer);
};

template <>
struct glz::meta<aidoku::Chapter> {
    using T = aidoku::Chapter;
    static constexpr auto value = object("sourceId",
                                         &T::source_id,
                                         "mangaId",
                                         &T::manga_id,
                                         "id",
                                         &T::id,
                                         "title",
                                         &T::title,
                                         "scanlator",
                                         &T::scanlator,
                                         "lang",
                                         &T::lang,
                                         "chapter",
                                         &T::chapter,
                                         "volume",
                                         &T::volume,
                                         "dateUploaded",
                                         &T::date_uploaded,
                                         "sourceOrder",
                                         &T::source_order);
};

template <>
struct glz::meta<aidoku::TrackItem> {
    using T = aidoku::TrackItem;
    static constexpr auto value = object("id",
                                         &T::id,
                                         "trackerId",
                                         &T::tracker_id,
                                         "mangaId",
                                         &T::manga_id,
                                         "sourceId",
                                         &T::source_id,
                                         "title",
                                         &T::title);
};

template <>
struct glz::meta<aidoku::Backup> {
    using T = aidoku::Backup;
    static constexpr auto value = object("library",
                                         &T::library,
                                         "history",
                                         &T::history,
                                         "manga",
                                         &T::manga,
                                         "chapters",
                                         &T::chapters,
                                         "sources",
                                         &T::sources,
                                         "categories",
                                         &T::categories,
                                         "trackItems",
                                         &T::track_items,
                                         "date",
                                         &T::date,
                                         "name",
                                         &T::name,
                                         "version",
                                         &T::version);
};
