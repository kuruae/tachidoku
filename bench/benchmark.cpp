#define ANKERL_NANOBENCH_IMPLEMENT
#include <cstddef>
#include <cstdint>
#include <glaze/glaze.hpp>
#include <libdeflate.h>
#include <memory>
#include <nanobench.h>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/gunzip.hpp"
#include "core/mapped_file.hpp"
#include "formats/aidoku/backup.hpp"
#include "formats/mihon/backup.hpp"
#include "pb/wire.hpp"
#include "pipeline/convert.hpp"
#include "transform/source_registry.hpp"

#ifdef TACHIDOKU_BENCH_PROTOBUF
#include <google/protobuf/arena.h>

#include "mihon.pb.h"
#endif

namespace {

void encode_varint(std::vector<std::byte>& buf, std::uint64_t val) {
    while (val >= 0x80) {
        buf.push_back(static_cast<std::byte>((val & 0x7F) | 0x80));
        val >>= 7;
    }
    buf.push_back(static_cast<std::byte>(val));
}

void encode_tag(std::vector<std::byte>& buf, std::uint32_t field, pb::WireType wt) {
    encode_varint(buf, (static_cast<std::uint64_t>(field) << 3) | static_cast<std::uint64_t>(wt));
}

void encode_string(std::vector<std::byte>& buf, std::uint32_t field, std::string_view sv) {
    encode_tag(buf, field, pb::WireType::LengthDelimited);
    encode_varint(buf, sv.size());
    for (const char c : sv) {
        buf.push_back(static_cast<std::byte>(c));
    }
}

[[nodiscard]] auto make_synthetic_backup(std::size_t manga_count, std::size_t chapters_per_manga)
    -> std::vector<std::byte> {
    std::vector<std::byte> backup_wire;
    backup_wire.reserve(manga_count * chapters_per_manga * 64);

    for (std::size_t m = 0; m < manga_count; ++m) {
        std::vector<std::byte> manga_wire;
        encode_tag(manga_wire, 1, pb::WireType::Varint);
        encode_varint(manga_wire, 4638673959522768501ULL); // MangaDex
        encode_string(manga_wire, 2, "/manga/a7774250-d070-49ee-8de8-f1b73b220bc8");
        encode_string(manga_wire, 3, "Synthetic Benchmark Title");
        encode_string(manga_wire, 4, "Author Name");
        encode_string(manga_wire, 7, "Action");
        encode_string(manga_wire, 7, "Adventure");

        for (std::size_t c = 0; c < chapters_per_manga; ++c) {
            std::vector<std::byte> ch_wire;
            encode_string(ch_wire, 1, "/chapter/11111111-2222-3333-4444-555555555555");
            encode_string(ch_wire, 2, "Chapter Title");
            encode_tag(ch_wire, 4, pb::WireType::Varint);
            encode_varint(ch_wire, 1);

            encode_tag(manga_wire, 16, pb::WireType::LengthDelimited);
            encode_varint(manga_wire, ch_wire.size());
            manga_wire.insert(manga_wire.end(), ch_wire.begin(), ch_wire.end());
        }

        encode_tag(backup_wire, 1, pb::WireType::LengthDelimited);
        encode_varint(backup_wire, manga_wire.size());
        backup_wire.insert(backup_wire.end(), manga_wire.begin(), manga_wire.end());
    }

    struct CompressorDeleter {
        void operator()(libdeflate_compressor* c) const noexcept { libdeflate_free_compressor(c); }
    };
    const std::unique_ptr<libdeflate_compressor, CompressorDeleter> comp{
        libdeflate_alloc_compressor(6)};
    const auto bound = libdeflate_gzip_compress_bound(comp.get(), backup_wire.size());
    std::vector<std::byte> gz(bound);
    const auto sz = libdeflate_gzip_compress(
        comp.get(), backup_wire.data(), backup_wire.size(), gz.data(), gz.size());
    gz.resize(sz);
    return gz;
}

} // namespace

auto main(int argc, char* argv[]) -> int {
    std::vector<std::byte> owned_compressed;
    std::span<const std::byte> compressed;
    std::string source_label = "synthetic (100 manga x 150 chapters)";

    std::optional<core::MappedFile> mapped;
    if (argc > 1) {
        auto m = core::MappedFile::open(argv[1]);
        if (!m) {
            std::println(stderr, "Failed to open {}", argv[1]);
            return 1;
        }
        mapped.emplace(std::move(*m));
        compressed = *mapped;
        source_label = argv[1];
    } else {
        owned_compressed = make_synthetic_backup(100, 150);
        compressed = owned_compressed;
    }

    auto decompressed_res = core::gunzip::decompress(compressed);
    if (!decompressed_res) {
        std::println(stderr, "Decompression failed");
        return 1;
    }
    const auto& decompressed = *decompressed_res;

    auto converted_once = pipeline::convert_mihon_to_aidoku(decompressed);
    if (!converted_once) {
        std::println(stderr, "Conversion failed");
        return 1;
    }

    std::string json_buf;
    (void)glz::write_json(converted_once->backup, json_buf);

    std::println("Input: {} ({:.2f} MB compressed -> {:.2f} MB decompressed, {} manga)\n",
                 source_label,
                 static_cast<double>(compressed.size()) / (1024.0 * 1024.0),
                 static_cast<double>(decompressed.size()) / (1024.0 * 1024.0),
                 converted_once->backup.manga.size());

    ankerl::nanobench::Bench bench;
    bench.title("tachidoku").warmup(5).epochs(11).relative(false);

    bench.batch(decompressed.size()).unit("B").run("gunzip::decompress", [&] {
        auto res = core::gunzip::decompress(compressed);
        ankerl::nanobench::doNotOptimizeAway(res);
    });

    bench.batch(decompressed.size()).unit("B").run("mihon::parse_backup", [&] {
        auto res = mihon::parse_backup(decompressed);
        ankerl::nanobench::doNotOptimizeAway(res);
    });

#ifdef TACHIDOKU_BENCH_PROTOBUF
    bench.batch(decompressed.size()).unit("B").run("libprotobuf::ParseFromArray", [&] {
        mihon_proto::Backup msg;
        const bool ok =
            msg.ParseFromArray(decompressed.data(), static_cast<int>(decompressed.size()));
        ankerl::nanobench::doNotOptimizeAway(ok);
        ankerl::nanobench::doNotOptimizeAway(msg);
    });

    bench.batch(decompressed.size()).unit("B").run("libprotobuf (Arena)", [&] {
        google::protobuf::Arena arena;
        auto* msg = google::protobuf::Arena::Create<mihon_proto::Backup>(&arena);
        const bool ok =
            msg->ParseFromArray(decompressed.data(), static_cast<int>(decompressed.size()));
        ankerl::nanobench::doNotOptimizeAway(ok);
        ankerl::nanobench::doNotOptimizeAway(msg);
    });
#endif

    bench.batch(json_buf.size()).unit("B").run("glz::write_json", [&] {
        json_buf.clear();
        auto ec = glz::write_json(converted_once->backup, json_buf);
        ankerl::nanobench::doNotOptimizeAway(ec);
        ankerl::nanobench::doNotOptimizeAway(json_buf);
    });

    bench.batch(decompressed.size())
        .unit("B")
        .minEpochIterations(10)
        .run("pipeline::convert (in-mem)", [&] {
            auto res = pipeline::convert_mihon_to_aidoku(decompressed);
            ankerl::nanobench::doNotOptimizeAway(res);
        });

    bench.batch(1).unit("lookup").run("transform::find_source_rule", [&] {
        const auto* rule = transform::find_source_rule(4638673959522768501ULL);
        ankerl::nanobench::doNotOptimizeAway(rule);
    });

    return 0;
}
