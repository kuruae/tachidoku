#pragma once

#include <expected>
#include <span>
#include <vector>

namespace gunzip {

enum struct Error {
    InvalidHeader,
    InvalidFooter,
    EmptyFile,
    CorruptedData,
    FailedDecompressorAlloc,
    FailedOutputAlloc,
    InputTooLarge,
    OutputTooLarge,
};

[[nodiscard]] auto decompress(std::span<const std::byte> compressed) noexcept
    -> std::expected<std::vector<std::byte>, Error>;

} // namespace gunzip
