#include "cli/output.hpp"

#include <fstream>
#include <glaze/glaze.hpp>
#include <print>

namespace cli {

auto print_usage(std::string_view program_name) -> void {
    std::println(stderr, "Usage: {} <input.tachibk> <output.json> [options]", program_name);
    std::println(stderr, "       {} -r <input.tachibk>", program_name);
    std::println(stderr, "Options:");
    std::println(stderr, "  -h, --help           Show this help message");
    std::println(stderr, "  -r, --raw            Dump wire structure to stderr");
    std::println(stderr, "      --skip-unmapped  Skip unmapped manga instead of assigning 'mihon'");
}

auto print_summary(const ConvertResult& result) -> void {
    const auto& report = result.normalize_report;
    const auto& backup = result.backup;

    std::println(stdout, "Conversion completed successfully:");
    std::println(stdout, "  Manga converted (mapped)   : {}", report.mapped_manga_count);
    if (report.unmapped_preserved_count > 0) {
        std::println(stdout, "  Manga preserved (mihon)    : {}", report.unmapped_preserved_count);
    }
    if (report.skipped_manga_count > 0) {
        std::println(stdout, "  Manga skipped (unmapped)   : {}", report.skipped_manga_count);
    }
    std::println(stdout, "  Total manga in backup      : {}", backup.manga.size());
    std::println(stdout, "  Total chapters             : {}", backup.chapters.size());
    std::println(stdout, "  Total history entries      : {}", backup.history.size());
    std::println(stdout, "  Total categories           : {}", backup.categories.size());
    std::println(stdout, "  Total sources              : {}", backup.sources.size());
    std::println(stdout, "  Total trackings            : {}", backup.track_items.size());

    if (!result.issues.empty()) {
        std::println(stderr, "\nWarnings / Issues encountered ({}):", result.issues.size());
        for (const auto& issue : result.issues) {
            std::println(stderr, "  [{}] {}", issue.context, issue.message);
        }
    }
}

[[nodiscard]] auto write_backup_file(const std::filesystem::path& path,
                                     const aidoku::Backup& backup) -> std::expected<void, Error> {
    std::string json_buffer;
    const auto error_ctx = glz::write_json(backup, json_buffer);
    if (error_ctx) {
        return std::unexpected{Error::JsonSerializationError};
    }

    std::ofstream out_file(path, std::ios::binary);
    if (!out_file.is_open()) {
        return std::unexpected{Error::FileWriteError};
    }
    out_file.write(json_buffer.data(), static_cast<std::streamsize>(json_buffer.size()));
    if (!out_file.good()) {
        return std::unexpected{Error::FileWriteError};
    }

    return {};
}

} // namespace cli
