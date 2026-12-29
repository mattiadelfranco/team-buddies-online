// kept_parts.h - a file of BUDDIES.DAT can be a "BIND", files put together. What our texts have of its parts is left out here.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace converter {

// The same kind of file with those of its parts, by their names, that `is_kept` says yes to
std::vector<uint8_t> with_parts(const std::vector<uint8_t>& file, const std::function<bool(const std::string& name)>& is_kept);

} // namespace converter
