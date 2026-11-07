#include "formats/aidoku/from_ir.hpp"

#include <cctype>
#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace aidoku {
namespace {

struct Context {
    std::vector<ir::Issue>& issues;

    void warn(std::string context, std::string message) {
        issues.push_back({std::move(context), std::move(message)});
    }
};

[[nodiscard]] constexpr auto to_manga_status(ir::PublishingStatus status) noexcept -> std::int32_t {
    switch (status) {
        case ir::PublishingStatus::Unknown:
            return static_cast<std::int32_t>(MangaStatus::Unknown);
        case ir::PublishingStatus::Ongoing:
            return static_cast<std::int32_t>(MangaStatus::Ongoing);
        case ir::PublishingStatus::Completed:
            return static_cast<std::int32_t>(MangaStatus::Completed);
        case ir::PublishingStatus::Cancelled:
            return static_cast<std::int32_t>(MangaStatus::Cancelled);
        case ir::PublishingStatus::Hiatus:
            return static_cast<std::int32_t>(MangaStatus::Hiatus);
    }
    return static_cast<std::int32_t>(MangaStatus::Unknown);
}

[[nodiscard]] constexpr auto to_manga_viewer(ir::Viewer viewer) noexcept -> std::int32_t {
    switch (viewer) {
        case ir::Viewer::Default:
            return static_cast<std::int32_t>(MangaViewer::Default);
        case ir::Viewer::RightToLeft:
            return static_cast<std::int32_t>(MangaViewer::RTL);
        case ir::Viewer::LeftToRight:
            return static_cast<std::int32_t>(MangaViewer::LTR);
        case ir::Viewer::Vertical:
            return static_cast<std::int32_t>(MangaViewer::Vertical);
        case ir::Viewer::Webtoon:
            return static_cast<std::int32_t>(MangaViewer::Scroll);
    }
    return static_cast<std::int32_t>(MangaViewer::Default);
}

[[nodiscard]] auto compute_nsfw(std::span<const std::string> tags) -> std::int32_t {
    bool has_suggestive = false;

    for (const auto& tag : tags) {
        std::string lower;
        lower.reserve(tag.size());
        for (const char c : tag) {
            lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }

        if (lower == "adult" || lower == "hentai" || lower == "smut" || lower == "pornographic" ||
            lower == "erotica" || lower == "mature") {
            return 2;
        }

        if (lower == "ecchi" || lower == "suggestive") {
            has_suggestive = true;
        }
    }

    if (has_suggestive) {
        return 1;
    }
    return 0;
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

[[nodiscard]] auto to_backup_date(const std::optional<std::int64_t>& created_at) -> std::int64_t {
    if (created_at) {
        return *created_at;
    }
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
}

[[nodiscard]] auto
to_chapter(ir::Chapter& ch, std::string_view manga_id, std::string_view source_id) -> Chapter {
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
    out.source_order = static_cast<std::int32_t>(ch.source_order);
    return out;
}

[[nodiscard]] auto create_history_entry(const ir::Chapter& ch,
                                        const ir::HistoryEntry* hist,
                                        std::string_view manga_id,
                                        std::string_view source_id) -> std::optional<History> {
    const bool is_read = ch.is_read || (hist != nullptr && hist->completed);

    std::int32_t progress = 0;
    if (ch.last_page_read > 0) {
        progress = static_cast<std::int32_t>(ch.last_page_read);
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
    out.nsfw = compute_nsfw(m.tags);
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
    out.status = to_manga_status(m.status);
    out.viewer = to_manga_viewer(m.viewer);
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

    std::unordered_set<std::string_view> registered_sources;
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

            if (auto aidoku_hist = create_history_entry(ch, hist, m.id, m.source_id)) {
                backup.history.push_back(std::move(*aidoku_hist));
            }

            backup.chapters.push_back(to_chapter(ch, m.id, m.source_id));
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
