#include "core/gunzip.hpp"

#include <cstdint>
#include <libdeflate.h>
#include <memory>

#include "core/limits.hpp"

namespace core::gunzip {

struct DecompressorDeleter {
    auto operator()(libdeflate_decompressor* d) const noexcept { libdeflate_free_decompressor(d); }
};

using DecompressorPtr = std::unique_ptr<libdeflate_decompressor, DecompressorDeleter>;

[[nodiscard]] static auto get_isize(std::span<const std::byte> compressed) noexcept
    -> std::expected<std::uint32_t, Error> {
    constexpr auto min_gzip_size = 18zu;

    if (compressed.empty()) {
        return std::unexpected{Error::EmptyFile};
    }
    if (compressed.size() < 2 || compressed[0] != std::byte{0x1F} ||
        compressed[1] != std::byte{0x8B}) {
        return std::unexpected{Error::InvalidHeader};
    }
    if (compressed.size() < min_gzip_size) {
        return std::unexpected{Error::InvalidFooter};
    }

    auto isize_bytes = compressed.last(4);
    return (std::to_integer<std::uint32_t>(isize_bytes[0])) |
           (std::to_integer<std::uint32_t>(isize_bytes[1]) << 8) |
           (std::to_integer<std::uint32_t>(isize_bytes[2]) << 16) |
           (std::to_integer<std::uint32_t>(isize_bytes[3]) << 24);
}

[[nodiscard]] auto decompress(std::span<const std::byte> compressed) noexcept
    -> std::expected<std::vector<std::byte>, Error> {
    if (compressed.size() > limits::max_compressed_size) {
        return std::unexpected{Error::InputTooLarge};
    }

    const auto isize = get_isize(compressed);
    if (!isize) {
        return std::unexpected{isize.error()};
    }

    if (*isize > limits::max_uncompressed_size) {
        return std::unexpected{Error::OutputTooLarge};
    }

    // Theoretical maximum expansion ratio for DEFLATE is 1032:1 (RFC 1951).
    constexpr auto max_expansion_ratio = 1032zu;
    constexpr auto slack = 4096zu;
    if (static_cast<std::size_t>(*isize) > compressed.size() * max_expansion_ratio + slack) {
        return std::unexpected{Error::CorruptedData};
    }

    DecompressorPtr decompressor(libdeflate_alloc_decompressor());
    if (!decompressor) {
        return std::unexpected{Error::FailedDecompressorAlloc};
    }

    std::vector<std::byte> output;
    try {
        output.resize(*isize);
    } catch (const std::bad_alloc&) {
        return std::unexpected{Error::FailedOutputAlloc};
    }

    std::size_t out_nbytes_avail{};

    std::byte dummy{};
    void* const out_ptr = output.empty() ? &dummy : output.data();

    const libdeflate_result result = libdeflate_gzip_decompress(decompressor.get(),
                                                                compressed.data(),
                                                                compressed.size(),
                                                                out_ptr,
                                                                output.size(),
                                                                &out_nbytes_avail);

    if (result != LIBDEFLATE_SUCCESS) {
        return std::unexpected{Error::CorruptedData};
    }

    if (out_nbytes_avail != output.size()) {
        output.resize(out_nbytes_avail);
    }

    return output;
}

} // namespace core::gunzip
