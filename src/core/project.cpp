#include "dls/project.hpp"
#include "dls/netlist.hpp"
#include "dls/legacy_json.hpp"
#include "dls/storage.hpp"
#include "dls/yaml.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <fstream>
#include <set>
#include <stdexcept>
#include <unordered_set>

namespace dls {
namespace {

std::string folded(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (const char character : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
    }
    return out;
}

PinDescription pin(std::string name, int id, float x, float y, int bits, PinDirection direction = PinDirection::Input) {
    PinDescription p;
    p.name = std::move(name);
    p.id = id;
    p.position = {x, y};
    p.bit_count = bits;
    p.direction = direction;
    return p;
}

ChipDescription builtin(std::string name, ChipType type, std::vector<PinDescription> in, std::vector<PinDescription> out,
                        Vec2 size = {1.4F, 1.0F}, Color colour = {0.22F, 0.24F, 0.28F, 1.0F},
                        std::string short_name = {}) {
    ChipDescription d;
    d.name = std::move(name);
    d.short_name = short_name.empty() ? d.name : std::move(short_name);
    d.chip_type = type;
    d.size = size;
    d.colour = colour;
    for (auto& pin : in) pin.direction = PinDirection::Input;
    for (auto& pin : out) pin.direction = PinDirection::Output;
    d.input_pins = std::move(in);
    d.output_pins = std::move(out);
    return d;
}

std::optional<ChipDescription> make_builtin(std::string_view requested) {
    const auto n = folded(requested);
    if (n == "nand") return builtin("NAND", ChipType::Nand,
        {pin("A",0,-0.7F,0.2F,1), pin("B",1,-0.7F,-0.2F,1)}, {pin("OUT",2,0.7F,0,1)},
        {1.4F,1.0F}, {0.55F,0.24F,0.22F,1.0F}, "NAND");
    if (n == "3-state buffer" || n == "tri-state buffer") return builtin("3-STATE BUFFER", ChipType::TriStateBuffer,
        {pin("IN",0,-0.7F,0.2F,1), pin("EN",1,-0.7F,-0.2F,1)}, {pin("OUT",2,0.7F,0,1)},
        {1.4F,1.0F}, {0.43F,0.34F,0.58F,1.0F}, "3STATE");
    if (n == "clock") return builtin("CLOCK", ChipType::Clock, {}, {pin("OUT",0,0.7F,0,1)},
        {1.4F,1.0F}, {0.20F,0.42F,0.56F,1.0F}, "CLK");
    if (n == "pulse") return builtin("PULSE", ChipType::Pulse, {pin("IN",0,-0.7F,0,1)}, {pin("OUT",1,0.7F,0,1)},
        {1.4F,1.0F}, {0.23F,0.48F,0.55F,1.0F}, "PULSE");
    if (n == "capacitor") return builtin("CAPACITOR", ChipType::Capacitor,
        {pin("D",0,-0.7F,0.22F,1), pin("STORE",1,-0.7F,-0.22F,1)}, {pin("Q",2,0.7F,0,1)},
        {1.4F,1.0F}, {0.48F,0.43F,0.20F,1.0F}, "C");
    if (n == "key") return builtin("KEY", ChipType::Key, {}, {pin("OUT",0,0.7F,0,1)},
        {1.4F,1.0F}, {0.32F,0.42F,0.28F,1.0F}, "KEY");

    if (n == "4-1bit") return builtin("4-1BIT", ChipType::Split4To1Bit, {pin("IN",0,-0.8F,0,4)},
        {pin("3",1,0.8F,0.3F,1), pin("2",2,0.8F,0.1F,1), pin("1",3,0.8F,-0.1F,1), pin("0",4,0.8F,-0.3F,1)}, {1.6F,1.2F}, {0.24F,0.36F,0.54F,1.0F}, "SPL4");
    if (n == "8-1bit") return builtin("8-1BIT", ChipType::Split8To1Bit, {pin("IN",0,-0.8F,0,8)},
        {pin("7",1,0.8F,0.7F,1), pin("6",2,0.8F,0.5F,1), pin("5",3,0.8F,0.3F,1), pin("4",4,0.8F,0.1F,1),
         pin("3",5,0.8F,-0.1F,1), pin("2",6,0.8F,-0.3F,1), pin("1",7,0.8F,-0.5F,1), pin("0",8,0.8F,-0.7F,1)}, {1.6F,1.8F}, {0.24F,0.36F,0.54F,1.0F}, "SPL8");
    if (n == "8-4bit") return builtin("8-4BIT", ChipType::Split8To4Bit, {pin("IN",0,-0.8F,0,8)},
        {pin("HI",1,0.8F,0.25F,4), pin("LO",2,0.8F,-0.25F,4)}, {1.6F,1.0F}, {0.24F,0.36F,0.54F,1.0F}, "S8/4");
    if (n == "1-4bit") return builtin("1-4BIT", ChipType::Merge1To4Bit,
        {pin("3",0,-0.8F,0.3F,1), pin("2",1,-0.8F,0.1F,1), pin("1",2,-0.8F,-0.1F,1), pin("0",3,-0.8F,-0.3F,1)},
        {pin("OUT",4,0.8F,0,4)}, {1.6F,1.2F}, {0.25F,0.40F,0.50F,1.0F}, "JOIN4");
    if (n == "1-8bit") return builtin("1-8BIT", ChipType::Merge1To8Bit,
        {pin("7",0,-0.8F,0.7F,1), pin("6",1,-0.8F,0.5F,1), pin("5",2,-0.8F,0.3F,1), pin("4",3,-0.8F,0.1F,1),
         pin("3",4,-0.8F,-0.1F,1), pin("2",5,-0.8F,-0.3F,1), pin("1",6,-0.8F,-0.5F,1), pin("0",7,-0.8F,-0.7F,1)},
        {pin("OUT",8,0.8F,0,8)}, {1.6F,1.8F}, {0.25F,0.40F,0.50F,1.0F}, "JOIN8");
    if (n == "4-8bit") return builtin("4-8BIT", ChipType::Merge4To8Bit,
        {pin("HI",0,-0.8F,0.25F,4), pin("LO",1,-0.8F,-0.25F,4)}, {pin("OUT",2,0.8F,0,8)}, {1.6F,1.0F}, {0.25F,0.40F,0.50F,1.0F}, "JOIN4/8");

    if (n == "in-1") return builtin("IN-1", ChipType::In1Bit, {}, {pin("OUT",0,0.7F,0,1)});
    if (n == "in-4") return builtin("IN-4", ChipType::In4Bit, {}, {pin("OUT",0,0.7F,0,4)});
    if (n == "in-8") return builtin("IN-8", ChipType::In8Bit, {}, {pin("OUT",0,0.7F,0,8)});
    if (n == "out-1") return builtin("OUT-1", ChipType::Out1Bit, {pin("IN",0,-0.7F,0,1)}, {});
    if (n == "out-4") return builtin("OUT-4", ChipType::Out4Bit, {pin("IN",0,-0.7F,0,4)}, {});
    if (n == "out-8") return builtin("OUT-8", ChipType::Out8Bit, {pin("IN",0,-0.7F,0,8)}, {});

    if (n == "bus-1") return builtin("BUS-1", ChipType::Bus1Bit, {pin("IN",0,-0.7F,0,1)}, {pin("OUT",1,0.7F,0,1)});
    if (n == "bus-4") return builtin("BUS-4", ChipType::Bus4Bit, {pin("IN",0,-0.7F,0,4)}, {pin("OUT",1,0.7F,0,4)});
    if (n == "bus-8") return builtin("BUS-8", ChipType::Bus8Bit, {pin("IN",0,-0.7F,0,8)}, {pin("OUT",1,0.7F,0,8)});
    if (n == "bus terminus-1") return builtin("BUS TERMINUS-1", ChipType::BusTerminus1Bit, {pin("IN",0,-0.7F,0,1)}, {});
    if (n == "bus terminus-4") return builtin("BUS TERMINUS-4", ChipType::BusTerminus4Bit, {pin("IN",0,-0.7F,0,4)}, {});
    if (n == "bus terminus-8") return builtin("BUS TERMINUS-8", ChipType::BusTerminus8Bit, {pin("IN",0,-0.7F,0,8)}, {});

    if (n == "rom 256×16" || n == "rom 256x16") return builtin("ROM 256×16", ChipType::Rom256x16,
        {pin("ADDR",0,-1.0F,0,8)}, {pin("HI",1,1.0F,0.25F,8), pin("LO",2,1.0F,-0.25F,8)}, {2.0F,1.4F});
    if (n == "ram-8" || n == "ram 8-bit" || n == "dev_ram_8bit") return builtin("RAM-8", ChipType::DevRam8Bit,
        {pin("ADDR",0,-1.0F,0.45F,8), pin("DATA",1,-1.0F,0.15F,8), pin("WRITE",2,-1.0F,-0.15F,1), pin("EN",3,-1.0F,-0.45F,1)},
        {pin("OUT",4,1.0F,0,8)}, {2.0F,1.6F});

    if (n == "led") return builtin("LED", ChipType::DisplayLED, {pin("IN",0,-0.7F,0,1)}, {});
    if (n == "rgb display") return builtin("RGB DISPLAY", ChipType::DisplayRGB,
        {pin("R",0,-0.8F,0.3F,8), pin("G",1,-0.8F,0,8), pin("B",2,-0.8F,-0.3F,8)}, {}, {1.6F,1.4F});
    if (n == "dot display") return builtin("DOT DISPLAY", ChipType::DisplayDot,
        {pin("X",0,-0.8F,0.2F,8), pin("Y",1,-0.8F,-0.2F,8)}, {}, {1.6F,1.2F});
    if (n == "7-segment") return builtin("7-SEGMENT", ChipType::SevenSegmentDisplay, {pin("IN",0,-0.8F,0,8)}, {}, {1.6F,1.6F});
    if (n == "buzzer") return builtin("BUZZER", ChipType::Buzzer, {pin("IN",0,-0.7F,0,1)}, {});
    return std::nullopt;
}

const PinDescription* pin_in(const ChipDescription& d, int pin_id) {
    for (const auto& p : d.input_pins) if (p.id == pin_id) return &p;
    for (const auto& p : d.output_pins) if (p.id == pin_id) return &p;
    return nullptr;
}

const PinDescription* root_pin_owner(const ChipDescription& d, int owner_id) {
    for (const auto& p : d.input_pins) if (p.id == owner_id) return &p;
    for (const auto& p : d.output_pins) if (p.id == owner_id) return &p;
    return nullptr;
}

} // namespace

void ChipLibrary::clear() { chips_.clear(); }
void ChipLibrary::add(ChipDescription description) { chips_.insert_or_assign(folded(description.name), std::move(description)); }
const ChipDescription* ChipLibrary::find(std::string_view name) const {
    auto it = chips_.find(folded(name));
    return it == chips_.end() ? nullptr : &it->second;
}
ChipDescription* ChipLibrary::find_mutable(std::string_view name) {
    auto it = chips_.find(folded(name));
    return it == chips_.end() ? nullptr : &it->second;
}
std::vector<std::string> ChipLibrary::names() const {
    std::vector<std::string> out;
    out.reserve(chips_.size());
    for (const auto& [_, chip] : chips_) out.push_back(chip.name);
    std::sort(out.begin(), out.end());
    return out;
}

bool Project::requires_migration(const std::filesystem::path& directory) {
    const auto root = std::filesystem::absolute(directory);
    return !std::filesystem::exists(root / "project.yaml") && std::filesystem::exists(root / "ProjectDescription.json");
}

void Project::migrate_legacy(const std::filesystem::path& directory) {
    const auto root = std::filesystem::absolute(directory);
    if (std::filesystem::exists(root / "project.yaml")) return;

    const auto legacy_project_path = root / "ProjectDescription.json";
    const auto legacy_chips_dir = root / "Chips";
    if (!std::filesystem::exists(legacy_project_path)) {
        throw std::runtime_error("legacy ProjectDescription.json not found in " + root.string());
    }
    if (!std::filesystem::is_directory(legacy_chips_dir)) {
        throw std::runtime_error("legacy Chips directory not found in " + root.string());
    }

    const auto description = import_legacy_project_document(Json::load(legacy_project_path));
    std::vector<ChipDescription> chips;
    for (const auto& entry : std::filesystem::directory_iterator(legacy_chips_dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
        auto chip = import_legacy_chip_document(Json::load(entry.path()));
        if (chip.name.empty()) chip.name = entry.path().stem().string();
        chips.push_back(std::move(chip));
    }
    std::sort(chips.begin(), chips.end(), [](const auto& left, const auto& right) { return left.name < right.name; });

    const auto staging = root / ".dls-yaml-migration";
    std::filesystem::remove_all(staging);
    std::filesystem::create_directories(staging / "chips");
    try {
        for (const auto& chip : chips) {
            save_yaml(chip_to_storage(chip), staging / "chips" / (chip.name + ".yaml"));
        }
        // The project marker is written last even inside staging. A partially
        // written conversion can never become the active project format.
        save_yaml(project_to_storage(description), staging / "project.yaml");

        const auto verified = Project::load(staging);
        const auto issues = verified.validate();
        if (!issues.empty()) {
            std::string message = "refusing to migrate invalid legacy project";
            for (const auto& issue : issues) message += "\n" + issue.chip + ": " + issue.message;
            throw std::runtime_error(message);
        }
        if (dump_yaml(project_to_storage(verified.description())) != dump_yaml(project_to_storage(description))) {
            throw std::runtime_error("project metadata changed during legacy migration");
        }
        if (verified.chips().names().size() != chips.size()) {
            throw std::runtime_error("chip set changed during legacy migration");
        }
        for (const auto& expected : chips) {
            const auto* actual = verified.chips().find(expected.name);
            if (!actual || dump_yaml(chip_to_storage(*actual)) != dump_yaml(chip_to_storage(expected))) {
                throw std::runtime_error("chip changed during legacy migration: " + expected.name);
            }
        }

        const auto active_chips = root / "chips";
        if (std::filesystem::exists(active_chips)) std::filesystem::remove_all(active_chips);
        std::filesystem::rename(staging / "chips", active_chips);
        // Activation happens only here, after the complete staged project has
        // been reloaded and validated through the current YAML implementation.
        std::filesystem::rename(staging / "project.yaml", root / "project.yaml");
        std::filesystem::remove_all(staging);

        // Legacy JSON is an import source, not a second supported storage mode.
        // Once the verified YAML marker is active, remove the historical files.
        std::filesystem::remove(legacy_project_path);
        for (const auto& entry : std::filesystem::directory_iterator(legacy_chips_dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".json") std::filesystem::remove(entry.path());
        }
        if (std::filesystem::is_empty(legacy_chips_dir)) std::filesystem::remove(legacy_chips_dir);
    } catch (...) {
        std::filesystem::remove_all(staging);
        throw;
    }
}

Project Project::load(const std::filesystem::path& directory) {
    const auto root = std::filesystem::absolute(directory);
    if (!std::filesystem::exists(root / "project.yaml")) {
        if (std::filesystem::exists(root / "ProjectDescription.json")) {
            // New versions never operate a legacy project in place. Opening it
            // crosses the one-way import boundary before any other feature runs.
            migrate_legacy(root);
        } else {
            throw std::runtime_error("project.yaml not found in " + root.string());
        }
    }

    Project project;
    project.directory_ = root;
    project.description_ = project_from_storage(load_yaml(root / "project.yaml"));
    const auto chips_dir = root / "chips";
    if (!std::filesystem::is_directory(chips_dir)) throw std::runtime_error("chip directory not found in " + root.string());
    for (const auto& entry : std::filesystem::directory_iterator(chips_dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".yaml") continue;
        auto chip = chip_from_storage(load_yaml(entry.path()));
        if (chip.name.empty()) chip.name = entry.path().stem().string();
        project.chips_.add(std::move(chip));
    }

    // Compute the complete custom-chip hierarchy before any simulator or
    // semantic-zoom renderer is created.  The graph is finite iff there is no
    // recursive custom-chip dependency; a cycle has no finite maximum depth,
    // so reject it here with the dependency path instead of relying on an
    // arbitrary recursion guard later.
    std::unordered_map<std::string, int> visit; // 0 unseen, 1 active, 2 done
    std::vector<std::string> stack;
    std::function<int(std::string_view)> depth_of = [&](std::string_view requested) -> int {
        const auto key = folded(requested);
        if (const auto known = project.hierarchy_depths_.find(key); known != project.hierarchy_depths_.end()) return known->second;
        if (visit[key] == 1) {
            std::string cycle;
            auto first = std::find_if(stack.begin(), stack.end(), [&](const std::string& name) { return folded(name) == key; });
            for (auto it = first; it != stack.end(); ++it) { if (!cycle.empty()) cycle += " -> "; cycle += *it; }
            if (!cycle.empty()) cycle += " -> ";
            cycle += std::string(requested);
            throw std::runtime_error("recursive custom-chip hierarchy has no finite depth: " + cycle);
        }
        const auto* chip = project.chips_.find(requested);
        if (!chip) return 0;
        visit[key] = 1;
        stack.push_back(chip->name);
        int depth = 0;
        for (const auto& sub : chip->subchips) {
            if (!project.chips_.find(sub.name)) continue;
            depth = std::max(depth, 1 + depth_of(sub.name));
        }
        stack.pop_back();
        visit[key] = 2;
        project.hierarchy_depths_[key] = depth;
        project.maximum_hierarchy_depth_ = std::max(project.maximum_hierarchy_depth_, depth);
        return depth;
    };
    for (const auto& name : project.chips_.names()) (void)depth_of(name);
    return project;
}

void Project::save_project_description() const {
    save_yaml(project_to_storage(description_), directory_ / "project.yaml");
}

void Project::save_chip(std::string_view name) const {
    const auto* chip = chips_.find(name);
    if (!chip) throw std::runtime_error("cannot save unknown chip: " + std::string(name));
    save_yaml(chip_to_storage(*chip), directory_ / "chips" / (chip->name + ".yaml"));
}

void Project::save_all() const {
    for (const auto& name : chips_.names()) save_chip(name);
    save_project_description();
}


int Project::hierarchy_depth(std::string_view chip_name) const {
    const auto it = hierarchy_depths_.find(folded(chip_name));
    if (it == hierarchy_depths_.end()) throw std::runtime_error("unknown chip hierarchy depth: " + std::string(chip_name));
    return it->second;
}

std::vector<ValidationIssue> Project::validate() const {
    std::vector<ValidationIssue> issues;

    // The project document is an index, not an alternative source of truth.
    // Keep its chip catalogue consistent with the chip documents.
    {
        std::unordered_set<std::string> described;
        for (const auto& name : description_.custom_chip_names) {
            const auto key = folded(name);
            if (!described.insert(key).second) issues.push_back({"project", "duplicate custom chip name '" + name + "'"});
            if (!chips_.find(name)) issues.push_back({"project", "listed custom chip does not exist: '" + name + "'"});
        }
        for (const auto& name : chips_.names()) {
            if (!described.contains(folded(name))) issues.push_back({"project", "custom chip is not listed: '" + name + "'"});
        }
    }

    const auto finite_vec=[](Vec2 value) { return std::isfinite(value.x) && std::isfinite(value.y); };
    const auto finite_color=[](Color value) {
        return std::isfinite(value.r) && std::isfinite(value.g) && std::isfinite(value.b) && std::isfinite(value.a);
    };

    for (const auto& name : chips_.names()) {
        const auto* chip = chips_.find(name);
        if (!chip) continue;

        if (!finite_vec(chip->size) || chip->size.x <= 0.0F || chip->size.y <= 0.0F)
            issues.push_back({chip->name, "chip size must be finite and positive"});
        if (!finite_color(chip->colour)) issues.push_back({chip->name, "chip colour contains a non-finite component"});

        std::unordered_set<int> root_pin_ids;
        auto validate_root_pin=[&](const PinDescription& pin, std::string_view direction) {
            if (!root_pin_ids.insert(pin.id).second)
                issues.push_back({chip->name, "duplicate root pin ID " + std::to_string(pin.id)});
            if (pin.bit_count < 1 || pin.bit_count > 16)
                issues.push_back({chip->name, std::string(direction) + " pin '" + pin.name + "' has unsupported width " + std::to_string(pin.bit_count)});
            if (!finite_vec(pin.position))
                issues.push_back({chip->name, std::string(direction) + " pin '" + pin.name + "' has a non-finite position"});
        };
        for (const auto& pin : chip->input_pins) validate_root_pin(pin, "input");
        for (const auto& pin : chip->output_pins) validate_root_pin(pin, "output");

        std::unordered_map<int, const SubChipDescription*> sub_by_id;
        std::unordered_set<int> ids;
        for (const auto& s : chip->subchips) {
            if (!ids.insert(s.id).second) issues.push_back({chip->name, "duplicate subchip ID " + std::to_string(s.id)});
            if (root_pin_ids.contains(s.id))
                issues.push_back({chip->name, "subchip ID " + std::to_string(s.id) + " collides with a root pin ID and makes PinAddress ambiguous"});
            sub_by_id[s.id] = &s;
            if (!chips_.find(s.name) && !is_builtin_name(s.name)) issues.push_back({chip->name, "unknown subchip type '" + s.name + "'"});
            if (!finite_vec(s.position)) issues.push_back({chip->name, "subchip " + std::to_string(s.id) + " has a non-finite position"});
            if (s.colour_override && !finite_color(*s.colour_override))
                issues.push_back({chip->name, "subchip " + std::to_string(s.id) + " has a non-finite colour override"});
        }

        auto resolve_width = [&](PinAddress a) -> std::optional<int> {
            if (a.pin_id == 0) {
                if (const auto* root = root_pin_owner(*chip, a.pin_owner_id)) return root->bit_count;
            }
            auto it = sub_by_id.find(a.pin_owner_id);
            if (it == sub_by_id.end()) return std::nullopt;
            if (const auto* type = chips_.find(it->second->name)) {
                if (const auto* p = pin_in(*type, a.pin_id)) return p->bit_count;
                return std::nullopt;
            }
            if (auto built = builtin_description(it->second->name)) {
                if (const auto* p = pin_in(*built, a.pin_id)) return p->bit_count;
            }
            return std::nullopt;
        };

        for (std::size_t i = 0; i < chip->wires.size(); ++i) {
            const auto& w = chip->wires[i];
            if (w.points.size() < 2)
                issues.push_back({chip->name, "wire " + std::to_string(i) + " has fewer than two geometry points"});
            for (const auto point : w.points) if (!finite_vec(point)) {
                issues.push_back({chip->name, "wire " + std::to_string(i) + " has a non-finite geometry point"});
                break;
            }
            if (w.connected_wire_index >= 0) {
                if (w.connected_wire_index >= static_cast<int>(chip->wires.size())) {
                    issues.push_back({chip->name, "wire " + std::to_string(i) + " references out-of-range ConnectedWireIndex " + std::to_string(w.connected_wire_index)});
                } else if (w.connected_wire_index == static_cast<int>(i)) {
                    issues.push_back({chip->name, "wire " + std::to_string(i) + " connects to itself"});
                } else {
                    const auto& parent=chip->wires[static_cast<std::size_t>(w.connected_wire_index)];
                    const auto segment_count=parent.points.size() > 1 ? parent.points.size()-1 : 0;
                    if (w.connected_wire_segment_index < 0 || static_cast<std::size_t>(w.connected_wire_segment_index) >= segment_count)
                        issues.push_back({chip->name, "wire " + std::to_string(i) + " has invalid ConnectedWireSegmentIndex " + std::to_string(w.connected_wire_segment_index)});
                }
            } else if (w.connected_wire_segment_index >= 0) {
                issues.push_back({chip->name, "wire " + std::to_string(i) + " has a segment index without ConnectedWireIndex"});
            }
            const auto src = resolve_width(w.source);
            const auto dst = resolve_width(w.target);
            if (!src) issues.push_back({chip->name, "wire " + std::to_string(i) + " has unresolved source pin"});
            if (!dst) issues.push_back({chip->name, "wire " + std::to_string(i) + " has unresolved target pin"});
            if (src && dst && *src != *dst) {
                issues.push_back({chip->name, "wire " + std::to_string(i) + " bit width mismatch " + std::to_string(*src) + " -> " + std::to_string(*dst)});
            }
        }

        try {
            (void)Netlist::compile(chips_, *chip);
        } catch (const std::exception& error) {
            issues.push_back({chip->name, std::string("netlist: ") + error.what()});
        }
    }
    return issues;
}

std::optional<ChipDescription> builtin_description(std::string_view name) { return make_builtin(name); }
bool is_builtin_name(std::string_view name) { return make_builtin(name).has_value(); }

} // namespace dls
