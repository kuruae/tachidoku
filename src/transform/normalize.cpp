#include "transform/normalize.hpp"

#include <cctype>
#include <format>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

#include "transform/source_registry.hpp"

namespace transform {
namespace {

[[nodiscard]] auto to_lower(std::string_view str) -> std::string {
    std::string out;
    out.reserve(str.size());
    for (const char c : str) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

[[nodiscard]] auto is_webtoon_tag(std::string_view tag) -> bool {
    const auto lower = to_lower(tag);
    return lower == "manhwa" || lower == "manhua" || lower == "webtoon" || lower == "long strip";
}

[[nodiscard]] auto infer_viewer_mode(std::span<const std::string> tags) -> ir::Viewer {
    for (const auto& tag : tags) {
        if (is_webtoon_tag(tag)) {
            return ir::Viewer::Webtoon;
        }
    }
    return ir::Viewer::RightToLeft;
}

void apply_source_rule(ir::Manga& m, const SourceRule& rule) {
    m.source_id = rule.aidoku_id;
    if (rule.normalize_manga_id != nullptr) {
        m.id = rule.normalize_manga_id(m.id);
    }
    if (rule.normalize_chapter_id != nullptr) {
        for (auto& ch : m.chapters) {
            ch.id = rule.normalize_chapter_id(ch.id);
        }
        for (auto& h : m.history) {
            h.chapter_id = rule.normalize_chapter_id(h.chapter_id);
        }
    }
}

} // namespace

auto normalize_for_aidoku(ir::Library& lib,
                          std::vector<ir::Issue>& issues,
                          const NormalizeOptions& options) -> NormalizeReport {
    NormalizeReport report{};
    const std::string unmapped_id = options.unmapped_source_id.empty() ? "unmapped"
                                                                       : options.unmapped_source_id;

    std::erase_if(lib.manga, [&](ir::Manga& m) {
        const auto* rule = find_source_rule(m.source_id);
        if (rule == nullptr) {
            if (options.skip_unmapped_sources) {
                issues.push_back({
                    .context = std::format("Manga: {}", m.title),
                    .message = std::format(
                        "Source ID {} is not supported for Aidoku conversion; skipping manga",
                        m.source_id),
                });
                ++report.skipped_manga_count;
                return true;
            }

            m.source_id = unmapped_id;
            ++report.unmapped_preserved_count;
        } else {
            apply_source_rule(m, *rule);
            ++report.mapped_manga_count;
        }

        if (options.infer_viewer_and_nsfw && m.viewer == ir::Viewer::Default) {
            m.viewer = infer_viewer_mode(m.tags);
        }

        return false;
    });

    std::unordered_set<std::string> seen_sources;
    std::vector<ir::Source> normalized_sources;
    normalized_sources.reserve(lib.sources.size() + 1);

    for (auto& src : lib.sources) {
        const auto* rule = find_source_rule(src.id);
        if (rule != nullptr) {
            const std::string aidoku_id = std::string(rule->aidoku_id);
            if (seen_sources.insert(aidoku_id).second) {
                normalized_sources.push_back({
                    .id = aidoku_id,
                    .name = std::string(rule->name),
                    .format = ir::BackupFormat::Aidoku,
                    .lang = std::nullopt,
                });
            }
        }
    }

    if (report.unmapped_preserved_count > 0) {
        if (seen_sources.insert(unmapped_id).second) {
            normalized_sources.push_back({
                .id = unmapped_id,
                .name = unmapped_id,
                .format = ir::BackupFormat::Aidoku,
                .lang = std::nullopt,
            });
        }
    }

    lib.sources = std::move(normalized_sources);
    return report;
}

} // namespace transform
