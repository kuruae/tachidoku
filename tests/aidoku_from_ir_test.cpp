#include <format>
#include <glaze/glaze.hpp>
#include <limits>
#include <string>
#include <vector>

#include "formats/aidoku/backup.hpp"
#include "formats/aidoku/from_ir.hpp"
#include "ir/model.hpp"
#include "test_helpers.hpp"

namespace {

[[nodiscard]] auto
make_chapter(std::string id, float number, bool is_read = false, std::int64_t last_page = 0)
    -> ir::Chapter {
    ir::Chapter ch{};
    ch.id = std::move(id);
    ch.title = std::format("Chapter {}", number);
    ch.chapter_number = number;
    ch.source_order = static_cast<std::int64_t>(number) - 1;
    ch.is_read = is_read;
    ch.last_page_read = last_page;
    return ch;
}

[[nodiscard]] auto make_history(std::string chapter_id,
                                bool completed,
                                std::int32_t progress = 0,
                                std::optional<std::int64_t> date = std::nullopt)
    -> ir::HistoryEntry {
    ir::HistoryEntry h{};
    h.chapter_id = std::move(chapter_id);
    h.date_read = date;
    h.progress_page = progress;
    h.completed = completed;
    return h;
}

[[nodiscard]] auto make_track_item(ir::TrackerService service,
                                   std::string remote_id,
                                   std::string title) -> ir::TrackItem {
    ir::TrackItem trk{};
    trk.tracker_service = service;
    trk.remote_id = std::move(remote_id);
    trk.title = std::move(title);
    return trk;
}

void test_empty_library() {
    ir::Library lib{};
    lib.created_at = 1700000000;
    lib.name = "My Library";
    lib.version = "1.0.0";

    auto res = aidoku::from_ir(std::move(lib));
    CHECK(res.issues.empty());
    CHECK_EQ(res.backup.date, 1700000000);
    CHECK(res.backup.name.has_value());
    CHECK_EQ(*res.backup.name, "My Library");
    CHECK_EQ(res.backup.version, "1.0.0");
    CHECK(res.backup.manga.empty());
    CHECK(res.backup.library.empty());
    CHECK(res.backup.chapters.empty());
    CHECK(res.backup.history.empty());
    CHECK(res.backup.categories.empty());
    CHECK(res.backup.sources.empty());
    CHECK(res.backup.track_items.empty());
}

void test_manga_and_library_mapping() {
    ir::Library lib{};
    lib.categories.push_back({.name = "Favorites", .order = 0});
    lib.categories.push_back({.name = "Reading", .order = 1});

    ir::Manga m1{};
    m1.id = "manga-1";
    m1.source_id = "multi.mangadex";
    m1.title = "Frieren";
    m1.author = "Yamada Kanehito";
    m1.artist = "Abe Tsukasa";
    m1.description = "Elf adventure";
    m1.tags = {"Fantasy", "Drama"};
    m1.cover_url = "https://example.com/cover1.jpg";
    m1.status = ir::PublishingStatus::Ongoing;
    m1.viewer = ir::Viewer::RightToLeft;
    m1.in_library = true;
    m1.date_added = 1650000000;
    m1.category_names = {"Favorites", "Reading"};

    ir::Manga m2{};
    m2.id = "manga-2";
    m2.source_id = "en.asurascans";
    m2.title = "Solo Leveling";
    m2.status = ir::PublishingStatus::Completed;
    m2.viewer = ir::Viewer::Webtoon;
    m2.in_library = false;

    lib.manga.push_back(std::move(m1));
    lib.manga.push_back(std::move(m2));

    auto res = aidoku::from_ir(std::move(lib));
    CHECK(res.issues.empty());

    CHECK_EQ(res.backup.categories.size(), 2u);
    CHECK_EQ(res.backup.categories[0], "Favorites");
    CHECK_EQ(res.backup.categories[1], "Reading");

    CHECK_EQ(res.backup.sources.size(), 2u);
    CHECK_EQ(res.backup.sources[0], "multi.mangadex");
    CHECK_EQ(res.backup.sources[1], "en.asurascans");

    CHECK_EQ(res.backup.manga.size(), 2u);
    const auto& am1 = res.backup.manga[0];
    CHECK_EQ(am1.id, "manga-1");
    CHECK_EQ(am1.source_id, "multi.mangadex");
    CHECK_EQ(am1.title, "Frieren");
    CHECK_EQ(am1.author.value_or(""), "Yamada Kanehito");
    CHECK_EQ(am1.artist.value_or(""), "Abe Tsukasa");
    CHECK_EQ(am1.desc.value_or(""), "Elf adventure");
    CHECK(am1.tags.has_value());
    CHECK_EQ(am1.tags->size(), 2u);
    CHECK_EQ(am1.cover.value_or(""), "https://example.com/cover1.jpg");
    CHECK_EQ(am1.status, static_cast<std::int32_t>(aidoku::MangaStatus::Ongoing));
    CHECK_EQ(am1.viewer, static_cast<std::int32_t>(aidoku::MangaViewer::RTL));
    CHECK_EQ(am1.nsfw, 0);

    const auto& am2 = res.backup.manga[1];
    CHECK_EQ(am2.id, "manga-2");
    CHECK_EQ(am2.source_id, "en.asurascans");
    CHECK_EQ(am2.status, static_cast<std::int32_t>(aidoku::MangaStatus::Completed));
    CHECK_EQ(am2.viewer, static_cast<std::int32_t>(aidoku::MangaViewer::Scroll));
    CHECK_EQ(am2.nsfw, 0);

    CHECK_EQ(res.backup.library.size(), 1u);
    const auto& lib_entry = res.backup.library[0];
    CHECK_EQ(lib_entry.manga_id, "manga-1");
    CHECK_EQ(lib_entry.source_id, "multi.mangadex");
    CHECK_EQ(lib_entry.date_added, 1650000000);
    CHECK_EQ(lib_entry.categories.size(), 2u);
    CHECK_EQ(lib_entry.categories[0], "Favorites");
    CHECK_EQ(lib_entry.categories[1], "Reading");
}

void test_chapter_and_history_synthesis() {
    ir::Library lib{};

    ir::Manga m{};
    m.id = "manga-1";
    m.source_id = "multi.mangadex";
    m.title = "Frieren";
    m.in_library = true;

    // Ch1: Read with history
    m.chapters.push_back(make_chapter("ch-1", 1.0f, true, 25));
    m.history.push_back(make_history("ch-1", true, 25, 1620000000));

    // Ch2: Read without history
    m.chapters.push_back(make_chapter("ch-2", 2.0f, true, 20));

    // Ch3: In-progress unread with history
    m.chapters.push_back(make_chapter("ch-3", 3.0f, false, 10));
    m.history.push_back(make_history("ch-3", false, 10, 1630000000));

    // Ch4: Unread without history
    m.chapters.push_back(make_chapter("ch-4", 4.0f, false, 0));

    lib.manga.push_back(std::move(m));

    auto res = aidoku::from_ir(std::move(lib));
    CHECK(res.issues.empty());

    CHECK_EQ(res.backup.chapters.size(), 4u);
    CHECK_EQ(res.backup.chapters[0].id, "ch-1");
    CHECK_EQ(res.backup.chapters[1].id, "ch-2");
    CHECK_EQ(res.backup.chapters[2].id, "ch-3");
    CHECK_EQ(res.backup.chapters[3].id, "ch-4");

    CHECK_EQ(res.backup.history.size(), 3u);
    CHECK_EQ(res.backup.history[0].chapter_id, "ch-1");
    CHECK_EQ(res.backup.history[0].completed, true);
    CHECK_EQ(res.backup.history[0].progress.value_or(0), 25);
    CHECK_EQ(res.backup.history[0].date_read, 1620000000);

    CHECK_EQ(res.backup.history[1].chapter_id, "ch-2");
    CHECK_EQ(res.backup.history[1].completed, true);
    CHECK_EQ(res.backup.history[1].progress.value_or(0), 20);
    CHECK_EQ(res.backup.history[1].date_read, 0);

    CHECK_EQ(res.backup.history[2].chapter_id, "ch-3");
    CHECK_EQ(res.backup.history[2].completed, false);
    CHECK_EQ(res.backup.history[2].progress.value_or(0), 10);
    CHECK_EQ(res.backup.history[2].date_read, 1630000000);

    CHECK_EQ(res.backup.library.size(), 1u);
    CHECK(res.backup.library[0].last_read.has_value());
    CHECK_EQ(*res.backup.library[0].last_read, 1630000000);
}

void test_tracker_mapping() {
    ir::Library lib{};

    ir::Manga m{};
    m.id = "manga-1";
    m.source_id = "multi.mangadex";
    m.title = "Frieren";

    m.tracking.push_back(
        make_track_item(ir::TrackerService::MyAnimeList, "12345", "Sousou no Frieren"));
    m.tracking.push_back(make_track_item(ir::TrackerService::AniList, "67890", "Frieren"));
    m.tracking.push_back(make_track_item(ir::TrackerService::Kitsu, "999", "Frieren Kitsu"));

    lib.manga.push_back(std::move(m));

    auto res = aidoku::from_ir(std::move(lib));

    CHECK_EQ(res.issues.size(), 1u);
    CHECK(res.issues[0].message.find("Kitsu") != std::string::npos);

    CHECK_EQ(res.backup.track_items.size(), 2u);
    CHECK_EQ(res.backup.track_items[0].tracker_id, "myanimelist");
    CHECK_EQ(res.backup.track_items[0].id, "12345");
    CHECK_EQ(res.backup.track_items[0].manga_id, "manga-1");
    CHECK_EQ(res.backup.track_items[1].tracker_id, "anilist");
    CHECK_EQ(res.backup.track_items[1].id, "67890");
}

void test_full_glaze_json_serialization() {
    ir::Library lib{};
    lib.created_at = 1730000000;
    lib.name = "Glaze Test";
    lib.version = "1.0.0";
    lib.categories.push_back({.name = "Action", .order = 0});

    ir::Manga m{};
    m.id = "manga-alpha";
    m.source_id = "multi.mangadex";
    m.title = "Test Alpha";
    m.in_library = true;
    m.category_names = {"Action"};
    m.chapters.push_back(make_chapter("ch-1", 1.0f, true, 10));
    m.history.push_back(make_history("ch-1", true, 10, 1720000000));
    lib.manga.push_back(std::move(m));

    auto res = aidoku::from_ir(std::move(lib));
    CHECK(res.issues.empty());

    std::string json_str;
    auto ec = glz::write_json(res.backup, json_str);
    CHECK(!ec);
    CHECK(!json_str.empty());

    aidoku::Backup parsed{};
    auto parse_ec = glz::read_json(parsed, json_str);
    CHECK(!parse_ec);
    CHECK_EQ(parsed.date, 1730000000);
    CHECK_EQ(parsed.name.value_or(""), "Glaze Test");
    CHECK_EQ(parsed.version, "1.0.0");
    CHECK_EQ(parsed.categories.size(), 1u);
    CHECK_EQ(parsed.categories[0], "Action");
    CHECK_EQ(parsed.manga.size(), 1u);
    CHECK_EQ(parsed.manga[0].id, "manga-alpha");
    CHECK_EQ(parsed.chapters.size(), 1u);
    CHECK_EQ(parsed.chapters[0].id, "ch-1");
    CHECK_EQ(parsed.history.size(), 1u);
    CHECK_EQ(parsed.history[0].chapter_id, "ch-1");
    CHECK_EQ(parsed.history[0].completed, true);
}

void test_content_rating_mapping() {
    ir::Library lib{};

    ir::Manga m_adult{};
    m_adult.id = "m1";
    m_adult.source_id = "multi.mangadex";
    m_adult.title = "Adult Title";
    m_adult.content_rating = ir::ContentRating::Nsfw;
    lib.manga.push_back(std::move(m_adult));

    ir::Manga m_ecchi{};
    m_ecchi.id = "m2";
    m_ecchi.source_id = "multi.mangadex";
    m_ecchi.title = "Ecchi Title";
    m_ecchi.content_rating = ir::ContentRating::Suggestive;
    lib.manga.push_back(std::move(m_ecchi));

    ir::Manga m_safe{};
    m_safe.id = "m3";
    m_safe.source_id = "multi.mangadex";
    m_safe.title = "Safe Title";
    m_safe.content_rating = ir::ContentRating::Safe;
    lib.manga.push_back(std::move(m_safe));

    auto res = aidoku::from_ir(std::move(lib));
    CHECK_EQ(res.backup.manga.size(), 3u);
    CHECK_EQ(res.backup.manga[0].nsfw, 2);
    CHECK_EQ(res.backup.manga[1].nsfw, 1);
    CHECK_EQ(res.backup.manga[2].nsfw, 0);
}

void test_deterministic_timestamp() {
    ir::Library lib{};
    auto res = aidoku::from_ir(std::move(lib));
    CHECK_EQ(res.backup.date, 0);
}

void test_checked_narrowing() {
    ir::Library lib{};
    ir::Manga m{};
    m.id = "m1";
    m.source_id = "multi.mangadex";

    ir::Chapter ch1{};
    ch1.id = "ch1";
    ch1.source_order = 3'000'000'000LL;
    ch1.last_page_read = 4'000'000'000LL;

    ir::Chapter ch2{};
    ch2.id = "ch2";
    ch2.source_order = -3'000'000'000LL;

    m.chapters.push_back(std::move(ch1));
    m.chapters.push_back(std::move(ch2));
    lib.manga.push_back(std::move(m));

    auto res = aidoku::from_ir(std::move(lib));
    CHECK_EQ(res.backup.chapters.size(), 2u);
    CHECK_EQ(res.backup.chapters[0].source_order, std::numeric_limits<std::int32_t>::max());
    CHECK_EQ(res.backup.chapters[1].source_order, std::numeric_limits<std::int32_t>::min());

    CHECK_EQ(res.backup.history.size(), 1u);
    CHECK(res.backup.history[0].progress.has_value());
    CHECK_EQ(*res.backup.history[0].progress, std::numeric_limits<std::int32_t>::max());

    CHECK_EQ(res.issues.size(), 3u);
}

} // namespace

auto main() -> int {
    test_empty_library();
    test_manga_and_library_mapping();
    test_content_rating_mapping();
    test_deterministic_timestamp();
    test_checked_narrowing();
    test_chapter_and_history_synthesis();
    test_tracker_mapping();
    test_full_glaze_json_serialization();

    if (test::exit_code() == 0) {
        std::println("All aidoku from_ir tests passed!");
    }
    return test::exit_code();
}
