#include <cmath>
#include <cstddef>
#include <cstdint>
#include <print>
#include <span>
#include <string>
#include <vector>

#include "formats/mihon/backup.hpp"
#include "pb/wire.hpp"

namespace {

int g_failures = 0;

#define REQUIRE(cond)                                                                              \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::println(                                                                          \
                stderr, "FAIL (FATAL): {}:{} - REQUIRE({}) failed", __FILE__, __LINE__, #cond);    \
            ++g_failures;                                                                          \
            return;                                                                                \
        }                                                                                          \
    } while (0)

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::println(stderr, "FAIL: {}:{} - CHECK({}) failed", __FILE__, __LINE__, #cond);     \
            ++g_failures;                                                                          \
        }                                                                                          \
    } while (0)

#define CHECK_EQ(actual, expected)                                                                 \
    do {                                                                                           \
        auto _a = (actual);                                                                        \
        auto _e = (expected);                                                                      \
        if (_a != _e) {                                                                            \
            std::println(                                                                          \
                stderr, "FAIL: {}:{} - {} != {}", __FILE__, __LINE__, #actual, #expected);         \
            ++g_failures;                                                                          \
        }                                                                                          \
    } while (0)

// Helpers to encode protobuf wire items for test fixtures
void encode_varint(std::vector<std::byte>& out, std::uint64_t val) {
    while (val >= 0x80) {
        out.push_back(static_cast<std::byte>((val & 0x7F) | 0x80));
        val >>= 7;
    }
    out.push_back(static_cast<std::byte>(val & 0x7F));
}

void encode_tag(std::vector<std::byte>& out, std::uint32_t field_number, pb::WireType wire) {
    encode_varint(
        out, (static_cast<std::uint64_t>(field_number) << 3) | static_cast<std::uint64_t>(wire));
}

void encode_string_field(std::vector<std::byte>& out,
                         std::uint32_t field_num,
                         std::string_view str) {
    encode_tag(out, field_num, pb::WireType::LengthDelimited);
    encode_varint(out, str.size());
    for (char c : str) {
        out.push_back(static_cast<std::byte>(c));
    }
}

void encode_varint_field(std::vector<std::byte>& out, std::uint32_t field_num, std::uint64_t val) {
    encode_tag(out, field_num, pb::WireType::Varint);
    encode_varint(out, val);
}

void encode_fixed32_field(std::vector<std::byte>& out, std::uint32_t field_num, float val) {
    encode_tag(out, field_num, pb::WireType::Fixed32);
    auto raw = std::bit_cast<std::uint32_t>(val);
    out.push_back(static_cast<std::byte>(raw & 0xFF));
    out.push_back(static_cast<std::byte>((raw >> 8) & 0xFF));
    out.push_back(static_cast<std::byte>((raw >> 16) & 0xFF));
    out.push_back(static_cast<std::byte>((raw >> 24) & 0xFF));
}

void encode_submessage_field(std::vector<std::byte>& out,
                             std::uint32_t field_num,
                             std::span<const std::byte> sub) {
    encode_tag(out, field_num, pb::WireType::LengthDelimited);
    encode_varint(out, sub.size());
    out.insert(out.end(), sub.begin(), sub.end());
}

// Helper to wrap a Manga wire buffer into a top-level Backup message (field 1)
auto wrap_manga_in_backup(std::span<const std::byte> manga_wire) -> std::vector<std::byte> {
    std::vector<std::byte> backup_wire;
    encode_submessage_field(backup_wire, 1, manga_wire);
    return backup_wire;
}

void test_chapter_parser() {
    std::vector<std::byte> ch_wire;
    encode_string_field(ch_wire, 1, "/chapter/1");
    encode_string_field(ch_wire, 2, "Chapter 1");
    encode_string_field(ch_wire, 3, "ScanGroup");
    encode_varint_field(ch_wire, 4, 1);     // read = true
    encode_varint_field(ch_wire, 5, 1);     // bookmark = true
    encode_varint_field(ch_wire, 6, 42);    // last_page_read = 42
    encode_varint_field(ch_wire, 7, 1000);  // date_fetch
    encode_varint_field(ch_wire, 8, 2000);  // date_upload
    encode_fixed32_field(ch_wire, 9, 1.5F); // chapter_number
    encode_varint_field(ch_wire, 10, 5);    // source_order
    // field 11 & 12 are skipped/unknown legacy fields
    encode_varint_field(ch_wire, 11, 9999);
    // field 13: memo blob
    encode_string_field(ch_wire, 13, "test_memo");

    std::vector<std::byte> manga_wire;
    encode_string_field(manga_wire, 2, "/manga/ch_test");
    encode_submessage_field(manga_wire, 16, ch_wire);

    auto b = mihon::parse_backup(wrap_manga_in_backup(manga_wire));
    REQUIRE(b.has_value());
    REQUIRE(b->backup_manga.size() == 1);
    REQUIRE(b->backup_manga[0].chapters.size() == 1);

    const auto& ch = b->backup_manga[0].chapters[0];
    CHECK_EQ(ch.url, "/chapter/1");
    CHECK_EQ(ch.name, "Chapter 1");
    REQUIRE(ch.scanlator.has_value());
    CHECK_EQ(*ch.scanlator, "ScanGroup");
    CHECK_EQ(ch.read, true);
    CHECK_EQ(ch.bookmark, true);
    CHECK_EQ(ch.last_page_read, 42);
    CHECK_EQ(ch.date_fetch, 1000);
    CHECK_EQ(ch.date_upload, 2000);
    CHECK_EQ(ch.chapter_number, 1.5F);
    CHECK_EQ(ch.source_order, 5);
    CHECK_EQ(ch.memo.size(), std::size_t{9});
}

void test_tracking_parser() {
    std::vector<std::byte> trk_wire;
    encode_varint_field(trk_wire, 1, 10);                     // sync_id
    encode_varint_field(trk_wire, 2, 200);                    // library_id
    encode_varint_field(trk_wire, 3, 30);                     // media_id_int
    encode_string_field(trk_wire, 4, "https://anilist.co/1"); // tracking_url
    encode_string_field(trk_wire, 5, "My Tracked Manga");     // title
    encode_fixed32_field(trk_wire, 6, 12.0F);                 // last_chapter_read
    encode_varint_field(trk_wire, 7, 50);                     // total_chapters
    encode_fixed32_field(trk_wire, 8, 8.5F);                  // score
    encode_varint_field(trk_wire, 9, 2);                      // status
    encode_varint_field(trk_wire, 10, 1600000000);            // started_reading_date
    encode_varint_field(trk_wire, 11, 1700000000);            // finished_reading_date
    encode_varint_field(trk_wire, 12, 1);                     // is_private
    encode_varint_field(trk_wire, 100, 123456789);            // media_id

    std::vector<std::byte> manga_wire;
    encode_string_field(manga_wire, 2, "/manga/trk_test");
    encode_submessage_field(manga_wire, 18, trk_wire);

    auto b = mihon::parse_backup(wrap_manga_in_backup(manga_wire));
    REQUIRE(b.has_value());
    REQUIRE(b->backup_manga.size() == 1);
    REQUIRE(b->backup_manga[0].tracking.size() == 1);

    const auto& trk = b->backup_manga[0].tracking[0];
    CHECK_EQ(trk.sync_id, 10);
    CHECK_EQ(trk.library_id, 200);
    CHECK_EQ(trk.media_id_int, 30);
    CHECK_EQ(trk.tracking_url, "https://anilist.co/1");
    CHECK_EQ(trk.title, "My Tracked Manga");
    CHECK_EQ(trk.last_chapter_read, 12.0F);
    CHECK_EQ(trk.total_chapters, 50);
    CHECK_EQ(trk.score, 8.5F);
    CHECK_EQ(trk.status, 2);
    CHECK_EQ(trk.started_reading_date, 1600000000);
    CHECK_EQ(trk.finished_reading_date, 1700000000);
    CHECK_EQ(trk.is_private, true);
    CHECK_EQ(trk.media_id, 123456789);
}

void test_history_parser() {
    std::vector<std::byte> hist_wire;
    encode_string_field(hist_wire, 1, "/chapter/123");
    encode_varint_field(hist_wire, 2, 1700001234);
    encode_varint_field(hist_wire, 3, 300);

    std::vector<std::byte> manga_wire;
    encode_string_field(manga_wire, 2, "/manga/hist_test");
    encode_submessage_field(manga_wire, 104, hist_wire);

    auto b = mihon::parse_backup(wrap_manga_in_backup(manga_wire));
    REQUIRE(b.has_value());
    REQUIRE(b->backup_manga.size() == 1);
    REQUIRE(b->backup_manga[0].history.size() == 1);

    const auto& h = b->backup_manga[0].history[0];
    CHECK_EQ(h.url, "/chapter/123");
    CHECK_EQ(h.last_read, 1700001234);
    CHECK_EQ(h.read_duration, 300);
}

void test_category_and_source_parser() {
    // Category
    {
        std::vector<std::byte> cat_wire;
        encode_string_field(cat_wire, 1, "Reading");
        encode_varint_field(cat_wire, 2, 1);
        encode_varint_field(cat_wire, 3, 42);
        encode_varint_field(cat_wire, 100, 7);

        std::vector<std::byte> backup_wire;
        encode_submessage_field(backup_wire, 2, cat_wire);

        auto b = mihon::parse_backup(backup_wire);
        REQUIRE(b.has_value());
        REQUIRE(b->backup_categories.size() == 1);

        const auto& cat = b->backup_categories[0];
        CHECK_EQ(cat.name, "Reading");
        CHECK_EQ(cat.order, 1);
        CHECK_EQ(cat.id, 42);
        CHECK_EQ(cat.flags, 7);
    }
    // Source
    {
        std::vector<std::byte> src_wire;
        encode_string_field(src_wire, 1, "MangaDex");
        encode_varint_field(src_wire, 2, 249857);

        std::vector<std::byte> backup_wire;
        encode_submessage_field(backup_wire, 101, src_wire);

        auto b = mihon::parse_backup(backup_wire);
        REQUIRE(b.has_value());
        REQUIRE(b->backup_sources.size() == 1);

        const auto& src = b->backup_sources[0];
        CHECK_EQ(src.name, "MangaDex");
        CHECK_EQ(src.source_id, 249857);
    }
}

void test_manga_parser_full() {
    // Prepare a sub-chapter
    std::vector<std::byte> ch_wire;
    encode_string_field(ch_wire, 1, "/ch/1");
    encode_string_field(ch_wire, 2, "Ch 1");

    // Prepare a sub-tracking
    std::vector<std::byte> trk_wire;
    encode_varint_field(trk_wire, 1, 1);
    encode_string_field(trk_wire, 5, "Tracked");

    // Prepare a sub-history
    std::vector<std::byte> hist_wire;
    encode_string_field(hist_wire, 1, "/ch/1");
    encode_varint_field(hist_wire, 2, 55555);

    // Build Manga wire
    std::vector<std::byte> wire;
    encode_varint_field(wire, 1, 12345);                       // source
    encode_string_field(wire, 2, "/manga/abc");                // url
    encode_string_field(wire, 3, "One Piece");                 // title
    encode_string_field(wire, 4, "Eiichiro Oda");              // artist
    encode_string_field(wire, 5, "Eiichiro Oda");              // author
    encode_string_field(wire, 6, "Pirates adventure");         // description
    encode_string_field(wire, 7, "Action");                    // genre[0]
    encode_string_field(wire, 7, "Adventure");                 // genre[1]
    encode_varint_field(wire, 8, 1);                           // status
    encode_string_field(wire, 9, "https://example.com/c.jpg"); // thumbnail_url
    encode_varint_field(wire, 13, 100);                        // date_added
    encode_varint_field(wire, 14, 2);                          // viewer
    encode_submessage_field(wire, 16, ch_wire);                // chapters[0]

    // Packed categories = 17 (LengthDelimited with varints 10, 20)
    {
        std::vector<std::byte> packed_cats;
        encode_varint(packed_cats, 10);
        encode_varint(packed_cats, 20);
        encode_submessage_field(wire, 17, packed_cats);
    }
    // Unpacked category = 17 (Varint 30)
    encode_varint_field(wire, 17, 30);

    encode_submessage_field(wire, 18, trk_wire);    // tracking[0]
    encode_varint_field(wire, 100, 0);              // favorite = false
    encode_varint_field(wire, 101, 16);             // chapter_flags
    encode_varint_field(wire, 103, 3);              // viewer_flags
    encode_submessage_field(wire, 104, hist_wire);  // history[0]
    encode_varint_field(wire, 105, 1);              // update_strategy = ONLY_FETCH_ONCE
    encode_varint_field(wire, 106, 999);            // last_modified_at
    encode_varint_field(wire, 107, 888);            // favorite_modified_at
    encode_string_field(wire, 108, "BadScanlator"); // excluded_scanlators[0]
    encode_varint_field(wire, 109, 777);            // version
    encode_string_field(wire, 110, "Great read");   // notes
    encode_varint_field(wire, 111, 1);              // initialized = true
    encode_string_field(wire, 112, "blob_data");    // memo
    encode_varint_field(wire, 113, 2000000000);     // next_update

    // Unknown field 999 to test forward compatibility
    encode_string_field(wire, 999, "unknown");

    auto b = mihon::parse_backup(wrap_manga_in_backup(wire));
    REQUIRE(b.has_value());
    REQUIRE(b->backup_manga.size() == 1);

    const auto& m = b->backup_manga[0];
    CHECK_EQ(m.source, 12345);
    CHECK_EQ(m.url, "/manga/abc");
    CHECK_EQ(m.title, "One Piece");
    REQUIRE(m.artist.has_value());
    CHECK_EQ(*m.artist, "Eiichiro Oda");
    REQUIRE(m.author.has_value());
    CHECK_EQ(*m.author, "Eiichiro Oda");
    REQUIRE(m.description.has_value());
    CHECK_EQ(*m.description, "Pirates adventure");
    REQUIRE(m.genre.size() == 2);
    CHECK_EQ(m.genre[0], "Action");
    CHECK_EQ(m.genre[1], "Adventure");
    CHECK_EQ(m.status, 1);
    REQUIRE(m.thumbnail_url.has_value());
    CHECK_EQ(*m.thumbnail_url, "https://example.com/c.jpg");
    CHECK_EQ(m.date_added, 100);
    CHECK_EQ(m.viewer, 2);

    REQUIRE(m.chapters.size() == 1);
    CHECK_EQ(m.chapters[0].url, "/ch/1");
    CHECK_EQ(m.chapters[0].name, "Ch 1");

    REQUIRE(m.categories.size() == 3);
    CHECK_EQ(m.categories[0], 10);
    CHECK_EQ(m.categories[1], 20);
    CHECK_EQ(m.categories[2], 30);

    REQUIRE(m.tracking.size() == 1);
    CHECK_EQ(m.tracking[0].sync_id, 1);
    CHECK_EQ(m.tracking[0].title, "Tracked");

    CHECK_EQ(m.favorite, false);
    CHECK_EQ(m.chapter_flags, 16);
    REQUIRE(m.viewer_flags.has_value());
    CHECK_EQ(*m.viewer_flags, 3);

    REQUIRE(m.history.size() == 1);
    CHECK_EQ(m.history[0].url, "/ch/1");
    CHECK_EQ(m.history[0].last_read, 55555);

    CHECK_EQ(m.update_strategy, 1);
    REQUIRE(m.last_modified_at.has_value());
    CHECK_EQ(*m.last_modified_at, 999);
    REQUIRE(m.favorite_modified_at.has_value());
    CHECK_EQ(*m.favorite_modified_at, 888);

    REQUIRE(m.excluded_scanlators.size() == 1);
    CHECK_EQ(m.excluded_scanlators[0], "BadScanlator");

    REQUIRE(m.version.has_value());
    CHECK_EQ(*m.version, 777);

    CHECK_EQ(m.notes, "Great read");
    CHECK_EQ(m.initialized, true);
    CHECK_EQ(m.memo.size(), std::size_t{9});
    CHECK_EQ(m.next_update, 2000000000);
}

void test_backup_root_parser() {
    std::vector<std::byte> manga_wire;
    encode_string_field(manga_wire, 2, "/manga/1");
    encode_string_field(manga_wire, 3, "Gintama");

    std::vector<std::byte> cat_wire;
    encode_string_field(cat_wire, 1, "Completed");
    encode_varint_field(cat_wire, 3, 99);

    std::vector<std::byte> src_wire;
    encode_string_field(src_wire, 1, "MangaSee");
    encode_varint_field(src_wire, 2, 1001);

    std::vector<std::byte> backup_wire;
    encode_submessage_field(backup_wire, 1, manga_wire);
    encode_submessage_field(backup_wire, 2, cat_wire);
    encode_submessage_field(backup_wire, 101, src_wire);

    auto b = mihon::parse_backup(backup_wire);
    REQUIRE(b.has_value());
    REQUIRE(b->backup_manga.size() == 1);
    CHECK_EQ(b->backup_manga[0].url, "/manga/1");
    CHECK_EQ(b->backup_manga[0].title, "Gintama");

    REQUIRE(b->backup_categories.size() == 1);
    CHECK_EQ(b->backup_categories[0].name, "Completed");
    CHECK_EQ(b->backup_categories[0].id, 99);

    REQUIRE(b->backup_sources.size() == 1);
    CHECK_EQ(b->backup_sources[0].name, "MangaSee");
    CHECK_EQ(b->backup_sources[0].source_id, 1001);
}

} // namespace

int main() {
    test_chapter_parser();
    test_tracking_parser();
    test_history_parser();
    test_category_and_source_parser();
    test_manga_parser_full();
    test_backup_root_parser();

    if (g_failures == 0) {
        std::println("All mihon backup tests passed!");
    } else {
        std::println(stderr, "{} tests failed!", g_failures);
    }
    return g_failures;
}
