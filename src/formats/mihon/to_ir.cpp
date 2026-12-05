#include "formats/mihon/to_ir.hpp"

#include <format>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "core/time.hpp"

namespace mihon {
namespace {

struct Context {
    std::vector<ir::Issue>& issues;
    const std::unordered_map<std::int64_t, std::string_view>& category_map;

    auto warn(std::string context, std::string message) -> void {
        issues.push_back({std::move(context), std::move(message)});
    }
};

[[nodiscard]] auto to_publishing_status(std::int32_t status,
                                        Context& ctx,
                                        std::string_view manga_title) -> ir::PublishingStatus {
    switch (status) {
        case 1:
            return ir::PublishingStatus::Ongoing;
        case 2:
        case 4:
            return ir::PublishingStatus::Completed;
        case 3:
            ctx.warn(std::format("Manga: {}", manga_title),
                     "Status 3 (Licensed) treated as Unknown");
            return ir::PublishingStatus::Unknown;
        case 5:
            return ir::PublishingStatus::Cancelled;
        case 6:
            return ir::PublishingStatus::Hiatus;
        default:
            if (status != 0) {
                ctx.warn(std::format("Manga: {}", manga_title),
                         std::format("Unknown publishing status {}", status));
            }
            return ir::PublishingStatus::Unknown;
    }
}

[[nodiscard]] auto to_viewer(std::int32_t viewer_raw, Context& ctx, std::string_view manga_title)
    -> ir::Viewer {
    // Mihon only uses the three last bits to determine the viewer
    const auto mode = viewer_raw & 0x07;
    switch (mode) {
        case 0:
            return ir::Viewer::Default;
        case 1:
            return ir::Viewer::LeftToRight;
        case 2:
            return ir::Viewer::RightToLeft;
        case 3:
        case 5:
            return ir::Viewer::Vertical;
        case 4:
            return ir::Viewer::Webtoon;
        default:
            ctx.warn(std::format("Manga: {}", manga_title),
                     std::format("Unknown viewer mode {}", mode));
            return ir::Viewer::Default;
    }
}

[[nodiscard]] auto to_tracker_service(std::int32_t sync_id,
                                      Context& ctx,
                                      std::string_view track_title) -> ir::TrackerService {
    switch (sync_id) {
        case 1:
            return ir::TrackerService::MyAnimeList;
        case 2:
            return ir::TrackerService::AniList;
        case 3:
            return ir::TrackerService::Kitsu;
        case 4:
            return ir::TrackerService::Shikimori;
        case 5:
            return ir::TrackerService::Bangumi;
        case 6:
            return ir::TrackerService::Komga;
        case 7:
            return ir::TrackerService::MangaUpdates;
        default:
            if (sync_id != 0) {
                ctx.warn(std::format("Tracking: {}", track_title),
                         std::format("Unknown tracker sync_id {}", sync_id));
            }
            return ir::TrackerService::Unknown;
    }
}

[[nodiscard]] auto to_remote(std::int64_t id, std::int32_t deprecated_id)
    -> std::optional<std::string> {
    if (id != 0) {
        return std::to_string(id);
    }
    if (deprecated_id != 0) {
        return std::to_string(deprecated_id);
    }
    return std::nullopt;
}

[[nodiscard]] auto to_chapter(mihon::Chapter& ch) -> ir::Chapter {
    ir::Chapter out{};

    out.id = std::move(ch.url);
    out.title = std::move(ch.name);
    out.scanlator = std::move(ch.scanlator);
    if (ch.chapter_number >= 0.0F) {
        out.chapter_number = ch.chapter_number;
    }
    out.date_uploaded = core::from_epoch_ms(ch.date_upload);
    out.source_order = ch.source_order;
    out.is_read = ch.read;
    out.last_page_read = ch.last_page_read;
    out.is_bookmark = ch.bookmark;
    return out;
}

[[nodiscard]] auto to_track_item(mihon::Tracking& trk, Context& ctx) -> ir::TrackItem {
    ir::TrackItem out{};

    out.title = std::move(trk.title);
    out.tracker_service = to_tracker_service(trk.sync_id, ctx, out.title);
    out.remote_id = to_remote(trk.media_id, trk.media_id_int);
    out.last_chapter_read = trk.last_chapter_read;
    out.total_chapters = trk.total_chapters;
    out.score = trk.score;
    out.status = trk.status;
    out.started_reading_date = core::from_epoch_ms(trk.started_reading_date);
    out.finished_reading_date = core::from_epoch_ms(trk.finished_reading_date);
    return out;
}

[[nodiscard]] auto to_history(mihon::History& h) -> ir::HistoryEntry {
    ir::HistoryEntry out{};

    out.chapter_id = std::move(h.url);
    out.date_read = core::from_epoch_ms(h.last_read);
    out.read_duration = h.read_duration;
    return out;
}

[[nodiscard]] auto to_category(mihon::Category& cat) -> ir::Category {
    ir::Category out{};

    out.name = std::move(cat.name);
    out.order = cat.order;
    return out;
}

[[nodiscard]] auto to_source(mihon::Source& src) -> ir::Source {
    ir::Source out{};

    out.id = std::to_string(src.source_id);
    out.name = std::move(src.name);
    out.format = ir::BackupFormat::Tachiyomi;
    return out;
}

[[nodiscard]] auto to_manga(mihon::Manga& m, Context& ctx) -> ir::Manga {
    ir::Manga out{};

    out.id = std::move(m.url);
    out.source_id = std::to_string(m.source);
    out.title = std::move(m.title);
    out.author = std::move(m.author);
    out.artist = std::move(m.artist);
    out.description = std::move(m.description);

    out.tags = std::move(m.genre);
    out.cover_url = std::move(m.thumbnail_url);
    out.status = to_publishing_status(m.status, ctx, out.title);

    const auto viewer_raw = m.viewer_flags.value_or(m.viewer);
    out.viewer = to_viewer(viewer_raw, ctx, out.title);

    out.in_library = m.favorite;

    out.date_added = core::from_epoch_ms(m.date_added);
    if (!out.date_added && m.favorite_modified_at) {
        out.date_added = core::from_epoch_ms(*m.favorite_modified_at);
    }

    out.scanlator_filter = std::move(m.excluded_scanlators);

    // Resolve category order indices to category names
    out.category_names.reserve(m.categories.size());
    for (const auto cat_order : m.categories) {
        if (auto it = ctx.category_map.find(cat_order); it != ctx.category_map.end()) {
            out.category_names.emplace_back(it->second);
        } else {
            ctx.warn(std::format("Manga: {}", out.title),
                     std::format("Unresolved category order {}", cat_order));
        }
    }

    out.chapters.reserve(m.chapters.size());
    for (auto& ch : m.chapters) {
        out.chapters.push_back(to_chapter(ch));
    }

    out.tracking.reserve(m.tracking.size());
    for (auto& trk : m.tracking) {
        out.tracking.push_back(to_track_item(trk, ctx));
    }

    out.history.reserve(m.history.size());
    for (auto& h : m.history) {
        out.history.push_back(to_history(h));
    }

    return out;
}

} // namespace

auto to_ir(mihon::Backup&& backup) -> ir::ConversionResults {
    ir::ConversionResults result{};
    result.library.source_format = ir::BackupFormat::Tachiyomi;

    result.library.categories.reserve(backup.backup_categories.size());
    std::unordered_map<std::int64_t, std::string_view> category_map;
    category_map.reserve(backup.backup_categories.size());

    for (auto& cat : backup.backup_categories) {
        result.library.categories.push_back(to_category(cat));
        category_map[result.library.categories.back().order] =
            result.library.categories.back().name;
    }

    result.library.sources.reserve(backup.backup_sources.size());
    for (auto& src : backup.backup_sources) {
        result.library.sources.push_back(to_source(src));
    }

    Context ctx{result.issues, category_map};

    result.library.manga.reserve(backup.backup_manga.size());
    for (auto& manga : backup.backup_manga) {
        result.library.manga.push_back(to_manga(manga, ctx));
    }

    return result;
}

} // namespace mihon
