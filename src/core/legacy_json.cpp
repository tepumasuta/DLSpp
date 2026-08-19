#include "dls/legacy_json.hpp"

#include <initializer_list>
#include <string_view>

namespace dls {
namespace {

Json extensions_without(const Json& json, std::initializer_list<std::string_view> known) {
    if (!json.is_object()) return Json::object{};
    auto extensions = json.as_object();
    for (const auto key : known) extensions.erase(std::string(key));
    return extensions;
}

Vec2 legacy_vec2(const Json& json) {
    return {
        static_cast<float>(json_number(json, "x", 0.0)),
        static_cast<float>(json_number(json, "y", 0.0)),
    };
}

Color legacy_color(const Json& json) {
    return {
        static_cast<float>(json_number(json, "r", 0.0)),
        static_cast<float>(json_number(json, "g", 0.0)),
        static_cast<float>(json_number(json, "b", 0.0)),
        static_cast<float>(json_number(json, "a", 1.0)),
    };
}

PinAddress legacy_pin_address(const Json& json) {
    return {json_int(json, "PinID"), json_int(json, "PinOwnerID")};
}

PinDescription legacy_pin(const Json& json, PinDirection direction) {
    PinDescription out;
    out.name = json_string(json, "Name");
    out.id = json_int(json, "ID");
    if (json.contains("Position")) out.position = legacy_vec2(json.at("Position"));
    out.bit_count = json_int(json, "BitCount", 1);
    out.colour = json_int(json, "Colour");
    out.value_display_mode = json_int(json, "ValueDisplayMode");
    out.direction = direction;
    out.raw = extensions_without(json, {
        std::string_view{"Name"}, "ID", "Position", "BitCount", "Colour", "ValueDisplayMode",
    });
    return out;
}

SubChipDescription legacy_subchip(const Json& json) {
    SubChipDescription out;
    out.name = json_string(json, "Name");
    out.id = json_int(json, "ID");
    if (json.contains("Label") && json.at("Label").is_string()) out.label = json.at("Label").as_string();
    if (json.contains("Group") && json.at("Group").is_string()) out.group = json.at("Group").as_string();
    if (json.contains("SemanticID") && json.at("SemanticID").is_string()) out.semantic_id = json.at("SemanticID").as_string();
    if (json.contains("ImplementationID") && json.at("ImplementationID").is_string()) out.implementation_id = json.at("ImplementationID").as_string();
    if (json.contains("Position")) out.position = legacy_vec2(json.at("Position"));
    if (json.contains("ColourOverride") && json.at("ColourOverride").is_object()) out.colour_override = legacy_color(json.at("ColourOverride"));
    if (json.contains("OutputPinColourInfo") && json.at("OutputPinColourInfo").is_array()) {
        for (const auto& item : json.at("OutputPinColourInfo").as_array()) {
            out.output_pin_colours.push_back({json_int(item, "PinColour"), json_int(item, "PinID")});
        }
    }
    if (json.contains("InternalData")) out.internal_data = json.at("InternalData");
    out.raw = extensions_without(json, {
        std::string_view{"Name"}, "ID", "Label", "Group", "SemanticID", "ImplementationID", "Position",
        "ColourOverride", "OutputPinColourInfo", "InternalData",
    });
    return out;
}

WireDescription legacy_wire(const Json& json) {
    WireDescription out;
    if (json.contains("SourcePinAddress")) out.source = legacy_pin_address(json.at("SourcePinAddress"));
    if (json.contains("TargetPinAddress")) out.target = legacy_pin_address(json.at("TargetPinAddress"));
    out.connection_type = json_int(json, "ConnectionType");
    out.connected_wire_index = json_int(json, "ConnectedWireIndex", -1);
    out.connected_wire_segment_index = json_int(json, "ConnectedWireSegmentIndex", -1);
    if (json.contains("Points") && json.at("Points").is_array()) {
        for (const auto& point : json.at("Points").as_array()) out.points.push_back(legacy_vec2(point));
    }
    out.raw = extensions_without(json, {
        std::string_view{"SourcePinAddress"}, "TargetPinAddress", "ConnectionType",
        "ConnectedWireIndex", "ConnectedWireSegmentIndex", "Points",
    });
    return out;
}

StarredItem legacy_star(const Json& json) {
    StarredItem out;
    out.name = json_string(json, "Name");
    out.collection = json_bool(json, "IsCollection");
    out.raw = extensions_without(json, {std::string_view{"Name"}, "IsCollection"});
    return out;
}

ChipCollection legacy_collection(const Json& json) {
    ChipCollection out;
    out.name = json_string(json, "Name");
    out.open = json_bool(json, "IsToggledOpen");
    if (json.contains("Chips") && json.at("Chips").is_array()) {
        for (const auto& chip : json.at("Chips").as_array()) {
            if (chip.is_string()) out.chips.push_back(chip.as_string());
        }
    }
    out.raw = extensions_without(json, {std::string_view{"Name"}, "IsToggledOpen", "Chips"});
    return out;
}

} // namespace

ChipDescription import_legacy_chip_document(const Json& json) {
    ChipDescription out;
    out.dls_version = json_string(json, "DLSVersion");
    out.name = json_string(json, "Name");
    out.short_name = json_string(json, "ShortName");
    out.description = json_string(json, "Description");
    out.math_model = json_string(json, "MathModel");
    out.name_location = static_cast<NameDisplayLocation>(json_int(json, "NameLocation", static_cast<int>(NameDisplayLocation::Centre)));
    out.chip_type = static_cast<ChipType>(json_int(json, "ChipType", static_cast<int>(ChipType::Custom)));
    if (json.contains("Size")) out.size = legacy_vec2(json.at("Size"));
    if (json.contains("Colour")) out.colour = legacy_color(json.at("Colour"));

    if (json.contains("InputPins") && json.at("InputPins").is_array()) {
        for (const auto& item : json.at("InputPins").as_array()) out.input_pins.push_back(legacy_pin(item, PinDirection::Input));
    }
    if (json.contains("OutputPins") && json.at("OutputPins").is_array()) {
        for (const auto& item : json.at("OutputPins").as_array()) out.output_pins.push_back(legacy_pin(item, PinDirection::Output));
    }
    if (json.contains("SubChips") && json.at("SubChips").is_array()) {
        for (const auto& item : json.at("SubChips").as_array()) out.subchips.push_back(legacy_subchip(item));
    }
    if (json.contains("Wires") && json.at("Wires").is_array()) {
        for (const auto& item : json.at("Wires").as_array()) out.wires.push_back(legacy_wire(item));
    }
    if (json.contains("Displays") && json.at("Displays").is_array()) {
        for (const auto& item : json.at("Displays").as_array()) out.displays.push_back({item});
    }

    if (json.contains("LayoutModel") && json.at("LayoutModel").is_string()) out.layout_model = json.at("LayoutModel").as_string();
    if (json.contains("FunctionalGroupOrder") && json.at("FunctionalGroupOrder").is_array()) {
        for (const auto& group : json.at("FunctionalGroupOrder").as_array()) {
            if (group.is_string()) out.functional_groups.push_back(group.as_string());
        }
    }
    if (json.contains("ProgramRomModelBacked") && json.at("ProgramRomModelBacked").is_bool()) {
        out.program_rom_model_backed = json.at("ProgramRomModelBacked").as_bool();
    }

    out.raw = extensions_without(json, {
        std::string_view{"DLSVersion"}, "Name", "ShortName", "Description", "MathModel", "NameLocation", "ChipType", "Size", "Colour",
        "InputPins", "OutputPins", "SubChips", "Wires", "Displays", "LayoutModel", "FunctionalGroupOrder", "ProgramRomModelBacked",
    });
    return out;
}

ProjectDescription import_legacy_project_document(const Json& json) {
    ProjectDescription out;
    out.project_name = json_string(json, "ProjectName");
    out.dls_version_last_saved = json_string(json, "DLSVersion_LastSaved");
    out.dls_version_earliest_compatible = json_string(json, "DLSVersion_EarliestCompatible");
    if (json.contains("AllCustomChipNames") && json.at("AllCustomChipNames").is_array()) {
        for (const auto& item : json.at("AllCustomChipNames").as_array()) {
            if (item.is_string()) out.custom_chip_names.push_back(item.as_string());
        }
    }
    out.main_pin_names_display_mode = json_int(json, "Prefs_MainPinNamesDisplayMode", 1);
    out.chip_pin_names_display_mode = json_int(json, "Prefs_ChipPinNamesDisplayMode", 1);
    out.grid_display_mode = json_int(json, "Prefs_GridDisplayMode", 1);
    out.snapping = json_int(json, "Prefs_Snapping", 1);
    out.straight_wires = json_int(json, "Prefs_StraightWires", 1);
    out.sim_paused = json_bool(json, "Prefs_SimPaused", false);
    out.sim_target_steps_per_second = json_int(json, "Prefs_SimTargetStepsPerSecond", 60);
    out.sim_steps_per_clock_tick = json_int(json, "Prefs_SimStepsPerClockTick", 1);
    if (json.contains("CreationTime") && json.at("CreationTime").is_string()) out.created_at = json.at("CreationTime").as_string();
    if (json.contains("LastSaveTime") && json.at("LastSaveTime").is_string()) out.last_saved_at = json.at("LastSaveTime").as_string();
    if (json.contains("StarredList") && json.at("StarredList").is_array()) {
        for (const auto& item : json.at("StarredList").as_array()) out.stars.push_back(legacy_star(item));
    }
    if (json.contains("ChipCollections") && json.at("ChipCollections").is_array()) {
        for (const auto& item : json.at("ChipCollections").as_array()) out.collections.push_back(legacy_collection(item));
    }
    out.raw = extensions_without(json, {
        std::string_view{"ProjectName"}, "DLSVersion_LastSaved", "DLSVersion_EarliestCompatible", "CreationTime", "LastSaveTime",
        "Prefs_MainPinNamesDisplayMode", "Prefs_ChipPinNamesDisplayMode", "Prefs_GridDisplayMode", "Prefs_Snapping", "Prefs_StraightWires",
        "Prefs_SimPaused", "Prefs_SimTargetStepsPerSecond", "Prefs_SimStepsPerClockTick", "AllCustomChipNames", "StarredList", "ChipCollections",
    });
    return out;
}

} // namespace dls
