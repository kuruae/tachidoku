#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <glaze/glaze.hpp>
#include <libdeflate.h>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <vector>

#include "cli/error.hpp"
#include "cli/options.hpp"
#include "cli/runner.hpp"
#include "formats/aidoku/backup.hpp"
#include "pb/wire.hpp"
#include "test_helpers.hpp"

namespace {

struct CompressorDeleter {
    void operator()(libdeflate_compressor* c) const noexcept { libdeflate_free_compressor(c); }
};
using CompressorPtr = std::unique_ptr<libdeflate_compressor, CompressorDeleter>;

auto gzip_compress(std::span<const std::byte> uncompressed, int level = 6)
    -> std::vector<std::byte> {
    CompressorPtr comp(libdeflate_alloc_compressor(level));
    if (!comp) {
        return {};
    }

    const auto max_out = libdeflate_gzip_compress_bound(comp.get(), uncompressed.size());
    std::vector<std::byte> output(max_out);

    const auto actual_out = libdeflate_gzip_compress(
        comp.get(), uncompressed.data(), uncompressed.size(), output.data(), output.size());

    if (actual_out == 0) {
        return {};
    }
    output.resize(actual_out);
    return output;
}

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

auto build_handcrafted_tachibk() -> std::vector<std::byte> {
    std::vector<std::byte> backup_wire;

    // 1. Categories
    // Category 0: "Reading", order 0, id 10
    {
        std::vector<std::byte> cat_wire;
        encode_string_field(cat_wire, 1, "Reading");
        encode_varint_field(cat_wire, 2, 0);  // order = 0
        encode_varint_field(cat_wire, 3, 10); // id = 10

        encode_tag(backup_wire, 2, pb::WireType::LengthDelimited);
        encode_varint(backup_wire, cat_wire.size());
        backup_wire.insert(backup_wire.end(), cat_wire.begin(), cat_wire.end());
    }

    // Category 1: "Favorites", order 1, id 20
    {
        std::vector<std::byte> cat_wire;
        encode_string_field(cat_wire, 1, "Favorites");
        encode_varint_field(cat_wire, 2, 1);  // order = 1
        encode_varint_field(cat_wire, 3, 20); // id = 20

        encode_tag(backup_wire, 2, pb::WireType::LengthDelimited);
        encode_varint(backup_wire, cat_wire.size());
        backup_wire.insert(backup_wire.end(), cat_wire.begin(), cat_wire.end());
    }

    // 2. Sources
    // Source 1: MangaDex (4638673959522768501)
    {
        std::vector<std::byte> src_wire;
        encode_string_field(src_wire, 1, "MangaDex");
        encode_varint_field(src_wire, 2, 4638673959522768501ULL);

        encode_tag(backup_wire, 101, pb::WireType::LengthDelimited);
        encode_varint(backup_wire, src_wire.size());
        backup_wire.insert(backup_wire.end(), src_wire.begin(), src_wire.end());
    }

    // Source 2: Unmapped source (99999999999ULL)
    {
        std::vector<std::byte> src_wire;
        encode_string_field(src_wire, 1, "CustomSource");
        encode_varint_field(src_wire, 2, 99999999999ULL);

        encode_tag(backup_wire, 101, pb::WireType::LengthDelimited);
        encode_varint(backup_wire, src_wire.size());
        backup_wire.insert(backup_wire.end(), src_wire.begin(), src_wire.end());
    }

    // 3. Manga 1: Chainsaw Man on MangaDex (Mapped, Mature tag -> NSFW rating)
    {
        std::vector<std::byte> manga_wire;
        encode_varint_field(manga_wire, 1, 4638673959522768501ULL);                        // source
        encode_string_field(manga_wire, 2, "/title/a7774250-d070-49ee-8de8-f1b73b220bc8"); // url
        encode_string_field(manga_wire, 3, "Chainsaw Man");                                // title
        encode_string_field(manga_wire, 4, "Tatsuki Fujimoto");                            // artist
        encode_string_field(manga_wire, 5, "Tatsuki Fujimoto");                            // author
        encode_string_field(manga_wire, 6, "Devil hunter story");                          // desc
        encode_string_field(manga_wire, 7, "Action");                                      // genre
        encode_string_field(manga_wire, 7, "Mature"); // genre -> triggers NSFW rating
        encode_varint_field(manga_wire, 8, 1);        // status = Ongoing
        encode_string_field(manga_wire, 9, "https://example.com/csm.jpg"); // thumbnail
        encode_varint_field(manga_wire, 13, 1600000000000LL);              // date_added (ms)
        encode_varint_field(manga_wire, 14, 0);                            // viewer = Default

        // Chapter 1
        {
            std::vector<std::byte> ch_wire;
            encode_string_field(ch_wire, 1, "/chapter/c1-uuid"); // url
            encode_string_field(ch_wire, 2, "Chapter 1");        // name
            encode_string_field(ch_wire, 3, "VIZ");              // scanlator
            encode_varint_field(ch_wire, 4, 1);                  // read = true
            encode_varint_field(ch_wire, 6, 50);                 // last_page_read = 50
            encode_varint_field(ch_wire, 8, 1600000000000LL);    // date_upload
            encode_fixed32_field(ch_wire, 9, 1.0F);              // chapter_number = 1.0
            encode_varint_field(ch_wire, 10, 0);                 // source_order = 0

            encode_tag(manga_wire, 16, pb::WireType::LengthDelimited);
            encode_varint(manga_wire, ch_wire.size());
            manga_wire.insert(manga_wire.end(), ch_wire.begin(), ch_wire.end());
        }

        // Categories = {0, 1} (referencing "Reading" and "Favorites")
        encode_varint_field(manga_wire, 17, 0);
        encode_varint_field(manga_wire, 17, 1);

        // Tracking: AniList (sync_id = 2)
        {
            std::vector<std::byte> trk_wire;
            encode_varint_field(trk_wire, 1, 2);              // sync_id = 2 (AniList)
            encode_string_field(trk_wire, 5, "Chainsaw Man"); // title
            encode_fixed32_field(trk_wire, 6, 1.0F);          // last_chapter_read = 1.0
            encode_varint_field(trk_wire, 7, 97);             // total_chapters = 97
            encode_fixed32_field(trk_wire, 8, 9.5F);          // score = 9.5
            encode_varint_field(trk_wire, 9, 1);              // status = CURRENT / Reading
            encode_varint_field(trk_wire, 100, 105778);       // media_id = 105778

            encode_tag(manga_wire, 18, pb::WireType::LengthDelimited);
            encode_varint(manga_wire, trk_wire.size());
            manga_wire.insert(manga_wire.end(), trk_wire.begin(), trk_wire.end());
        }

        encode_varint_field(manga_wire, 100, 1); // favorite = true

        // History
        {
            std::vector<std::byte> hist_wire;
            encode_string_field(hist_wire, 1, "/chapter/c1-uuid"); // url
            encode_varint_field(hist_wire, 2, 1610000000000LL);    // last_read (ms)
            encode_varint_field(hist_wire, 3, 120);                // read_duration

            encode_tag(manga_wire, 104, pb::WireType::LengthDelimited);
            encode_varint(manga_wire, hist_wire.size());
            manga_wire.insert(manga_wire.end(), hist_wire.begin(), hist_wire.end());
        }

        encode_tag(backup_wire, 1, pb::WireType::LengthDelimited);
        encode_varint(backup_wire, manga_wire.size());
        backup_wire.insert(backup_wire.end(), manga_wire.begin(), manga_wire.end());
    }

    // 4. Manga 2: Unmapped Webtoon
    {
        std::vector<std::byte> manga_wire;
        encode_varint_field(manga_wire, 1, 99999999999ULL); // unmapped source
        encode_string_field(manga_wire, 2, "/manga/custom-webtoon");
        encode_string_field(manga_wire, 3, "Custom Webtoon");
        encode_string_field(manga_wire, 7, "Webtoon"); // triggers Webtoon viewer mode
        encode_varint_field(manga_wire, 8, 1);
        encode_varint_field(manga_wire, 100, 1); // favorite = true
        encode_varint_field(manga_wire, 17, 0);  // category "Reading"

        // Chapter 0
        {
            std::vector<std::byte> ch_wire;
            encode_string_field(ch_wire, 1, "/chapter/custom-c0");
            encode_string_field(ch_wire, 2, "Prologue");
            encode_varint_field(ch_wire, 4, 0); // read = false
            encode_fixed32_field(ch_wire, 9, 0.0F);

            encode_tag(manga_wire, 16, pb::WireType::LengthDelimited);
            encode_varint(manga_wire, ch_wire.size());
            manga_wire.insert(manga_wire.end(), ch_wire.begin(), ch_wire.end());
        }

        encode_tag(backup_wire, 1, pb::WireType::LengthDelimited);
        encode_varint(backup_wire, manga_wire.size());
        backup_wire.insert(backup_wire.end(), manga_wire.begin(), manga_wire.end());
    }

    return gzip_compress(backup_wire);
}

void test_end_to_end_full_pipeline() {
    const std::filesystem::path input_path = "e2e_fixture.tachibk";
    const std::filesystem::path output_path = "e2e_output.aib";

    // 1. Write the handcrafted gzipped .tachibk file to disk
    const auto tachibk_bytes = build_handcrafted_tachibk();
    REQUIRE(!tachibk_bytes.empty());
    {
        std::ofstream ofs(input_path, std::ios::binary);
        ofs.write(reinterpret_cast<const char*>(tachibk_bytes.data()),
                  static_cast<std::streamsize>(tachibk_bytes.size()));
    }
    REQUIRE(std::filesystem::exists(input_path));

    // 2. Execute conversion via CLI runner
    cli::ConvertCommand cmd{
        .input_path = input_path,
        .output_path = output_path,
        .skip_unmapped = false,
        .no_infer = false,
    };
    auto convert_res = cli::run_command(cmd);
    REQUIRE(convert_res.has_value());
    REQUIRE(std::filesystem::exists(output_path));

    // 3. Read back the resulting Aidoku JSON backup and deserialize with Glaze
    std::string json_content;
    {
        std::ifstream ifs(output_path);
        json_content.assign((std::istreambuf_iterator<char>(ifs)),
                            std::istreambuf_iterator<char>());
    }
    REQUIRE(!json_content.empty());

    aidoku::Backup backup{};
    const auto read_err = glz::read_json(backup, json_content);
    REQUIRE(!read_err);

    // 4. Assert header metadata
    CHECK_EQ(backup.version, "0.0.1");
    CHECK(backup.date > 0); // Deterministic fallback

    // 5. Assert categories
    REQUIRE(backup.categories.size() == 2u);
    CHECK_EQ(backup.categories[0], "Reading");
    CHECK_EQ(backup.categories[1], "Favorites");

    // 6. Assert sources (MangaDex normalized + unmapped fallback)
    REQUIRE(backup.sources.size() == 2u);
    CHECK_EQ(backup.sources[0], "multi.mangadex");
    CHECK_EQ(backup.sources[1], "unmapped");

    // 7. Assert manga
    REQUIRE(backup.manga.size() == 2u);

    // Mapped Manga (Chainsaw Man)
    const auto& m1 = backup.manga[0];
    CHECK_EQ(m1.id, "a7774250-d070-49ee-8de8-f1b73b220bc8");
    CHECK_EQ(m1.source_id, "multi.mangadex");
    CHECK_EQ(m1.title, "Chainsaw Man");
    CHECK_EQ(m1.author.value_or(""), "Tatsuki Fujimoto");
    CHECK_EQ(m1.artist.value_or(""), "Tatsuki Fujimoto");
    CHECK_EQ(m1.desc.value_or(""), "Devil hunter story");
    CHECK_EQ(m1.status, 1); // Ongoing
    CHECK_EQ(m1.nsfw, 0);   // Safe ("Mature" is not treated as NSFW)
    CHECK_EQ(m1.viewer, 0); // Default preserved (not forced to RTL)

    // Unmapped Manga
    const auto& m2 = backup.manga[1];
    CHECK_EQ(m2.source_id, "unmapped");
    CHECK_EQ(m2.title, "Custom Webtoon");
    CHECK_EQ(m2.nsfw, 0);   // Safe
    CHECK_EQ(m2.viewer, 4); // Scroll/Webtoon inferred from "Webtoon" tag

    // 8. Assert library entries
    REQUIRE(backup.library.size() == 2u);
    const auto& lib1 = backup.library[0];
    CHECK_EQ(lib1.manga_id, "a7774250-d070-49ee-8de8-f1b73b220bc8");
    CHECK_EQ(lib1.source_id, "multi.mangadex");
    CHECK_EQ(lib1.date_added, 1600000000);
    REQUIRE(lib1.last_read.has_value());
    CHECK_EQ(*lib1.last_read, 1610000000);
    REQUIRE(lib1.categories.size() == 2u);
    CHECK_EQ(lib1.categories[0], "Reading");
    CHECK_EQ(lib1.categories[1], "Favorites");

    // 9. Assert chapters
    REQUIRE(backup.chapters.size() == 2u);
    const auto& ch1 = backup.chapters[0];
    CHECK_EQ(ch1.id, "c1-uuid");
    CHECK_EQ(ch1.manga_id, "a7774250-d070-49ee-8de8-f1b73b220bc8");
    CHECK_EQ(ch1.source_id, "multi.mangadex");
    CHECK_EQ(ch1.title.value_or(""), "Chapter 1");
    CHECK_EQ(ch1.scanlator.value_or(""), "VIZ");
    REQUIRE(ch1.chapter.has_value());
    CHECK_EQ(*ch1.chapter, 1.0F);

    // 10. Assert history
    REQUIRE(backup.history.size() == 1u);
    const auto& h1 = backup.history[0];
    CHECK_EQ(h1.chapter_id, "c1-uuid");
    CHECK_EQ(h1.manga_id, "a7774250-d070-49ee-8de8-f1b73b220bc8");
    CHECK_EQ(h1.source_id, "multi.mangadex");
    CHECK_EQ(h1.completed, true);
    REQUIRE(h1.progress.has_value());
    CHECK_EQ(*h1.progress, 50);
    CHECK_EQ(h1.date_read, 1610000000);

    // 11. Assert tracking
    REQUIRE(backup.track_items.size() == 1u);
    const auto& trk1 = backup.track_items[0];
    CHECK_EQ(trk1.tracker_id, "anilist");
    CHECK_EQ(trk1.manga_id, "a7774250-d070-49ee-8de8-f1b73b220bc8");
    CHECK_EQ(trk1.source_id, "multi.mangadex");
    CHECK_EQ(trk1.title.value_or(""), "Chainsaw Man");
    CHECK_EQ(trk1.id, "105778");

    // Cleanup
    std::filesystem::remove(input_path);
    std::filesystem::remove(output_path);
}

void test_end_to_end_skip_unmapped() {
    const std::filesystem::path input_path = "e2e_fixture_skip.tachibk";
    const std::filesystem::path output_path = "e2e_output_skip.aib";

    const auto tachibk_bytes = build_handcrafted_tachibk();
    {
        std::ofstream ofs(input_path, std::ios::binary);
        ofs.write(reinterpret_cast<const char*>(tachibk_bytes.data()),
                  static_cast<std::streamsize>(tachibk_bytes.size()));
    }

    cli::ConvertCommand cmd{
        .input_path = input_path,
        .output_path = output_path,
        .skip_unmapped = true,
        .no_infer = false,
    };
    auto convert_res = cli::run_command(cmd);
    REQUIRE(convert_res.has_value());

    std::string json_content;
    {
        std::ifstream ifs(output_path);
        json_content.assign((std::istreambuf_iterator<char>(ifs)),
                            std::istreambuf_iterator<char>());
    }

    aidoku::Backup backup{};
    const auto read_err = glz::read_json(backup, json_content);
    REQUIRE(!read_err);

    // Unmapped manga should be skipped entirely
    CHECK_EQ(backup.manga.size(), 1u);
    CHECK_EQ(backup.manga[0].title, "Chainsaw Man");
    CHECK_EQ(backup.sources.size(), 1u);
    CHECK_EQ(backup.sources[0], "multi.mangadex");

    std::filesystem::remove(input_path);
    std::filesystem::remove(output_path);
}

void test_end_to_end_no_infer() {
    const std::filesystem::path input_path = "e2e_fixture_no_infer.tachibk";
    const std::filesystem::path output_path = "e2e_output_no_infer.aib";

    const auto tachibk_bytes = build_handcrafted_tachibk();
    {
        std::ofstream ofs(input_path, std::ios::binary);
        ofs.write(reinterpret_cast<const char*>(tachibk_bytes.data()),
                  static_cast<std::streamsize>(tachibk_bytes.size()));
    }

    cli::ConvertCommand cmd{
        .input_path = input_path,
        .output_path = output_path,
        .skip_unmapped = false,
        .no_infer = true,
    };
    auto convert_res = cli::run_command(cmd);
    REQUIRE(convert_res.has_value());

    std::string json_content;
    {
        std::ifstream ifs(output_path);
        json_content.assign((std::istreambuf_iterator<char>(ifs)),
                            std::istreambuf_iterator<char>());
    }

    aidoku::Backup backup{};
    const auto read_err = glz::read_json(backup, json_content);
    REQUIRE(!read_err);

    REQUIRE(backup.manga.size() == 2u);
    // When inference is disabled, nsfw should remain Safe (0) and viewer Default (0)
    CHECK_EQ(backup.manga[0].nsfw, 0);
    CHECK_EQ(backup.manga[0].viewer, 0);
    CHECK_EQ(backup.manga[1].viewer, 0);

    std::filesystem::remove(input_path);
    std::filesystem::remove(output_path);
}

void test_overwrite_protection() {
    const std::filesystem::path input_path = "e2e_test_overwrite_in.tachibk";
    const std::filesystem::path output_path = "e2e_test_overwrite_out.aib";

    std::filesystem::remove(input_path);
    std::filesystem::remove(output_path);

    const auto payload = build_handcrafted_tachibk();
    REQUIRE(!payload.empty());
    {
        std::ofstream ofs(input_path, std::ios::binary);
        ofs.write(reinterpret_cast<const char*>(payload.data()),
                  static_cast<std::streamsize>(payload.size()));
    }
    {
        std::ofstream existing(output_path);
        existing << "existing";
    }

    const cli::ConvertCommand cmd_no_force{
        .input_path = input_path,
        .output_path = output_path,
        .force = false,
    };
    auto res_fail = cli::run_command(cmd_no_force);
    REQUIRE(!res_fail.has_value());
    REQUIRE(std::holds_alternative<cli::CliError>(res_fail.error().code));
    CHECK(std::get<cli::CliError>(res_fail.error().code) == cli::CliError::FileAlreadyExists);

    const cli::ConvertCommand cmd_force{
        .input_path = input_path,
        .output_path = output_path,
        .force = true,
    };
    auto res_ok = cli::run_command(cmd_force);
    REQUIRE(res_ok.has_value());

    std::filesystem::remove(input_path);
    std::filesystem::remove(output_path);
}

} // namespace

int main() {
    test_end_to_end_full_pipeline();
    test_end_to_end_skip_unmapped();
    test_end_to_end_no_infer();
    test_overwrite_protection();

    if (test::exit_code() == 0) {
        std::println("All end-to-end tests passed!");
    }
    return test::exit_code();
}
