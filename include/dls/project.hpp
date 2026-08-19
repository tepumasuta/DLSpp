#pragma once

#include "dls/model.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace dls {

class ChipLibrary {
public:
    void clear();
    void add(ChipDescription description);
    [[nodiscard]] const ChipDescription* find(std::string_view name) const;
    [[nodiscard]] ChipDescription* find_mutable(std::string_view name);
    [[nodiscard]] std::vector<std::string> names() const;

private:
    std::unordered_map<std::string, ChipDescription> chips_;
};

struct ValidationIssue {
    std::string chip;
    std::string message;
};

class Project {
public:
    static Project load(const std::filesystem::path& directory);
    [[nodiscard]] static bool requires_migration(const std::filesystem::path& directory);
    static void migrate_legacy(const std::filesystem::path& directory);

    void save_project_description() const;
    void save_chip(std::string_view name) const;
    void save_all() const;

    [[nodiscard]] const std::filesystem::path& directory() const noexcept { return directory_; }
    [[nodiscard]] const ProjectDescription& description() const noexcept { return description_; }
    [[nodiscard]] ProjectDescription& description() noexcept { return description_; }
    [[nodiscard]] const ChipLibrary& chips() const noexcept { return chips_; }
    [[nodiscard]] ChipLibrary& chips() noexcept { return chips_; }

    [[nodiscard]] std::vector<ValidationIssue> validate() const;
    [[nodiscard]] int hierarchy_depth(std::string_view chip_name) const;
    [[nodiscard]] int maximum_hierarchy_depth() const noexcept { return maximum_hierarchy_depth_; }

private:
    std::filesystem::path directory_;
    ProjectDescription description_;
    ChipLibrary chips_;
    std::unordered_map<std::string, int> hierarchy_depths_;
    int maximum_hierarchy_depth_{};
};

[[nodiscard]] std::optional<ChipDescription> builtin_description(std::string_view name);
[[nodiscard]] bool is_builtin_name(std::string_view name);

} // namespace dls
