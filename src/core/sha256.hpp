#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace portal {

// Lower-case hex SHA-256 of a buffer.
std::string sha256_hex(const void* data, std::size_t len);

// Lower-case hex SHA-256 of a file; empty string if it cannot be read.
std::string sha256_file_hex(const std::string& path);

}  // namespace portal
