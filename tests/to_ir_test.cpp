#include <cstdint>
#include <print>
#include <string>
#include <utility>
#include <vector>

#include "formats/mihon/backup.hpp"
#include "formats/mihon/to_ir.hpp"
#include "ir/model.hpp"
#include "test_helpers.hpp"

namespace {

auto make_minimal_manga() -> mihon::Manga {
    mihon::Manga m{};
    m.url = "/manga/test";
    m.title = "Test Title";
    m.source = 12345;
    return m;
}

void test_basic_to_ir_conversion() {
    mihon::Backup backup{};

    // Categories with distinct order indices
    mihon::Category cat1{.name = "Reading", .order = 0, .id = 10, .flags = 0};
    mihon::Category cat2{.name = "Completed", .order = 1, .id = 20, .flags = 0};
    backup.backup_categories.push_back(std::move(cat1));
    backup.backup_categories.push_back(std::move(cat2));

    // Sources
    mihon::Source src{.name = "MangaDex", .source_id = 249857};
    backup.backup_sources.push_back(std::move(src));

    // Manga referencing category orders
    mihon::Manga m{};
    m.url = "/manga/one-piece";
    m.title = "One Piece";
    m.author = "Eiichiro Oda";
    m.artist = "Eiichiro Oda";
    m.description = "Pirate story";
    m.genre = {"Action", "Adventure"};
    m.thumbnail_url = "https://example.com/op.jpg";
    m.source = 249857;
    m.status = 1; // Ongoing
    m.viewer = 2; // RightToLeft
    m.favorite = true;
    m.date_added = 1600000000000LL; // ms
    m.update_strategy = 1;
    m.next_update = 1700000000000LL;
    m.categories = {0, 999}; // 0 is known ("Reading"), 999 is unresolved

    // Chapters
    mihon::Chapter ch{};
    ch.url = "/manga/one-piece/1";
    ch.name = "Chapter 1";
    ch.scanlator = "ScanGroup";
    ch.chapter_number = 1.0F;
    ch.date_upload = 1500000000000LL; // ms
    ch.source_order = 1;
    ch.read = true;
    ch.last_page_read = 50;
    ch.bookmark = true;
    m.chapters.push_back(std::move(ch));

    // Tracking
    mihon::Tracking trk{};
    trk.sync_id = 2; // AniList
    trk.media_id = 30013;
    trk.title = "One Piece";
    trk.last_chapter_read = 1000.0F;
    trk.score = 9.5F;
    m.tracking.push_back(std::move(trk));

    // History
    mihon::History h{};
    h.url = "/manga/one-piece/1";
    h.last_read = 1650000000000LL; // ms
    h.read_duration = 3600;
    m.history.push_back(std::move(h));

    backup.backup_manga.push_back(std::move(m));

    auto res = mihon::to_ir(std::move(backup));

    // Verify format origin
    CHECK(res.library.source_format == ir::BackupFormat::Tachiyomi);

    // Verify categories
    REQUIRE(res.library.categories.size() == 2);
    CHECK_EQ(res.library.categories[0].name, "Reading");
    CHECK_EQ(res.library.categories[0].order, 0);
    CHECK_EQ(res.library.categories[1].name, "Completed");
    CHECK_EQ(res.library.categories[1].order, 1);

    // Verify sources
    REQUIRE(res.library.sources.size() == 1);
    CHECK_EQ(res.library.sources[0].id, "249857");
    CHECK_EQ(res.library.sources[0].name, "MangaDex");
    CHECK(res.library.sources[0].format == ir::BackupFormat::Tachiyomi);

    // Verify manga
    REQUIRE(res.library.manga.size() == 1);
    const auto& out_m = res.library.manga[0];
    CHECK_EQ(out_m.id, "/manga/one-piece");
    CHECK_EQ(out_m.source_id, "249857");
    CHECK_EQ(out_m.title, "One Piece");
    REQUIRE(out_m.author.has_value());
    CHECK_EQ(*out_m.author, "Eiichiro Oda");
    REQUIRE(out_m.artist.has_value());
    CHECK_EQ(*out_m.artist, "Eiichiro Oda");
    REQUIRE(out_m.description.has_value());
    CHECK_EQ(*out_m.description, "Pirate story");
    REQUIRE(out_m.tags.size() == 2);
    CHECK_EQ(out_m.tags[0], "Action");
    CHECK_EQ(out_m.tags[1], "Adventure");
    CHECK(out_m.status == ir::PublishingStatus::Ongoing);
    CHECK(out_m.viewer == ir::Viewer::RightToLeft);
    CHECK(out_m.in_library);
    REQUIRE(out_m.date_added.has_value());
    CHECK_EQ(*out_m.date_added, 1600000000);

    // Verify resolved category names
    REQUIRE(out_m.category_names.size() == 1);
    CHECK_EQ(out_m.category_names[0], "Reading");

    // Verify issue was logged for category 999
    REQUIRE(res.issues.size() == 1);
    CHECK_EQ(res.issues[0].context, "Manga: One Piece");
    CHECK(res.issues[0].message.contains("999"));

    // Verify chapters
    REQUIRE(out_m.chapters.size() == 1);
    const auto& out_ch = out_m.chapters[0];
    CHECK_EQ(out_ch.id, "/manga/one-piece/1");
    CHECK_EQ(out_ch.title, "Chapter 1");
    REQUIRE(out_ch.scanlator.has_value());
    CHECK_EQ(*out_ch.scanlator, "ScanGroup");
    REQUIRE(out_ch.chapter_number.has_value());
    CHECK_EQ(*out_ch.chapter_number, 1.0F);
    REQUIRE(out_ch.date_uploaded.has_value());
    CHECK_EQ(*out_ch.date_uploaded, 1500000000);
    CHECK(out_ch.is_read);
    CHECK_EQ(out_ch.last_page_read, 50);
    CHECK(out_ch.is_bookmark);

    // Verify tracking
    REQUIRE(out_m.tracking.size() == 1);
    const auto& out_trk = out_m.tracking[0];
    CHECK(out_trk.tracker_service == ir::TrackerService::AniList);
    REQUIRE(out_trk.remote_id.has_value());
    CHECK_EQ(*out_trk.remote_id, "30013");
    CHECK_EQ(out_trk.title, "One Piece");
    CHECK_EQ(out_trk.last_chapter_read, 1000.0F);
    CHECK_EQ(out_trk.score, 9.5F);

    // Verify history
    REQUIRE(out_m.history.size() == 1);
    const auto& out_h = out_m.history[0];
    CHECK_EQ(out_h.chapter_id, "/manga/one-piece/1");
    REQUIRE(out_h.date_read.has_value());
    CHECK_EQ(*out_h.date_read, 1650000000);
    CHECK_EQ(out_h.read_duration, 3600);
}

void test_publishing_status_mapping() {
    struct TestCase {
        std::int32_t in;
        ir::PublishingStatus expected;
    };
    constexpr TestCase cases[] = {
        {0, ir::PublishingStatus::Unknown},
        {1, ir::PublishingStatus::Ongoing},
        {2, ir::PublishingStatus::Completed},
        {3, ir::PublishingStatus::Unknown}, // Licensed -> Unknown with issue log
        {4, ir::PublishingStatus::Completed},
        {5, ir::PublishingStatus::Cancelled},
        {6, ir::PublishingStatus::Hiatus},
        {99, ir::PublishingStatus::Unknown},
    };
    for (const auto& c : cases) {
        mihon::Backup b{};
        auto m = make_minimal_manga();
        m.status = c.in;
        b.backup_manga.push_back(std::move(m));
        auto res = mihon::to_ir(std::move(b));
        REQUIRE(!res.library.manga.empty());
        CHECK_EQ(res.library.manga[0].status, c.expected);
    }
}

void test_viewer_mapping() {
    struct TestCase {
        std::int32_t in;
        ir::Viewer expected;
    };
    constexpr TestCase cases[] = {
        {0, ir::Viewer::Default},
        {1, ir::Viewer::LeftToRight},
        {2, ir::Viewer::RightToLeft},
        {3, ir::Viewer::Vertical},
        {4, ir::Viewer::Webtoon},
        {5, ir::Viewer::Vertical},
        // With bitwise higher flags (e.g. 0x10, 0x20)
        {1 | 0x10, ir::Viewer::LeftToRight},
        {2 | 0x10, ir::Viewer::RightToLeft},
        {4 | 0x20, ir::Viewer::Webtoon},
        {6, ir::Viewer::Default},
        {7, ir::Viewer::Default},
    };
    for (const auto& c : cases) {
        mihon::Backup b{};
        auto m = make_minimal_manga();
        m.viewer_flags = c.in;
        b.backup_manga.push_back(std::move(m));
        auto res = mihon::to_ir(std::move(b));
        REQUIRE(!res.library.manga.empty());
        CHECK_EQ(res.library.manga[0].viewer, c.expected);
    }
}

void test_tracker_service_mapping() {
    struct TestCase {
        std::int32_t in;
        ir::TrackerService expected;
    };
    constexpr TestCase cases[] = {
        {0, ir::TrackerService::Unknown},
        {1, ir::TrackerService::MyAnimeList},
        {2, ir::TrackerService::AniList},
        {3, ir::TrackerService::Kitsu},
        {4, ir::TrackerService::Shikimori},
        {5, ir::TrackerService::Bangumi},
        {6, ir::TrackerService::Komga},
        {7, ir::TrackerService::MangaUpdates},
        {99, ir::TrackerService::Unknown},
    };
    for (const auto& c : cases) {
        mihon::Backup b{};
        auto m = make_minimal_manga();
        mihon::Tracking trk{};
        trk.sync_id = c.in;
        trk.title = "Tracker Test";
        m.tracking.push_back(std::move(trk));
        b.backup_manga.push_back(std::move(m));
        auto res = mihon::to_ir(std::move(b));
        REQUIRE(!res.library.manga.empty());
        REQUIRE(!res.library.manga[0].tracking.empty());
        CHECK_EQ(res.library.manga[0].tracking[0].tracker_service, c.expected);
    }
}

void test_ir_default_initializers() {
    ir::Chapter ch{};
    CHECK(!ch.lang.has_value());

    ir::HistoryEntry h{};
    CHECK(!h.date_read.has_value());

    ir::Library lib{};
    CHECK(!lib.created_at.has_value());
}

} // namespace

int main() {
    test_basic_to_ir_conversion();
    test_publishing_status_mapping();
    test_viewer_mapping();
    test_tracker_service_mapping();
    test_ir_default_initializers();

    if (test::g_failures == 0) {
        std::println("All to_ir tests passed!");
    } else {
        std::println(stderr, "{} to_ir tests failed!", test::g_failures);
    }
    return test::exit_code();
}
