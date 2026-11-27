#include "formats/mihon/backup.hpp"

#include <utility>

#include "core/limits.hpp"

namespace mihon {
namespace {

using pb::WireType;
using Status = std::expected<void, pb::Error>;

// guard for known field, wrong wire type
[[nodiscard]] auto expect_wire(const pb::Tag& tag, WireType wanted) noexcept -> Status {
    if (tag.wire_type != wanted) {
        return std::unexpected{pb::Error::InvalidWireType};
    }
    return {};
}

[[nodiscard]] auto read_blob(pb::ByteReader& r)
    -> std::expected<std::vector<std::byte>, pb::Error> {
    auto bytes = r.read_len_bytes();
    if (!bytes) {
        return std::unexpected{bytes.error()};
    }
    return std::vector<std::byte>(bytes->begin(), bytes->end());
}

template <typename T, typename U>
    requires std::is_assignable_v<T&, U&&>
[[nodiscard]] auto
assign(T& out, std::expected<U, pb::Error>&& value) noexcept(std::is_nothrow_assignable_v<T&, U&&>)
    -> Status {
    if (!value) {
        return std::unexpected{value.error()};
    }
    out = std::move(*value);
    return {};
}

template <typename T, typename U>
    requires requires(std::vector<T>& vec, U&& val) { vec.push_back(std::forward<U>(val)); }
[[nodiscard]] auto append(std::vector<T>& out,
                          std::expected<U, pb::Error>&& value,
                          std::size_t max_limit = 0) -> Status {
    if (!value) {
        return std::unexpected{value.error()};
    }
    if (max_limit > 0 && out.size() >= max_limit) {
        return std::unexpected{pb::Error::ResourceLimitExceeded};
    }
    out.push_back(std::move(*value));
    return {};
}

// Handles both packed (LengthDelimited) and unpacked (Varint) repeated int64 fields
// (such as `repeated int64 categories = 17` in BackupManga)
[[nodiscard]] auto read_repeated_int64(pb::ByteReader& r,
                                       const pb::Tag& tag,
                                       std::vector<std::int64_t>& out) -> Status {
    if (tag.wire_type == WireType::Varint) {
        return append(out, r.read_int64());
    }
    if (tag.wire_type == WireType::LengthDelimited) {
        auto bytes = r.read_len_bytes();
        if (!bytes) {
            return std::unexpected{bytes.error()};
        }
        pb::ByteReader sub{*bytes};
        while (!sub.empty()) {
            auto v = sub.read_int64();
            if (!v) {
                return std::unexpected{v.error()};
            }
            if (out.size() >= core::limits::max_categories) {
                return std::unexpected{pb::Error::ResourceLimitExceeded};
            }
            out.push_back(*v);
        }
        return {};
    }
    return std::unexpected{pb::Error::InvalidWireType};
}

auto parse_chapter(std::span<const std::byte> bytes) -> std::expected<Chapter, pb::Error> {
    pb::ByteReader reader{bytes};
    Chapter ch{};

    while (!reader.empty()) {
        auto tag = pb::read_tag(reader);
        if (!tag) {
            return std::unexpected{tag.error()};
        }

        Status st{};
        switch (tag->field_number) {
            case 1:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(ch.url, reader.read_string());
                });
                break;
            case 2:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(ch.name, reader.read_string());
                });
                break;
            case 3:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(ch.scanlator, reader.read_string());
                });
                break;
            case 4:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(ch.read, reader.read_bool());
                });
                break;
            case 5:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(ch.bookmark, reader.read_bool());
                });
                break;
            case 6:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(ch.last_page_read, reader.read_int64());
                });
                break;
            case 7:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(ch.date_fetch, reader.read_int64());
                });
                break;
            case 8:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(ch.date_upload, reader.read_int64());
                });
                break;
            case 9:
                st = expect_wire(*tag, WireType::Fixed32).and_then([&] {
                    return assign(ch.chapter_number, reader.read_float());
                });
                break;
            case 10:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(ch.source_order, reader.read_int64());
                });
                break;
            case 13:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(ch.memo, read_blob(reader));
                });
                break;
            default:
                st = pb::skip_field(reader, tag->wire_type);
                break;
        }

        if (!st) {
            return std::unexpected{st.error()};
        }
    }

    return ch;
}

auto parse_tracking(std::span<const std::byte> bytes) -> std::expected<Tracking, pb::Error> {
    pb::ByteReader reader{bytes};
    Tracking trk{};

    while (!reader.empty()) {
        auto tag = pb::read_tag(reader);
        if (!tag) {
            return std::unexpected{tag.error()};
        }

        Status st{};
        switch (tag->field_number) {
            case 1:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(trk.sync_id, reader.read_int32());
                });
                break;
            case 2:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(trk.library_id, reader.read_int64());
                });
                break;
            case 3:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(trk.media_id_int, reader.read_int32());
                });
                break;
            case 4:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(trk.tracking_url, reader.read_string());
                });
                break;
            case 5:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(trk.title, reader.read_string());
                });
                break;
            case 6:
                st = expect_wire(*tag, WireType::Fixed32).and_then([&] {
                    return assign(trk.last_chapter_read, reader.read_float());
                });
                break;
            case 7:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(trk.total_chapters, reader.read_int32());
                });
                break;
            case 8:
                st = expect_wire(*tag, WireType::Fixed32).and_then([&] {
                    return assign(trk.score, reader.read_float());
                });
                break;
            case 9:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(trk.status, reader.read_int32());
                });
                break;
            case 10:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(trk.started_reading_date, reader.read_int64());
                });
                break;
            case 11:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(trk.finished_reading_date, reader.read_int64());
                });
                break;
            case 12:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(trk.is_private, reader.read_bool());
                });
                break;
            case 100:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(trk.media_id, reader.read_int64());
                });
                break;
            default:
                st = pb::skip_field(reader, tag->wire_type);
                break;
        }

        if (!st) {
            return std::unexpected{st.error()};
        }
    }

    return trk;
}

auto parse_history(std::span<const std::byte> bytes) -> std::expected<History, pb::Error> {
    pb::ByteReader reader{bytes};
    History h{};

    while (!reader.empty()) {
        auto tag = pb::read_tag(reader);
        if (!tag) {
            return std::unexpected{tag.error()};
        }

        Status st{};
        switch (tag->field_number) {
            case 1:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(h.url, reader.read_string());
                });
                break;
            case 2:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(h.last_read, reader.read_int64());
                });
                break;
            case 3:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(h.read_duration, reader.read_int64());
                });
                break;
            default:
                st = pb::skip_field(reader, tag->wire_type);
                break;
        }

        if (!st) {
            return std::unexpected{st.error()};
        }
    }

    return h;
}

auto parse_category(std::span<const std::byte> bytes) -> std::expected<Category, pb::Error> {
    pb::ByteReader reader{bytes};
    Category cat{};

    while (!reader.empty()) {
        auto tag = pb::read_tag(reader);
        if (!tag) {
            return std::unexpected{tag.error()};
        }

        Status st{};
        switch (tag->field_number) {
            case 1:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(cat.name, reader.read_string());
                });
                break;
            case 2:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(cat.order, reader.read_int64());
                });
                break;
            case 3:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(cat.id, reader.read_int64());
                });
                break;
            case 100:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(cat.flags, reader.read_int64());
                });
                break;
            default:
                st = pb::skip_field(reader, tag->wire_type);
                break;
        }

        if (!st) {
            return std::unexpected{st.error()};
        }
    }

    return cat;
}

auto parse_source(std::span<const std::byte> bytes) -> std::expected<Source, pb::Error> {
    pb::ByteReader reader{bytes};
    Source src{};

    while (!reader.empty()) {
        auto tag = pb::read_tag(reader);
        if (!tag) {
            return std::unexpected{tag.error()};
        }

        Status st{};
        switch (tag->field_number) {
            case 1:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(src.name, reader.read_string());
                });
                break;
            case 2:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(src.source_id, reader.read_int64());
                });
                break;
            default:
                st = pb::skip_field(reader, tag->wire_type);
                break;
        }

        if (!st) {
            return std::unexpected{st.error()};
        }
    }

    return src;
}

auto parse_manga(std::span<const std::byte> bytes) -> std::expected<Manga, pb::Error> {
    pb::ByteReader reader{bytes};
    Manga manga{};

    while (!reader.empty()) {
        auto tag = pb::read_tag(reader);
        if (!tag) {
            return std::unexpected{tag.error()};
        }

        Status st{};
        switch (tag->field_number) {
            case 1:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.source, reader.read_int64());
                });
                break;
            case 2:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(manga.url, reader.read_string());
                });
                break;
            case 3:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(manga.title, reader.read_string());
                });
                break;
            case 4:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(manga.artist, reader.read_string());
                });
                break;
            case 5:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(manga.author, reader.read_string());
                });
                break;
            case 6:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(manga.description, reader.read_string());
                });
                break;
            case 7:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return append(manga.genre, reader.read_string());
                });
                break;
            case 8:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.status, reader.read_int32());
                });
                break;
            case 9:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(manga.thumbnail_url, reader.read_string());
                });
                break;
            case 13:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.date_added, reader.read_int64());
                });
                break;
            case 14:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.viewer, reader.read_int32());
                });
                break;
            case 16:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return reader.read_len_bytes().and_then([&](auto sub) {
                        return append(manga.chapters,
                                      parse_chapter(sub),
                                      core::limits::max_chapters_per_manga);
                    });
                });
                break;
            case 17:
                st = read_repeated_int64(reader, *tag, manga.categories);
                break;
            case 18:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return reader.read_len_bytes().and_then([&](auto sub) {
                        return append(manga.tracking,
                                      parse_tracking(sub),
                                      core::limits::max_tracks_per_manga);
                    });
                });
                break;
            case 100:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.favorite, reader.read_bool());
                });
                break;
            case 101:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.chapter_flags, reader.read_int32());
                });
                break;
            case 103:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.viewer_flags, reader.read_int32());
                });
                break;
            case 104:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return reader.read_len_bytes().and_then([&](auto sub) {
                        return append(
                            manga.history, parse_history(sub), core::limits::max_history_per_manga);
                    });
                });
                break;
            case 105:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.update_strategy, reader.read_int32());
                });
                break;
            case 106:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.last_modified_at, reader.read_int64());
                });
                break;
            case 107:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.favorite_modified_at, reader.read_int64());
                });
                break;
            case 108:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return append(manga.excluded_scanlators, reader.read_string());
                });
                break;
            case 109:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.version, reader.read_int64());
                });
                break;
            case 110:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(manga.notes, reader.read_string());
                });
                break;
            case 111:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.initialized, reader.read_bool());
                });
                break;
            case 112:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return assign(manga.memo, read_blob(reader));
                });
                break;
            case 113:
                st = expect_wire(*tag, WireType::Varint).and_then([&] {
                    return assign(manga.next_update, reader.read_int64());
                });
                break;
            default:
                st = pb::skip_field(reader, tag->wire_type);
                break;
        }

        if (!st) {
            return std::unexpected{st.error()};
        }
    }

    return manga;
}

} // namespace

auto parse_backup(std::span<const std::byte> bytes) -> std::expected<Backup, pb::Error> {
    pb::ByteReader reader{bytes};
    Backup backup{};

    while (!reader.empty()) {
        auto tag = pb::read_tag(reader);
        if (!tag) {
            return std::unexpected{tag.error()};
        }

        Status st{};
        switch (tag->field_number) {
            case 1:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return reader.read_len_bytes().and_then([&](auto sub) {
                        return append(
                            backup.backup_manga, parse_manga(sub), core::limits::max_backup_manga);
                    });
                });
                break;
            case 2:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return reader.read_len_bytes().and_then([&](auto sub) {
                        return append(backup.backup_categories,
                                      parse_category(sub),
                                      core::limits::max_categories);
                    });
                });
                break;
            case 101:
                st = expect_wire(*tag, WireType::LengthDelimited).and_then([&] {
                    return reader.read_len_bytes().and_then([&](auto sub) {
                        return append(
                            backup.backup_sources, parse_source(sub), core::limits::max_sources);
                    });
                });
                break;
            default:
                st = pb::skip_field(reader, tag->wire_type);
                break;
        }

        if (!st) {
            return std::unexpected{st.error()};
        }
    }

    return backup;
}

} // namespace mihon
