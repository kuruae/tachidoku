#include <cstddef>
#include <cstdint>
#include <glaze/glaze.hpp>
#include <span>
#include <string>
#include <tuple>

#include "pipeline/convert.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span(data, size));

    const pipeline::ConvertOptions opts_default{};
    auto res1 = pipeline::convert_mihon_to_aidoku(bytes, opts_default);
    if (res1) {
        std::string json_buffer;
        std::ignore = glz::write_json(res1->backup, json_buffer);
    }

    const pipeline::ConvertOptions opts_alt{
        .skip_unmapped_sources = true,
        .unmapped_source_id = "fuzz_unmapped",
        .infer_viewer_and_nsfw = false,
        .backup_date = 1234567890,
    };
    auto res2 = pipeline::convert_mihon_to_aidoku(bytes, opts_alt);
    if (res2) {
        std::string json_buffer;
        std::ignore = glz::write_json(res2->backup, json_buffer);
    }

    return 0;
}
