#pragma once

#include "dls/model.hpp"

namespace dls {

inline constexpr int storage_format_version = 1;
inline constexpr std::string_view project_storage_format = "dls-project";
inline constexpr std::string_view chip_storage_format = "dls-chip";

[[nodiscard]] Json project_to_storage(const ProjectDescription& value);
[[nodiscard]] ProjectDescription project_from_storage(const Json& value);
[[nodiscard]] Json chip_to_storage(const ChipDescription& value);
[[nodiscard]] ChipDescription chip_from_storage(const Json& value);

} // namespace dls
