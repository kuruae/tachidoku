#pragma once

#include <expected>
#include <filesystem>
#include <span>
#include <string_view>
#include <utility>

namespace core {

enum struct MmapError {
    OpenFailed,
    StatFailed,
    EmptyFile,
    MmapFailed,
};

struct MappedFile {
    MappedFile() noexcept = default;
    ~MappedFile() noexcept;

    MappedFile(const MappedFile&) = delete;
    auto operator=(const MappedFile&) -> MappedFile = delete;

    MappedFile(MappedFile&& other) noexcept
        : data_(std::exchange(other.data_, nullptr)), size_(std::exchange(other.size_, 0)) {}

    auto operator=(MappedFile&& other) noexcept -> MappedFile& {
        if (this != &other) {
            reset();
            data_ = std::exchange(other.data_, nullptr);
            size_ = std::exchange(other.size_, 0);
        }
        return *this;
    }

    [[nodiscard]] operator std::span<const std::byte>() const noexcept { return bytes(); }

    [[nodiscard]] static auto open(const std::filesystem::path& path)
        -> std::expected<MappedFile, MmapError>;

    [[nodiscard]] auto bytes() const noexcept -> std::span<const std::byte> {
        return {data_, size_};
    }
    [[nodiscard]] auto size() const noexcept -> std::size_t { return size_; }

private:
    auto reset() noexcept -> void;
    MappedFile(const std::byte* data, std::size_t size) noexcept;
    const std::byte* data_{};
    std::size_t size_{};
};

} // namespace core
