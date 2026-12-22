#pragma once
// Saving and loading styles as JSON. Files carry a format version; any field
// missing from a file keeps its default, so older files still load after new
// layers are added.

#include <string>

#include "style/style.h"

namespace style {

inline constexpr int kFormatVersion = 1;

std::string toJson(const Style& s);
// Parses `json` into `out`. On failure returns false, sets `error`, leaves `out` untouched.
bool fromJson(const std::string& json, Style& out, std::string& error);

bool saveFile(const Style& s, const std::string& path, std::string& error);
bool loadFile(const std::string& path, Style& out, std::string& error);

}  // namespace style
