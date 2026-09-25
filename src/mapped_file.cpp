#include "mapped_file.hpp"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

MappedFile::MappedFile(const std::byte *data, std::size_t size) noexcept
    : data_(data), size_(size) {}

MappedFile::~MappedFile() noexcept { reset(); }

MappedFile::MappedFile(MappedFile &&other) noexcept
    : data_(std::exchange(other.data_, nullptr)), size_(std::exchange(other.size_, 0)) {}

auto MappedFile::operator=(MappedFile &&other) noexcept -> MappedFile & {
    if (this != &other) {
        reset();
        data_ = std::exchange(other.data_, nullptr);
        size_ = std::exchange(other.size_, 0);
    }
    return *this;
}

auto MappedFile::reset() noexcept -> void {
    if (data_ != nullptr && data_ != MAP_FAILED) {
        ::munmap(const_cast<std::byte *>(data_), size_);
        data_ = nullptr;
        size_ = 0;
    }
}

auto MappedFile::open(std::string_view path) -> std::expected<MappedFile, MmapError> {
    int fd = ::open(path.data(), O_RDONLY);
    if (fd < 0)
        return std::unexpected{MmapError::OpenFailed};

    struct stat st{};
    if (::fstat(fd, &st) != 0) {
        ::close(fd);
        return std::unexpected{MmapError::StatFailed};
    }

    if (st.st_size == 0) {
        ::close(fd);
        return std::unexpected{MmapError::EmptyFile};
    }

    const auto size = static_cast<std::size_t>(st.st_size);
    void *addr = ::mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);

    if (addr == MAP_FAILED)
        return std::unexpected{MmapError::MmapFailed};

    return MappedFile(static_cast<const std::byte *>(addr), size);
}
