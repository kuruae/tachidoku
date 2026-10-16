#include "gunzip.hpp"

#include <libdeflate.h>
#include <memory>

#include "limits.hpp"

namespace gunzip {

struct DecompressorDeleter {
    void operator()(libdeflate_decompressor* d) const noexcept {
        libdeflate_free_decompressor(d);
    }
};

using DecompressorPtr = std::unique_ptr<libdeflate_decompressor, DecompressorDeleter>;

[[nodiscard]] static auto get_isize(std::span<const std::byte> compressed) noexcept
    -> std::expected<std::uint32_t, Error> {
    constexpr auto min_gzip_size = 18zu;

    if (compressed.empty()) {
        return std::unexpected{Error::EmptyFile};
    }
    if (compressed.size() < min_gzip_size) {
        return std::unexpected{Error::InvalidFooter};
    }
    if (compressed[0] != std::byte{0x1F} || compressed[1] != std::byte{0x8B}) {
        return std::unexpected{Error::InvalidHeader};
    }

    auto isize_bytes = compressed.last(4);
    return (std::to_integer<std::uint32_t>(isize_bytes[0])) |
           (std::to_integer<std::uint32_t>(isize_bytes[1]) << 8) |
           (std::to_integer<std::uint32_t>(isize_bytes[2]) << 16) |
           (std::to_integer<std::uint32_t>(isize_bytes[3]) << 24);
}

[[nodiscard]] auto decompress(std::span<const std::byte> compressed) noexcept
    -> std::expected<std::vector<std::byte>, Error> {
    if (compressed.size() > max_compressed_size) {
        return std::unexpected{Error::InputTooLarge};
    }

    const auto isize = get_isize(compressed);
    if (!isize) {
        return std::unexpected{isize.error()};
    }

    if (*isize > max_uncompressed_size) {
        return std::unexpected{Error::OutputTooLarge};
    }

    DecompressorPtr decompressor(libdeflate_alloc_decompressor());
    if (!decompressor) {
        return std::unexpected{Error::FailedDecompressorAlloc};
    }

    std::vector<std::byte> output(*isize);
    std::size_t out_nbytes_avail{};

    const libdeflate_result result = libdeflate_gzip_decompress(decompressor.get(),
                                                                compressed.data(),
                                                                compressed.size(),
                                                                output.data(),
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

} // namespace gunzip
