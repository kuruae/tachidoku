#include "transform/source_registry.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <string_view>

#include "source_tables.hpp"

namespace transform {
namespace {

[[nodiscard]] auto trim_trailing_slashes(std::string_view s) noexcept -> std::string_view {
    while (!s.empty() && s.back() == '/') {
        s.remove_suffix(1);
    }
    return s;
}

[[nodiscard]] auto last_path_segment(std::string_view url) noexcept -> std::string_view {
    url = trim_trailing_slashes(url);
    const auto pos = url.rfind('/');
    if (pos != std::string_view::npos) {
        return url.substr(pos + 1);
    }
    return url;
}

[[nodiscard]] auto extract_prefix_digits(std::string_view str) noexcept -> std::string_view {
    std::size_t len = 0;
    while (len < str.size() && (str[len] >= '0' && str[len] <= '9')) {
        ++len;
    }
    return str.substr(0, len);
}

// MangaDex: bare UUID from last path component
[[nodiscard]] auto mangadex_manga_id(std::string_view url) -> std::string {
    return std::string(last_path_segment(url));
}

[[nodiscard]] auto mangadex_chapter_id(std::string_view url) -> std::string {
    return std::string(last_path_segment(url));
}

// MangaPlus: extract digits after titles/ or viewer/
[[nodiscard]] auto mangaplus_manga_id(std::string_view url) -> std::string {
    const auto pos = url.find("titles/");
    if (pos != std::string_view::npos) {
        const auto digits = extract_prefix_digits(url.substr(pos + 7));
        if (!digits.empty()) {
            return std::string(digits);
        }
    }
    return std::string(url);
}

[[nodiscard]] auto mangaplus_chapter_id(std::string_view url) -> std::string {
    const auto pos = url.find("viewer/");
    if (pos != std::string_view::npos) {
        const auto digits = extract_prefix_digits(url.substr(pos + 7));
        if (!digits.empty()) {
            return std::string(digits);
        }
    }
    return std::string(url);
}

// MangaFire:
// Manga: last component; if '.' in last, take after '.'; else if '-' in last, take before '-'
[[nodiscard]] auto mangafire_manga_id(std::string_view url) -> std::string {
    const auto last = last_path_segment(url);
    const auto dot_pos = last.rfind('.');
    if (dot_pos != std::string_view::npos) {
        return std::string(last.substr(dot_pos + 1));
    }
    const auto dash_pos = last.find('-');
    if (dash_pos != std::string_view::npos) {
        return std::string(last.substr(0, dash_pos));
    }
    return std::string(last);
}

// Chapter: digits before '-' in last path component
[[nodiscard]] auto mangafire_chapter_id(std::string_view url) -> std::string {
    const auto last = last_path_segment(url);
    const auto digits = extract_prefix_digits(last);
    if (!digits.empty() && digits.size() < last.size() && last[digits.size()] == '-') {
        return std::string(digits);
    }
    return std::string(last);
}

// Comix:
[[nodiscard]] auto comix_extract_slug(std::string_view url) noexcept -> std::string_view {
    const auto tpos = url.find("title/");
    if (tpos != std::string_view::npos) {
        auto slug = url.substr(tpos + 6);
        const auto slash_pos = slug.find('/');
        if (slash_pos != std::string_view::npos) {
            slug = slug.substr(0, slash_pos);
        }
        return slug;
    }
    while (!url.empty() && url.front() == '/') {
        url.remove_prefix(1);
    }
    return trim_trailing_slashes(url);
}

[[nodiscard]] auto comix_manga_id(std::string_view url) -> std::string {
    const auto slug = comix_extract_slug(url);
    const auto dash = slug.find('-');
    if (dash != std::string_view::npos) {
        return std::string(slug.substr(0, dash));
    }
    return std::string(slug);
}

[[nodiscard]] auto comix_chapter_id(std::string_view url) -> std::string {
    const auto last = last_path_segment(url);
    const auto digits = extract_prefix_digits(last);
    if (!digits.empty() && digits.size() < last.size() && last[digits.size()] == '-') {
        return std::string(digits);
    }
    return std::string(last);
}

// Slug last segment (AsuraScans, Read Comics Online)
[[nodiscard]] auto slug_id(std::string_view url) -> std::string {
    return std::string(last_path_segment(url));
}

// Identity
[[nodiscard]] auto identity_id(std::string_view url) -> std::string {
    return std::string(url);
}

// MangaDot: manga id is identity; chapter id extracts "id" from JSON
[[nodiscard]] auto mangadot_chapter_id(std::string_view url) -> std::string {
    const auto pos = url.find("\"id\"");
    if (pos != std::string_view::npos) {
        auto idx = pos + 4;
        while (idx < url.size() && (url[idx] == ' ' || url[idx] == ':')) {
            ++idx;
        }
        if (idx < url.size() && url[idx] == '"') {
            ++idx;
            const auto end_pos = url.find('"', idx);
            if (end_pos != std::string_view::npos) {
                return std::string(url.substr(idx, end_pos - idx));
            }
        } else {
            const auto start_pos = idx;
            while (idx < url.size() && ((url[idx] >= '0' && url[idx] <= '9') || url[idx] == '-')) {
                ++idx;
            }
            if (idx > start_pos) {
                return std::string(url.substr(start_pos, idx - start_pos));
            }
        }
    }
    return std::string(url);
}

inline constexpr SourceRule rules[] = {
    {
        .name = "MangaDex",
        .aidoku_id = "multi.mangadex",
        .tachi_source_ids = tables::mangadex_ids,
        .normalize_manga_id = mangadex_manga_id,
        .normalize_chapter_id = mangadex_chapter_id,
    },
    {
        .name = "MangaPlus",
        .aidoku_id = "multi.mangaplus",
        .tachi_source_ids = tables::mangaplus_ids,
        .normalize_manga_id = mangaplus_manga_id,
        .normalize_chapter_id = mangaplus_chapter_id,
    },
    {
        .name = "MangaFire",
        .aidoku_id = "multi.mangafire",
        .tachi_source_ids = tables::mangafire_ids,
        .normalize_manga_id = mangafire_manga_id,
        .normalize_chapter_id = mangafire_chapter_id,
    },
    {
        .name = "Comix",
        .aidoku_id = "en.comix",
        .tachi_source_ids = tables::comix_ids,
        .normalize_manga_id = comix_manga_id,
        .normalize_chapter_id = comix_chapter_id,
    },
    {
        .name = "AsuraScans",
        .aidoku_id = "en.asurascans",
        .tachi_source_ids = tables::asurascans_ids,
        .normalize_manga_id = slug_id,
        .normalize_chapter_id = slug_id,
    },
    {
        .name = "Mangakakalot",
        .aidoku_id = "en.mangakakalot",
        .tachi_source_ids = tables::mangakakalot_ids,
        .normalize_manga_id = identity_id,
        .normalize_chapter_id = identity_id,
    },
    {
        .name = "TCB Scans",
        .aidoku_id = "en.tcbscans",
        .tachi_source_ids = tables::tcbscans_ids,
        .normalize_manga_id = identity_id,
        .normalize_chapter_id = identity_id,
    },
    {
        .name = "Weeb Central",
        .aidoku_id = "en.weebcentral",
        .tachi_source_ids = tables::weebcentral_ids,
        .normalize_manga_id = identity_id,
        .normalize_chapter_id = identity_id,
    },
    {
        .name = "BatCave",
        .aidoku_id = "en.batcave",
        .tachi_source_ids = tables::batcave_ids,
        .normalize_manga_id = identity_id,
        .normalize_chapter_id = identity_id,
    },
    {
        .name = "Read Comics Online",
        .aidoku_id = "en.readcomicsonline",
        .tachi_source_ids = tables::readcomicsonline_ids,
        .normalize_manga_id = slug_id,
        .normalize_chapter_id = slug_id,
    },
    {
        .name = "MangaDot",
        .aidoku_id = "multi.mangadotnet",
        .tachi_source_ids = tables::mangadot_ids,
        .normalize_manga_id = identity_id,
        .normalize_chapter_id = mangadot_chapter_id,
    },
};

[[nodiscard]] consteval auto total_source_id_count() noexcept -> std::size_t {
    std::size_t count{0};
    for (const auto& rule : rules) {
        count += rule.tachi_source_ids.size();
    }
    return count;
}

[[nodiscard]] consteval auto build_id_table() -> std::array<IdEntry, total_source_id_count()> {
    std::array<IdEntry, total_source_id_count()> table{};
    std::size_t idx{0};

    for (const auto& rule : rules) {
        for (const auto id : rule.tachi_source_ids) {
            table[idx++] = {.id = id, .rule = &rule};
        }
    }
    std::ranges::sort(table, {}, &IdEntry::id);
    return table;
}

constexpr auto id_table = build_id_table();

[[nodiscard]] consteval auto
has_duplicate_ids(const std::array<IdEntry, total_source_id_count()>& table) -> bool {
    for (std::size_t i = 1; i < table.size(); ++i) {
        if (table[i].id == table[i - 1].id) {
            return true;
        }
    }
    return false;
}

static_assert(!has_duplicate_ids(id_table), "Duplicate Tachiyomi source ID detected in rules");

} // namespace

auto find_source_rule(std::uint64_t tachi_source_id) -> const SourceRule* {
    const auto it = std::ranges::lower_bound(id_table, tachi_source_id, {}, &IdEntry::id);
    if (it != id_table.end() && it->id == tachi_source_id) {
        return it->rule;
    }
    return nullptr;
}

auto find_source_rule(std::string_view source_id_str) -> const SourceRule* {
    if (!source_id_str.empty() && source_id_str.front() >= '0' && source_id_str.front() <= '9') {
        std::uint64_t id = 0;
        const auto [ptr, ec] =
            std::from_chars(source_id_str.data(), source_id_str.data() + source_id_str.size(), id);
        if (ec == std::errc{} && ptr == source_id_str.data() + source_id_str.size()) {
            return find_source_rule(id);
        }
    }

    for (const auto& rule : rules) {
        if (rule.aidoku_id == source_id_str) {
            return &rule;
        }
    }

    return nullptr;
}

} // namespace transform
