#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace transform {

using NormalizerFn = auto (*)(std::string_view) -> std::string;

struct SourceRule {
    std::string_view name;
    std::string_view aidoku_id;
    std::span<const std::uint64_t> tachi_source_ids;
    NormalizerFn normalize_manga_id = nullptr;
    NormalizerFn normalize_chapter_id = nullptr;
};

struct IdEntry {
    std::uint64_t id;
    const SourceRule* rule;
};

[[nodiscard]] auto find_source_rule(std::uint64_t tachi_source_id) -> const SourceRule*;

[[nodiscard]] auto find_source_rule(std::string_view source_id_str) -> const SourceRule*;

} // namespace transform
