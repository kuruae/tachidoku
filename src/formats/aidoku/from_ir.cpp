#include "formats/aidoku/from_ir.hpp"

#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "core/string.hpp"

namespace aidoku {
namespace {

struct Context {
    std::vector<ir::Issue>& issues;

    void warn(std::string context, std::string message) {
        issues.push_back({std::move(context), std::move(message)});
    }
};

[[nodiscard]] constexpr auto to_manga_status(ir::PublishingStatus status) noexcept -> MangaStatus {
    switch (status) {
        case ir::PublishingStatus::Unknown:
            return MangaStatus::Unknown;
        case ir::PublishingStatus::Ongoing:
            return MangaStatus::Ongoing;
        case ir::PublishingStatus::Completed:
            return MangaStatus::Completed;
        case ir::PublishingStatus::Cancelled:
            return MangaStatus::Cancelled;
        case ir::PublishingStatus::Hiatus:
            return MangaStatus::Hiatus;
    }
    return MangaStatus::Unknown;
}

[[nodiscard]] constexpr auto to_manga_viewer(ir::Viewer viewer) noexcept -> MangaViewer {
    switch (viewer) {
        case ir::Viewer::Default:
            return MangaViewer::Default;
        case ir::Viewer::RightToLeft:
            return MangaViewer::RTL;
        case ir::Viewer::LeftToRight:
            return MangaViewer::LTR;
        case ir::Viewer::Vertical:
            return MangaViewer::Vertical;
        case ir::Viewer::Webtoon:
            return MangaViewer::Scroll;
    }
    return MangaViewer::Default;
}

[[nodiscard]] constexpr auto to_manga_content_rating(ir::ContentRating rating) noexcept
    -> MangaContentRating {
    switch (rating) {
        case ir::ContentRating::Safe:
            return MangaContentRating::Safe;
        case ir::ContentRating::Suggestive:
            return MangaContentRating::Suggestive;
        case ir::ContentRating::Nsfw:
            return MangaContentRating::Nsfw;
    }
    return MangaContentRating::Safe;
}

[[nodiscard]] auto to_tracker_id(ir::TrackerService service,
                                 Context& ctx,
                                 std::string_view manga_title) -> std::optional<std::string_view> {
    switch (service) {
        case ir::TrackerService::MyAnimeList:
            return "myanimelist";
        case ir::TrackerService::AniList:
            return "anilist";
        case ir::TrackerService::Kitsu:
            ctx.warn(std::format("Tracking: {}", manga_title),
                     "Tracker Kitsu is not supported by Aidoku; skipping");
            return std::nullopt;
        case ir::TrackerService::Shikimori:
            ctx.warn(std::format("Tracking: {}", manga_title),
                     "Tracker Shikimori is not supported by Aidoku; skipping");
            return std::nullopt;
        case ir::TrackerService::Bangumi:
            ctx.warn(std::format("Tracking: {}", manga_title),
                     "Tracker Bangumi is not supported by Aidoku; skipping");
            return std::nullopt;
        case ir::TrackerService::Komga:
            ctx.warn(std::format("Tracking: {}", manga_title),
                     "Tracker Komga is not supported by Aidoku; skipping");
            return std::nullopt;
        case ir::TrackerService::MangaUpdates:
            ctx.warn(std::format("Tracking: {}", manga_title),
                     "Tracker MangaUpdates is not supported by Aidoku; skipping");
            return std::nullopt;
        case ir::TrackerService::Unknown:
        default:
            return std::nullopt;
    }
}

[[nodiscard]] constexpr auto to_int32_checked(std::int64_t val) noexcept
    -> std::optional<std::int32_t> {
    if (val > std::numeric_limits<std::int32_t>::max() ||
        val < std::numeric_limits<std::int32_t>::min()) {
        return std::nullopt;
    }
    return static_cast<std::int32_t>(val);
}

[[nodiscard]] constexpr auto to_backup_date(const std::optional<std::int64_t>& created_at) noexcept
    -> std::int64_t {
    return created_at.value_or(0);
}

[[nodiscard]] auto
to_chapter(ir::Chapter& ch, std::string_view manga_id, std::string_view source_id, Context& ctx)
    -> Chapter {
    Chapter out{};
    out.id = std::move(ch.id);
    out.manga_id = manga_id;
    out.source_id = source_id;
    if (!ch.title.empty()) {
        out.title = std::move(ch.title);
    }
    out.scanlator = std::move(ch.scanlator);
    if (ch.lang) {
        out.lang = std::move(*ch.lang);
    }
    out.chapter = ch.chapter_number;
    out.volume = ch.volume_number;
    out.date_uploaded = ch.date_uploaded;
    if (const auto order = to_int32_checked(ch.source_order)) {
        out.source_order = *order;
    } else {
        const auto clamped = ch.source_order > std::numeric_limits<std::int32_t>::max()
                                 ? std::numeric_limits<std::int32_t>::max()
                                 : std::numeric_limits<std::int32_t>::min();
        ctx.warn(std::format("Chapter: {}", out.id),
                 std::format("Chapter source_order {} exceeds 32-bit integer range; clamped to {}",
                             ch.source_order,
                             clamped));
        out.source_order = clamped;
    }
    return out;
}

[[nodiscard]] auto create_history_entry(const ir::Chapter& ch,
                                        const ir::HistoryEntry* hist,
                                        std::string_view manga_id,
                                        std::string_view source_id,
                                        Context& ctx) -> std::optional<History> {
    const bool is_read = ch.is_read || (hist != nullptr && hist->completed);

    std::int32_t progress = 0;
    if (ch.last_page_read > 0) {
        if (const auto p = to_int32_checked(ch.last_page_read)) {
            progress = *p;
        } else {
            ctx.warn(
                std::format("History: {}", ch.id),
                std::format("Chapter last_page_read {} exceeds 32-bit integer range; clamped to {}",
                            ch.last_page_read,
                            std::numeric_limits<std::int32_t>::max()));
            progress = std::numeric_limits<std::int32_t>::max();
        }
    } else if (hist != nullptr && hist->progress_page > 0) {
        progress = hist->progress_page;
    }

    if (!is_read && progress == 0 && hist == nullptr) {
        return std::nullopt;
    }

    History out{};
    out.manga_id = manga_id;
    out.chapter_id = ch.id;
    out.source_id = source_id;
    out.completed = is_read;
    if (progress > 0) {
        out.progress = progress;
    }
    if (hist != nullptr && hist->date_read) {
        out.date_read = *hist->date_read;
    }

    return out;
}

[[nodiscard]] auto to_track_item(ir::TrackItem& trk,
                                 std::string_view manga_title,
                                 std::string_view manga_id,
                                 std::string_view source_id,
                                 Context& ctx) -> std::optional<TrackItem> {
    const auto tracker_id = to_tracker_id(trk.tracker_service, ctx, manga_title);
    if (!tracker_id) {
        return std::nullopt;
    }

    if (!trk.remote_id || trk.remote_id->empty()) {
        ctx.warn(std::format("Tracking: {}", manga_title),
                 "Missing remote_id for tracked item; skipping");
        return std::nullopt;
    }

    TrackItem out{};
    out.id = std::move(*trk.remote_id);
    out.tracker_id = std::string(*tracker_id);
    out.manga_id = manga_id;
    out.source_id = source_id;
    if (!trk.title.empty()) {
        out.title = std::move(trk.title);
    }
    return out;
}

[[nodiscard]] auto to_library_entry(const ir::Manga& m, std::optional<std::int64_t> last_read)
    -> Library {
    Library out{};
    out.manga_id = m.id;
    out.source_id = m.source_id;
    out.date_added = m.date_added.value_or(0);
    out.last_read = last_read;
    out.categories = m.category_names;
    return out;
}

[[nodiscard]] auto to_manga(ir::Manga& m) -> Manga {
    Manga out{};
    out.url = m.id;
    out.nsfw = std::to_underlying(to_manga_content_rating(m.content_rating));
    out.id = std::move(m.id);
    out.source_id = std::move(m.source_id);
    out.title = std::move(m.title);
    out.author = std::move(m.author);
    out.artist = std::move(m.artist);
    out.desc = std::move(m.description);
    if (!m.tags.empty()) {
        out.tags = std::move(m.tags);
    }
    out.cover = std::move(m.cover_url);
    out.status = std::to_underlying(to_manga_status(m.status));
    out.viewer = std::to_underlying(to_manga_viewer(m.viewer));
    return out;
}

} // namespace

auto from_ir(ir::Library&& library) -> Result {
    Result result{};
    Context ctx{result.issues};
    auto& backup = result.backup;

    backup.date = to_backup_date(library.created_at);
    backup.name = std::move(library.name);
    if (library.version) {
        backup.version = std::move(*library.version);
    }

    backup.categories.reserve(library.categories.size());
    for (auto& cat : library.categories) {
        backup.categories.push_back(std::move(cat.name));
    }

    std::unordered_set<std::string> registered_sources;
    for (const auto& src : library.sources) {
        if (!src.id.empty() && registered_sources.insert(src.id).second) {
            backup.sources.push_back(src.id);
        }
    }

    for (auto& m : library.manga) {
        if (!m.source_id.empty() && registered_sources.insert(m.source_id).second) {
            backup.sources.push_back(m.source_id);
        }

        std::unordered_map<std::string_view, const ir::HistoryEntry*> history_by_chapter;
        history_by_chapter.reserve(m.history.size());
        for (const auto& h : m.history) {
            history_by_chapter[h.chapter_id] = &h;
        }

        std::optional<std::int64_t> max_date_read;

        for (auto& ch : m.chapters) {
            const auto it = history_by_chapter.find(ch.id);
            const auto* hist = (it != history_by_chapter.end()) ? it->second : nullptr;

            if (hist != nullptr && hist->date_read) {
                const auto date = *hist->date_read;
                if (!max_date_read || date > *max_date_read) {
                    max_date_read = date;
                }
            }

            if (auto aidoku_hist = create_history_entry(ch, hist, m.id, m.source_id, ctx)) {
                backup.history.push_back(std::move(*aidoku_hist));
            }

            backup.chapters.push_back(to_chapter(ch, m.id, m.source_id, ctx));
        }

        for (auto& trk : m.tracking) {
            if (auto aidoku_trk = to_track_item(trk, m.title, m.id, m.source_id, ctx)) {
                backup.track_items.push_back(std::move(*aidoku_trk));
            }
        }

        if (m.in_library) {
            backup.library.push_back(to_library_entry(m, max_date_read));
        }

        backup.manga.push_back(to_manga(m));
    }

    return result;
}

auto from_ir(const ir::Library& library) -> Result {
    ir::Library copy = library;
    return from_ir(std::move(copy));
}

auto from_ir(ir::Library&& library, std::vector<ir::Issue>& issues) -> Backup {
    auto res = from_ir(std::move(library));
    for (auto& issue : res.issues) {
        issues.push_back(std::move(issue));
    }
    return std::move(res.backup);
}

auto from_ir(const ir::Library& library, std::vector<ir::Issue>& issues) -> Backup {
    ir::Library copy = library;
    return from_ir(std::move(copy), issues);
}

} // namespace aidoku
