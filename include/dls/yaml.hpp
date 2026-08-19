#pragma once

#include "dls/json.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace dls {

// YAML is the persisted syntax for DLS++ projects.  The in-memory generic
// value is shared with the legacy JSON importer so migration does not need a
// second dynamically typed tree.
[[nodiscard]] Json parse_yaml(std::string_view text);
[[nodiscard]] Json load_yaml(const std::filesystem::path& path);
[[nodiscard]] std::string dump_yaml(const Json& value);
void save_yaml(const Json& value, const std::filesystem::path& path);

} // namespace dls
