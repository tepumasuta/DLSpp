#pragma once

#include "dls/model.hpp"

namespace dls {

// Historical DLS JSON is intentionally import-only. These functions exist so
// old projects can cross the format boundary once; there is no inverse API.
[[nodiscard]] ProjectDescription import_legacy_project_document(const Json& json);
[[nodiscard]] ChipDescription import_legacy_chip_document(const Json& json);

} // namespace dls
