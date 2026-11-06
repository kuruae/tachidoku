#include <glaze/glaze.hpp>
#include <string>
#include <string_view>

#include "formats/aidoku/backup.hpp"
#include "test_helpers.hpp"

namespace {

void test_empty_backup_roundtrip() {
    aidoku::Backup backup{};
    backup.date = 1700000000;
    backup.version = "0.0.1";
    backup.name = "Test Backup";

    std::string json{};
    auto write_err = glz::write_json(backup, json);
    CHECK(!write_err);
    CHECK(json.find("\"version\":\"0.0.1\"") != std::string::npos);
    CHECK(json.find("\"date\":1700000000") != std::string::npos);
    CHECK(json.find("\"name\":\"Test Backup\"") != std::string::npos);

    aidoku::Backup parsed{};
    auto read_err = glz::read_json(parsed, json);
    CHECK(!read_err);
    CHECK_EQ(parsed.version, "0.0.1");
    CHECK_EQ(parsed.date, 1700000000);
    CHECK(parsed.name.has_value());
    CHECK_EQ(*parsed.name, "Test Backup");
    CHECK(parsed.library.empty());
    CHECK(parsed.manga.empty());
}

void test_full_backup_roundtrip() {
    aidoku::Backup backup{};
    backup.date = 1730000000;
    backup.version = "0.1.0";
    backup.sources = {"multi.mangadex", "en.asurascans"};
    backup.categories = {"Reading", "Completed"};

    // Manga
    aidoku::Manga manga{};
    manga.id = "32d76d19-8a05-4db0-9fc2-e0b0648fe9d0";
    manga.source_id = "multi.mangadex";
    manga.title = "Frieren";
    manga.author = "Yamada Kanehito";
    manga.artist = "Abe Tsukasa";
    manga.desc = "The adventure is over but life goes on for an elf mage...";
    manga.tags = std::vector<std::string>{"Adventure", "Fantasy", "Drama"};
    manga.cover = "https://mangadex.org/covers/123.jpg";
    manga.url = "/manga/32d76d19-8a05-4db0-9fc2-e0b0648fe9d0";
    manga.status = 1; // Ongoing
    manga.nsfw = 0;
    manga.viewer = 1; // RTL
    backup.manga.push_back(manga);

    // Chapter
    aidoku::Chapter chapter{};
    chapter.source_id = "multi.mangadex";
    chapter.manga_id = manga.id;
    chapter.id = "c1b2c3d4";
    chapter.title = "Chapter 1";
    chapter.scanlator = "Kirei Cake";
    chapter.lang = "en";
    chapter.chapter = 1.0f;
    chapter.volume = 1.0f;
    chapter.date_uploaded = 1600000000;
    chapter.source_order = 0;
    backup.chapters.push_back(chapter);

    // Library
    aidoku::Library lib_entry{};
    lib_entry.manga_id = manga.id;
    lib_entry.source_id = manga.source_id;
    lib_entry.date_added = 1690000000;
    lib_entry.last_opened = 1729000000;
    lib_entry.last_updated = 1729500000;
    lib_entry.last_read = 1729900000;
    lib_entry.categories = {"Reading"};
    backup.library.push_back(lib_entry);

    // History
    aidoku::History hist{};
    hist.manga_id = manga.id;
    hist.chapter_id = chapter.id;
    hist.source_id = manga.source_id;
    hist.completed = true;
    hist.progress = 42;
    hist.total = 42;
    hist.date_read = 1729900000;
    backup.history.push_back(hist);

    // TrackItem
    aidoku::TrackItem track{};
    track.id = "12345";
    track.tracker_id = "myanimelist";
    track.manga_id = manga.id;
    track.source_id = manga.source_id;
    track.title = "Sousou no Frieren";
    backup.track_items.push_back(track);

    std::string json{};
    auto write_err = glz::write_json(backup, json);
    CHECK(!write_err);

    // Verify key fields are camelCased as expected by Aidoku
    CHECK(json.find("\"lastOpened\"") != std::string::npos);
    CHECK(json.find("\"lastUpdated\"") != std::string::npos);
    CHECK(json.find("\"lastRead\"") != std::string::npos);
    CHECK(json.find("\"dateAdded\"") != std::string::npos);
    CHECK(json.find("\"mangaId\"") != std::string::npos);
    CHECK(json.find("\"sourceId\"") != std::string::npos);
    CHECK(json.find("\"dateUploaded\"") != std::string::npos);
    CHECK(json.find("\"sourceOrder\"") != std::string::npos);
    CHECK(json.find("\"dateRead\"") != std::string::npos);
    CHECK(json.find("\"trackerId\"") != std::string::npos);
    CHECK(json.find("\"trackItems\"") != std::string::npos);

    aidoku::Backup parsed{};
    auto read_err = glz::read_json(parsed, json);
    CHECK(!read_err);

    CHECK_EQ(parsed.version, "0.1.0");
    CHECK_EQ(parsed.date, 1730000000);
    CHECK_EQ(parsed.sources.size(), 2u);
    CHECK_EQ(parsed.categories.size(), 2u);
    CHECK_EQ(parsed.categories[0], "Reading");

    CHECK_EQ(parsed.manga.size(), 1u);
    const auto& m = parsed.manga[0];
    CHECK_EQ(m.id, manga.id);
    CHECK_EQ(m.source_id, "multi.mangadex");
    CHECK_EQ(m.title, "Frieren");
    CHECK(m.author.has_value());
    CHECK_EQ(*m.author, "Yamada Kanehito");
    CHECK(m.tags.has_value());
    CHECK_EQ(m.tags->size(), 3u);
    CHECK_EQ((*m.tags)[0], "Adventure");
    CHECK_EQ(m.status, 1);
    CHECK_EQ(m.viewer, 1);

    CHECK_EQ(parsed.chapters.size(), 1u);
    const auto& c = parsed.chapters[0];
    CHECK_EQ(c.id, "c1b2c3d4");
    CHECK_EQ(c.lang, "en");
    CHECK(c.chapter.has_value());
    CHECK_EQ(*c.chapter, 1.0f);
    CHECK(c.date_uploaded.has_value());
    CHECK_EQ(*c.date_uploaded, 1600000000);

    CHECK_EQ(parsed.library.size(), 1u);
    const auto& l = parsed.library[0];
    CHECK_EQ(l.manga_id, manga.id);
    CHECK_EQ(l.date_added, 1690000000);
    CHECK(l.last_read.has_value());
    CHECK_EQ(*l.last_read, 1729900000);
    CHECK_EQ(l.categories.size(), 1u);
    CHECK_EQ(l.categories[0], "Reading");

    CHECK_EQ(parsed.history.size(), 1u);
    const auto& h = parsed.history[0];
    CHECK_EQ(h.completed, true);
    CHECK(h.progress.has_value());
    CHECK_EQ(*h.progress, 42);

    CHECK_EQ(parsed.track_items.size(), 1u);
    const auto& t = parsed.track_items[0];
    CHECK_EQ(t.tracker_id, "myanimelist");
    CHECK_EQ(t.id, "12345");
}

} // namespace

auto main() -> int {
    test_empty_backup_roundtrip();
    test_full_backup_roundtrip();
    if (test::exit_code() == 0) {
        std::println("All aidoku backup tests passed!");
    }
    return test::exit_code();
}
