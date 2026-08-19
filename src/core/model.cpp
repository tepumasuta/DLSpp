#include "dls/model.hpp"

#include <algorithm>
#include <cmath>

namespace dls {
namespace {

Json merge_raw(Json raw) {
    if (!raw.is_object()) return Json::object{};
    return raw;
}

bool loaded_object(const Json& raw) { return raw.is_object(); }

void set_float_preserving(Json& json, std::string_view key, float value) {
    if(json.contains(key) && json.at(key).is_number() && static_cast<float>(json.at(key).as_number())==value) return;
    json[std::string(key)]=static_cast<double>(value);
}

void set_int_preserving(Json& json, std::string_view key, int value) {
    if(json.contains(key) && json.at(key).is_number()) {
        try { if(json.at(key).as_int()==value) return; } catch(const std::runtime_error&) {}
    }
    json[std::string(key)]=value;
}

Json vec2_preserving(Vec2 value, const Json* raw) {
    Json json=raw && raw->is_object()?*raw:Json::object{};
    set_float_preserving(json,"x",value.x);
    set_float_preserving(json,"y",value.y);
    return json;
}

Json color_preserving(Color value, const Json* raw) {
    Json json=raw && raw->is_object()?*raw:Json::object{};
    set_float_preserving(json,"r",value.r);
    set_float_preserving(json,"g",value.g);
    set_float_preserving(json,"b",value.b);
    set_float_preserving(json,"a",value.a);
    return json;
}

} // namespace

Vec2 vec2_from_json(const Json& json) {
    return {
        static_cast<float>(json_number(json, "x", 0.0)),
        static_cast<float>(json_number(json, "y", 0.0))
    };
}

Color color_from_json(const Json& json) {
    return {
        static_cast<float>(json_number(json, "r", 0.0)),
        static_cast<float>(json_number(json, "g", 0.0)),
        static_cast<float>(json_number(json, "b", 0.0)),
        static_cast<float>(json_number(json, "a", 1.0))
    };
}

PinAddress pin_address_from_json(const Json& json) {
    return {json_int(json, "PinID"), json_int(json, "PinOwnerID")};
}

PinDescription pin_description_from_json(const Json& json) {
    PinDescription out;
    out.raw = json;
    out.name = json_string(json, "Name");
    out.id = json_int(json, "ID");
    if (json.contains("Position")) out.position = vec2_from_json(json.at("Position"));
    out.bit_count = json_int(json, "BitCount", 1);
    out.colour = json_int(json, "Colour");
    out.value_display_mode = json_int(json, "ValueDisplayMode");
    return out;
}

SubChipDescription subchip_from_json(const Json& json) {
    SubChipDescription out;
    out.raw = json;
    out.name = json_string(json, "Name");
    out.id = json_int(json, "ID");
    if (json.contains("Label") && json.at("Label").is_string()) out.label = json.at("Label").as_string();
    if (json.contains("Group") && json.at("Group").is_string()) out.group = json.at("Group").as_string();
    if (json.contains("Position")) out.position = vec2_from_json(json.at("Position"));
    if (json.contains("ColourOverride") && json.at("ColourOverride").is_object()) out.colour_override = color_from_json(json.at("ColourOverride"));
    if (json.contains("OutputPinColourInfo") && json.at("OutputPinColourInfo").is_array()) {
        for (const auto& item : json.at("OutputPinColourInfo").as_array()) {
            out.output_pin_colours.push_back({json_int(item, "PinColour"), json_int(item, "PinID")});
        }
    }
    if (json.contains("InternalData")) out.internal_data = json.at("InternalData");
    return out;
}

WireDescription wire_from_json(const Json& json) {
    WireDescription out;
    out.raw = json;
    if (json.contains("SourcePinAddress")) out.source = pin_address_from_json(json.at("SourcePinAddress"));
    if (json.contains("TargetPinAddress")) out.target = pin_address_from_json(json.at("TargetPinAddress"));
    out.connection_type = json_int(json, "ConnectionType");
    out.connected_wire_index = json_int(json, "ConnectedWireIndex", -1);
    out.connected_wire_segment_index = json_int(json, "ConnectedWireSegmentIndex", -1);
    if (json.contains("Points") && json.at("Points").is_array()) {
        for (const auto& item : json.at("Points").as_array()) out.points.push_back(vec2_from_json(item));
    }
    return out;
}

ChipDescription chip_from_json(const Json& json) {
    ChipDescription out;
    out.raw = json;
    out.dls_version = json_string(json, "DLSVersion");
    out.name = json_string(json, "Name");
    out.short_name = json_string(json, "ShortName");
    out.description = json_string(json, "Description");
    out.math_model = json_string(json, "MathModel");
    out.name_location = static_cast<NameDisplayLocation>(json_int(json, "NameLocation", 0));
    out.chip_type = static_cast<ChipType>(json_int(json, "ChipType", 0));
    if (json.contains("Size")) out.size = vec2_from_json(json.at("Size"));
    if (json.contains("Colour")) out.colour = color_from_json(json.at("Colour"));
    if (json.contains("InputPins") && json.at("InputPins").is_array()) {
        for (const auto& item : json.at("InputPins").as_array()) { auto pin = pin_description_from_json(item); pin.direction = PinDirection::Input; out.input_pins.push_back(std::move(pin)); }
    }
    if (json.contains("OutputPins") && json.at("OutputPins").is_array()) {
        for (const auto& item : json.at("OutputPins").as_array()) { auto pin = pin_description_from_json(item); pin.direction = PinDirection::Output; out.output_pins.push_back(std::move(pin)); }
    }
    if (json.contains("SubChips") && json.at("SubChips").is_array()) {
        for (const auto& item : json.at("SubChips").as_array()) out.subchips.push_back(subchip_from_json(item));
    }
    if (json.contains("Wires") && json.at("Wires").is_array()) {
        for (const auto& item : json.at("Wires").as_array()) out.wires.push_back(wire_from_json(item));
    }
    if (json.contains("Displays") && json.at("Displays").is_array()) {
        for (const auto& item : json.at("Displays").as_array()) out.displays.push_back({item});
    }
    return out;
}

ProjectDescription project_from_json(const Json& json) {
    ProjectDescription out;
    out.raw = json;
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
    return out;
}

std::string chip_type_name(ChipType type) {
    switch (type) {
        case ChipType::Custom: return "Custom";
        case ChipType::Nand: return "NAND";
        case ChipType::TriStateBuffer: return "3-STATE BUFFER";
        case ChipType::Clock: return "CLOCK";
        case ChipType::Pulse: return "PULSE";
        case ChipType::Capacitor: return "CAPACITOR";
        case ChipType::DevRam8Bit: return "RAM-8";
        case ChipType::Rom256x16: return "ROM 256×16";
        case ChipType::SevenSegmentDisplay: return "7-SEGMENT";
        case ChipType::DisplayRGB: return "RGB DISPLAY";
        case ChipType::DisplayDot: return "DOT DISPLAY";
        case ChipType::DisplayLED: return "LED";
        case ChipType::Merge1To4Bit: return "1-4BIT";
        case ChipType::Merge1To8Bit: return "1-8BIT";
        case ChipType::Merge4To8Bit: return "4-8BIT";
        case ChipType::Split4To1Bit: return "4-1BIT";
        case ChipType::Split8To4Bit: return "8-4BIT";
        case ChipType::Split8To1Bit: return "8-1BIT";
        case ChipType::In1Bit: return "IN-1";
        case ChipType::In4Bit: return "IN-4";
        case ChipType::In8Bit: return "IN-8";
        case ChipType::Out1Bit: return "OUT-1";
        case ChipType::Out4Bit: return "OUT-4";
        case ChipType::Out8Bit: return "OUT-8";
        case ChipType::Key: return "KEY";
        case ChipType::Bus1Bit: return "BUS-1";
        case ChipType::BusTerminus1Bit: return "BUS TERMINUS-1";
        case ChipType::Bus4Bit: return "BUS-4";
        case ChipType::BusTerminus4Bit: return "BUS TERMINUS-4";
        case ChipType::Bus8Bit: return "BUS-8";
        case ChipType::BusTerminus8Bit: return "BUS TERMINUS-8";
        case ChipType::Buzzer: return "BUZZER";
    }
    return "Unknown";
}


} // namespace dls
