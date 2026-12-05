#include "formats/mihon/backup.hpp"

#include "pb/decode.hpp"

namespace mihon {
namespace {

[[nodiscard]] auto parse_chapter(std::span<const std::byte> bytes)
    -> std::expected<Chapter, pb::Error> {
    return pb::decode<Chapter>(bytes,
                               pb::field<1>(&Chapter::url),
                               pb::field<2>(&Chapter::name),
                               pb::field<3>(&Chapter::scanlator),
                               pb::field<4>(&Chapter::read),
                               pb::field<5>(&Chapter::bookmark),
                               pb::field<6>(&Chapter::last_page_read),
                               pb::field<7>(&Chapter::date_fetch),
                               pb::field<8>(&Chapter::date_upload),
                               pb::field<9>(&Chapter::chapter_number),
                               pb::field<10>(&Chapter::source_order),
                               pb::field<13>(&Chapter::memo));
}

[[nodiscard]] auto parse_tracking(std::span<const std::byte> bytes)
    -> std::expected<Tracking, pb::Error> {
    return pb::decode<Tracking>(bytes,
                                pb::field<1>(&Tracking::sync_id),
                                pb::field<2>(&Tracking::library_id),
                                pb::field<3>(&Tracking::media_id_int),
                                pb::field<4>(&Tracking::tracking_url),
                                pb::field<5>(&Tracking::title),
                                pb::field<6>(&Tracking::last_chapter_read),
                                pb::field<7>(&Tracking::total_chapters),
                                pb::field<8>(&Tracking::score),
                                pb::field<9>(&Tracking::status),
                                pb::field<10>(&Tracking::started_reading_date),
                                pb::field<11>(&Tracking::finished_reading_date),
                                pb::field<12>(&Tracking::is_private),
                                pb::field<100>(&Tracking::media_id));
}

[[nodiscard]] auto parse_history(std::span<const std::byte> bytes)
    -> std::expected<History, pb::Error> {
    return pb::decode<History>(bytes,
                               pb::field<1>(&History::url),
                               pb::field<2>(&History::last_read),
                               pb::field<3>(&History::read_duration));
}

[[nodiscard]] auto parse_category(std::span<const std::byte> bytes)
    -> std::expected<Category, pb::Error> {
    return pb::decode<Category>(bytes,
                                pb::field<1>(&Category::name),
                                pb::field<2>(&Category::order),
                                pb::field<3>(&Category::id),
                                pb::field<100>(&Category::flags));
}

[[nodiscard]] auto parse_source(std::span<const std::byte> bytes)
    -> std::expected<Source, pb::Error> {
    return pb::decode<Source>(bytes,
                              pb::field<1>(&Source::name),
                              pb::field<2>(&Source::source_id));
}

[[nodiscard]] auto parse_manga(std::span<const std::byte> bytes)
    -> std::expected<Manga, pb::Error> {
    return pb::decode<Manga>(bytes,
                             pb::field<1>(&Manga::source),
                             pb::field<2>(&Manga::url),
                             pb::field<3>(&Manga::title),
                             pb::field<4>(&Manga::artist),
                             pb::field<5>(&Manga::author),
                             pb::field<6>(&Manga::description),
                             pb::field<7>(&Manga::genre),
                             pb::field<8>(&Manga::status),
                             pb::field<9>(&Manga::thumbnail_url),
                             pb::field<13>(&Manga::date_added),
                             pb::field<14>(&Manga::viewer),
                             pb::field<16>(&Manga::chapters, parse_chapter),
                             pb::field<17>(&Manga::categories),
                             pb::field<18>(&Manga::tracking, parse_tracking),
                             pb::field<100>(&Manga::favorite),
                             pb::field<101>(&Manga::chapter_flags),
                             pb::field<103>(&Manga::viewer_flags),
                             pb::field<104>(&Manga::history, parse_history),
                             pb::field<105>(&Manga::update_strategy),
                             pb::field<106>(&Manga::last_modified_at),
                             pb::field<107>(&Manga::favorite_modified_at),
                             pb::field<108>(&Manga::excluded_scanlators),
                             pb::field<109>(&Manga::version),
                             pb::field<110>(&Manga::notes),
                             pb::field<111>(&Manga::initialized),
                             pb::field<112>(&Manga::memo),
                             pb::field<113>(&Manga::next_update));
}

} // namespace

auto parse_backup(std::span<const std::byte> bytes) -> std::expected<Backup, pb::Error> {
    return pb::decode<Backup>(bytes,
                              pb::field<1>(&Backup::backup_manga, parse_manga),
                              pb::field<2>(&Backup::backup_categories, parse_category),
                              pb::field<101>(&Backup::backup_sources, parse_source));
}

} // namespace mihon
