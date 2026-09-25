#pragma once

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <span>
#include <system_error>
#include <vector>

auto dump_data(const std::filesystem::path &dest_path, std::span<const std::byte> bytes)
    -> void {

    std::ofstream file(dest_path, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        throw std::system_error(errno, std::generic_category(),
                                "Failed to open " + dest_path.string());
    }

    file.exceptions(std::ios::badbit | std::ios::failbit);

    file.write(reinterpret_cast<const char *>(bytes.data()),
               static_cast<std::streamsize>(bytes.size_bytes()));
}
