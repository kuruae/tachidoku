#pragma once

#include <expected>
#include <span>
#include <string_view>

enum class MmapError {
    OpenFailed,
    StatFailed,
    EmptyFile,
    MmapFailed,
};

class MappedFile {
  public:
    MappedFile() noexcept = default;
    ~MappedFile() noexcept;

    MappedFile(const MappedFile &) = delete;
    auto operator=(const MappedFile &) -> MappedFile = delete;

    MappedFile(MappedFile &&other) noexcept;
    auto operator=(MappedFile &&other) noexcept -> MappedFile &;

    [[nodiscard]] operator std::span<const std::byte>() const noexcept { return bytes(); }

    [[nodiscard]] static auto open(std::string_view path)
        -> std::expected<MappedFile, MmapError>;

    [[nodiscard]] auto bytes() const noexcept -> std::span<const std::byte> {
        return {data_, size_};
    }
    [[nodiscard]] auto size() const noexcept -> std::size_t { return size_; }

  private:
    auto reset() noexcept -> void;
    MappedFile(const std::byte *data, std::size_t size) noexcept;
    const std::byte *data_{};
    std::size_t size_{};
};
