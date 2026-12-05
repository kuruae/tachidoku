#include <cstdint>
#include <string>
#include <vector>

#include "formats/aidoku/backup.hpp"
#include "formats/aidoku/from_ir.hpp"
#include "ir/model.hpp"
#include "test_helpers.hpp"
#include "transform/normalize.hpp"
#include "transform/source_registry.hpp"

namespace {

[[nodiscard]] auto make_source(std::string id, std::string name) -> ir::Source {
    return ir::Source{
        .id = std::move(id),
        .name = std::move(name),
        .format = ir::BackupFormat::Tachiyomi,
        .lang = std::nullopt,
    };
}

[[nodiscard]] auto make_manga_with_chapter(std::string title,
                                           std::string source_id,
                                           std::string manga_url,
                                           std::string chapter_url,
                                           std::vector<std::string> tags = {},
                                           ir::Viewer viewer = ir::Viewer::Default) -> ir::Manga {
    ir::Manga m{};
    m.title = std::move(title);
    m.source_id = std::move(source_id);
    m.id = std::move(manga_url);
    m.tags = std::move(tags);
    m.viewer = viewer;

    ir::Chapter c{};
    c.id = chapter_url;
    c.title = "Chapter 1";
    m.chapters.push_back(c);

    ir::HistoryEntry h{};
    h.chapter_id = std::move(chapter_url);
    m.history.push_back(std::move(h));

    return m;
}

void test_source_rule_lookup() {
    const auto* md_rule = transform::find_source_rule(4638673959522768501ULL);
    REQUIRE(md_rule != nullptr);
    CHECK_EQ(md_rule->name, "MangaDex");
    CHECK_EQ(md_rule->aidoku_id, "multi.mangadex");

    const auto* mp_rule = transform::find_source_rule(1998944621602463790ULL);
    REQUIRE(mp_rule != nullptr);
    CHECK_EQ(mp_rule->name, "MangaPlus");
    CHECK_EQ(mp_rule->aidoku_id, "multi.mangaplus");

    const auto* comix_rule = transform::find_source_rule(7537715367149829912ULL);
    REQUIRE(comix_rule != nullptr);
    CHECK_EQ(comix_rule->name, "Comix");
    CHECK_EQ(comix_rule->aidoku_id, "en.comix");

    const auto* asura_rule = transform::find_source_rule(6247824327199706550ULL);
    REQUIRE(asura_rule != nullptr);
    CHECK_EQ(asura_rule->name, "AsuraScans");
    CHECK_EQ(asura_rule->aidoku_id, "en.asurascans");

    const auto* mdot_rule = transform::find_source_rule(5900936305360403385ULL);
    REQUIRE(mdot_rule != nullptr);
    CHECK_EQ(mdot_rule->name, "MangaDot");
    CHECK_EQ(mdot_rule->aidoku_id, "multi.mangadotnet");

    const auto* md_str_rule = transform::find_source_rule("4638673959522768501");
    CHECK_EQ(md_str_rule, md_rule);

    const auto* md_aidoku_rule = transform::find_source_rule("multi.mangadex");
    CHECK_EQ(md_aidoku_rule, md_rule);

    const auto* unmapped_rule = transform::find_source_rule(9999999999999999999ULL);
    CHECK(unmapped_rule == nullptr);

    const auto* unmapped_str = transform::find_source_rule("unknown.source");
    CHECK(unmapped_str == nullptr);
}

void test_normalizers() {
    const auto* md = transform::find_source_rule("multi.mangadex");
    REQUIRE(md != nullptr);
    CHECK_EQ(md->normalize_manga_id("/manga/c0e35328-36d6-4448-b4b1-dfbe8be26c11"),
             "c0e35328-36d6-4448-b4b1-dfbe8be26c11");
    CHECK_EQ(md->normalize_manga_id("/title/c0e35328-36d6-4448-b4b1-dfbe8be26c11/"),
             "c0e35328-36d6-4448-b4b1-dfbe8be26c11");
    CHECK_EQ(md->normalize_chapter_id("/chapter/12345678-abcd-ef01-2345-6789abcdef01"),
             "12345678-abcd-ef01-2345-6789abcdef01");

    const auto* mp = transform::find_source_rule("multi.mangaplus");
    REQUIRE(mp != nullptr);
    CHECK_EQ(mp->normalize_manga_id("titles/100020"), "100020");
    CHECK_EQ(mp->normalize_manga_id("https://mangaplus.shueisha.co.jp/titles/100020"), "100020");
    CHECK_EQ(mp->normalize_chapter_id("viewer/1000456"), "1000456");
    CHECK_EQ(mp->normalize_chapter_id("#/viewer/1000456"), "1000456");

    const auto* mf = transform::find_source_rule("multi.mangafire");
    REQUIRE(mf != nullptr);
    CHECK_EQ(mf->normalize_manga_id("/manga/one-piece.xyz78"), "xyz78");
    CHECK_EQ(mf->normalize_manga_id("/title/xyz78-one-piece"), "xyz78");
    CHECK_EQ(mf->normalize_chapter_id("/chapter/12345-chapter-1"), "12345");

    const auto* comix = transform::find_source_rule("en.comix");
    REQUIRE(comix != nullptr);
    CHECK_EQ(comix->normalize_manga_id("/title/555-chainsaw-man/"), "555");
    CHECK_EQ(comix->normalize_manga_id("555-chainsaw-man"), "555");
    CHECK_EQ(comix->normalize_chapter_id("/chapter/77777-chapter-1"), "77777");

    const auto* asura = transform::find_source_rule("en.asurascans");
    REQUIRE(asura != nullptr);
    CHECK_EQ(asura->normalize_manga_id("/series/reaper-of-the-drifting-moon-0987/"),
             "reaper-of-the-drifting-moon-0987");
    CHECK_EQ(asura->normalize_chapter_id("/chapter/chapter-100"), "chapter-100");

    const auto* tcb = transform::find_source_rule("en.tcbscans");
    REQUIRE(tcb != nullptr);
    CHECK_EQ(tcb->normalize_manga_id("/mangas/5/one-piece"), "/mangas/5/one-piece");
    CHECK_EQ(tcb->normalize_chapter_id("/chapters/123/one-piece-chapter-1100"),
             "/chapters/123/one-piece-chapter-1100");

    const auto* mdot = transform::find_source_rule("multi.mangadotnet");
    REQUIRE(mdot != nullptr);
    CHECK_EQ(mdot->normalize_manga_id("/manga/12345"), "/manga/12345");
    CHECK_EQ(mdot->normalize_chapter_id(R"({"id":"998877","source":"user","isVolume":false})"),
             "998877");
    CHECK_EQ(mdot->normalize_chapter_id(R"({"id": 445566})"), "445566");
}

void test_normalize_library_and_filtering() {
    ir::Library lib{};

    lib.sources.push_back(make_source("4638673959522768501", "MangaDex (EN)"));
    lib.sources.push_back(make_source("987803387023224960", "MangaDex (JA)"));
    lib.sources.push_back(make_source("8888888888888888888", "Unknown Site"));

    lib.manga.push_back(make_manga_with_chapter("Frieren",
                                                "4638673959522768501",
                                                "/manga/c0e35328-36d6-4448-b4b1-dfbe8be26c11",
                                                "/chapter/ch-uuid-1111",
                                                {"Fantasy", "Drama"}));

    lib.manga.push_back(make_manga_with_chapter(
        "Unmapped Manga", "8888888888888888888", "/unknown/123", "/unknown/123/ch-1"));

    lib.manga.push_back(make_manga_with_chapter("Solo Leveling",
                                                "6247824327199706550",
                                                "/series/solo-leveling-1234/",
                                                "/chapter/ch-1",
                                                {"Action", "Manhwa"},
                                                ir::Viewer::Default));

    // Test 1: Default behavior (preserves unmapped manga under 'mihon')
    ir::Library lib_copy = lib;
    std::vector<ir::Issue> issues_default;
    auto report_default = transform::normalize_for_aidoku(lib_copy, issues_default);

    CHECK_EQ(issues_default.size(), 0u);
    CHECK_EQ(report_default.mapped_manga_count, 2u);
    CHECK_EQ(report_default.unmapped_preserved_count, 1u);
    CHECK_EQ(report_default.skipped_manga_count, 0u);
    CHECK_EQ(lib_copy.manga.size(), 3u);

    // Manga 1 normalized to multi.mangadex
    CHECK_EQ(lib_copy.manga[0].source_id, "multi.mangadex");
    CHECK_EQ(lib_copy.manga[0].id, "c0e35328-36d6-4448-b4b1-dfbe8be26c11");
    CHECK_EQ(lib_copy.manga[0].chapters[0].id, "ch-uuid-1111");
    CHECK_EQ(lib_copy.manga[0].history[0].chapter_id, "ch-uuid-1111");

    // Manga 2 preserved under 'mihon' with identity IDs
    CHECK_EQ(lib_copy.manga[1].source_id, "unmapped");
    CHECK_EQ(lib_copy.manga[1].id, "/unknown/123");
    CHECK_EQ(lib_copy.manga[1].chapters[0].id, "/unknown/123/ch-1");
    CHECK_EQ(lib_copy.manga[1].history[0].chapter_id, "/unknown/123/ch-1");

    // Manga 3 normalized to en.asurascans with Webtoon viewer
    CHECK_EQ(lib_copy.manga[2].source_id, "en.asurascans");
    CHECK_EQ(lib_copy.manga[2].id, "solo-leveling-1234");
    CHECK_EQ(lib_copy.manga[2].viewer, ir::Viewer::Webtoon);

    // Sources: MangaDex (deduplicated) + placeholder
    CHECK_EQ(lib_copy.sources.size(), 2u);
    CHECK_EQ(lib_copy.sources[0].id, "multi.mangadex");
    CHECK_EQ(lib_copy.sources[1].id, "unmapped");

    // Test 2: With skip_unmapped_sources = true
    std::vector<ir::Issue> issues_skip;
    auto report_skip =
        transform::normalize_for_aidoku(lib, issues_skip, {.skip_unmapped_sources = true});

    CHECK_EQ(issues_skip.size(), 1u);
    CHECK_EQ(issues_skip[0].context, "Manga: Unmapped Manga");
    CHECK_EQ(report_skip.mapped_manga_count, 2u);
    CHECK_EQ(report_skip.unmapped_preserved_count, 0u);
    CHECK_EQ(report_skip.skipped_manga_count, 1u);
    CHECK_EQ(lib.manga.size(), 2u);
    CHECK_EQ(lib.sources.size(), 1u);
    CHECK_EQ(lib.sources[0].id, "multi.mangadex");
}

void test_infer_viewer_and_nsfw_toggle() {
    ir::Library lib{};
    ir::Manga m1{};
    m1.id = "m1";
    m1.source_id = "4638673959522768501"; // MangaDex
    m1.tags = {"Webtoon", "Adult"};
    lib.manga.push_back(m1);

    ir::Manga m2{};
    m2.id = "m2";
    m2.source_id = "4638673959522768501";
    m2.tags = {"Ecchi"};
    lib.manga.push_back(m2);

    ir::Manga m3{};
    m3.id = "m3";
    m3.source_id = "4638673959522768501";
    m3.tags = {"Mature", "Action"};
    lib.manga.push_back(m3);

    // Case 1: infer_viewer_and_nsfw = true
    {
        ir::Library copy = lib;
        std::vector<ir::Issue> issues;
        transform::normalize_for_aidoku(copy, issues, {.infer_viewer_and_nsfw = true});
        CHECK_EQ(copy.manga[0].viewer, ir::Viewer::Webtoon);
        CHECK(copy.manga[0].content_rating == ir::ContentRating::Nsfw);
        CHECK_EQ(copy.manga[1].viewer, ir::Viewer::Default);
        CHECK(copy.manga[1].content_rating == ir::ContentRating::Suggestive);
        CHECK_EQ(copy.manga[2].viewer, ir::Viewer::Default);
        CHECK(copy.manga[2].content_rating == ir::ContentRating::Safe);
    }

    // Case 2: infer_viewer_and_nsfw = false
    {
        ir::Library copy = lib;
        std::vector<ir::Issue> issues;
        transform::normalize_for_aidoku(copy, issues, {.infer_viewer_and_nsfw = false});
        CHECK_EQ(copy.manga[0].viewer, ir::Viewer::Default);
        CHECK(copy.manga[0].content_rating == ir::ContentRating::Safe);
        CHECK(copy.manga[1].content_rating == ir::ContentRating::Safe);
        CHECK(copy.manga[2].content_rating == ir::ContentRating::Safe);
    }
}

} // namespace

int main() {
    test_source_rule_lookup();
    test_normalizers();
    test_normalize_library_and_filtering();
    test_infer_viewer_and_nsfw_toggle();
    return test::exit_code();
}
