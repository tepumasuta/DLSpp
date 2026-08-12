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

Json vec2_to_json(Vec2 value) { return vec2_preserving(value,nullptr); }

Color color_from_json(const Json& json) {
    return {
        static_cast<float>(json_number(json, "r", 0.0)),
        static_cast<float>(json_number(json, "g", 0.0)),
        static_cast<float>(json_number(json, "b", 0.0)),
        static_cast<float>(json_number(json, "a", 1.0))
    };
}

Json color_to_json(Color value) { return color_preserving(value,nullptr); }

PinAddress pin_address_from_json(const Json& json) {
    return {json_int(json, "PinID"), json_int(json, "PinOwnerID")};
}

Json pin_address_to_json(PinAddress value) {
    return Json::object{{"PinID", value.pin_id}, {"PinOwnerID", value.pin_owner_id}};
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

Json pin_description_to_json(const PinDescription& value) {
    Json json = merge_raw(value.raw);
    const bool loaded=loaded_object(value.raw);
    json["Name"] = value.name;
    set_int_preserving(json,"ID",value.id);
    if(!loaded || value.raw.contains("Position") || value.position.x!=0.0F || value.position.y!=0.0F) {
        const Json* raw_position=value.raw.is_object() && value.raw.contains("Position")?&value.raw.at("Position"):nullptr;
        json["Position"] = vec2_preserving(value.position,raw_position);
    }
    if(!loaded || value.raw.contains("BitCount") || value.bit_count!=1) set_int_preserving(json,"BitCount",value.bit_count);
    if(!loaded || value.raw.contains("Colour") || value.colour!=0) set_int_preserving(json,"Colour",value.colour);
    if(!loaded || value.raw.contains("ValueDisplayMode") || value.value_display_mode!=0) set_int_preserving(json,"ValueDisplayMode",value.value_display_mode);
    return json;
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

Json subchip_to_json(const SubChipDescription& value) {
    Json json = merge_raw(value.raw);
    const bool loaded=loaded_object(value.raw);
    json["Name"] = value.name;
    set_int_preserving(json,"ID",value.id);
    if(value.label) json["Label"] = *value.label;
    else if(!loaded) { /* optional: omit for new unlabeled instances */ }
    if(value.group) json["Group"] = *value.group;
    const Json* raw_position=value.raw.is_object() && value.raw.contains("Position")?&value.raw.at("Position"):nullptr;
    json["Position"] = vec2_preserving(value.position,raw_position);
    if(value.colour_override) {
        const Json* raw_colour=value.raw.is_object() && value.raw.contains("ColourOverride")?&value.raw.at("ColourOverride"):nullptr;
        json["ColourOverride"] = color_preserving(*value.colour_override,raw_colour);
    }
    if(!value.output_pin_colours.empty()) {
        Json::array colours;
        for (const auto& info : value.output_pin_colours)
            colours.emplace_back(Json::object{{"PinColour", info.pin_colour}, {"PinID", info.pin_id}});
        json["OutputPinColourInfo"] = std::move(colours);
    } else if(!loaded) {
        // New instances omit an empty optional colour list. Loaded instances
        // keep the raw value exactly: in Digital-Logic-Sim, null and [] are
        // distinct serialized forms even though both mean no overrides here.
        json.as_object().erase("OutputPinColourInfo");
    }
    if(!value.internal_data.is_null() || (loaded && value.raw.contains("InternalData"))) json["InternalData"] = value.internal_data;
    return json;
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

Json wire_to_json(const WireDescription& value) {
    Json json = merge_raw(value.raw);
    const bool loaded=loaded_object(value.raw);
    json["SourcePinAddress"] = pin_address_to_json(value.source);
    json["TargetPinAddress"] = pin_address_to_json(value.target);
    if(!loaded || value.raw.contains("ConnectionType") || value.connection_type!=0) set_int_preserving(json,"ConnectionType",value.connection_type);
    if(!loaded || value.raw.contains("ConnectedWireIndex") || value.connected_wire_index!=-1) set_int_preserving(json,"ConnectedWireIndex",value.connected_wire_index);
    if(!loaded || value.raw.contains("ConnectedWireSegmentIndex") || value.connected_wire_segment_index!=-1) set_int_preserving(json,"ConnectedWireSegmentIndex",value.connected_wire_segment_index);
    if(!value.points.empty() || (loaded && value.raw.contains("Points"))) {
        Json::array points;
        const Json::array* raw_points=nullptr;
        if(value.raw.is_object() && value.raw.contains("Points") && value.raw.at("Points").is_array()) raw_points=&value.raw.at("Points").as_array();
        for(std::size_t i=0;i<value.points.size();++i) {
            const Json* raw_point=raw_points && i<raw_points->size()?&(*raw_points)[i]:nullptr;
            points.push_back(vec2_preserving(value.points[i],raw_point));
        }
        json["Points"] = std::move(points);
    }
    return json;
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

Json chip_to_json(const ChipDescription& value) {
    Json json = merge_raw(value.raw);
    const bool loaded=loaded_object(value.raw);
    if (!value.dls_version.empty()) json["DLSVersion"] = value.dls_version;
    json["Name"] = value.name;
    if (!value.short_name.empty()) json["ShortName"] = value.short_name;
    if (!value.description.empty()) json["Description"] = value.description;
    if (!value.math_model.empty()) json["MathModel"] = value.math_model;
    if(!loaded || value.raw.contains("NameLocation") || value.name_location!=NameDisplayLocation::Centre)
        set_int_preserving(json,"NameLocation",static_cast<int>(value.name_location));
    if(!loaded || value.raw.contains("ChipType") || value.chip_type!=ChipType::Custom)
        set_int_preserving(json,"ChipType",static_cast<int>(value.chip_type));
    if(!loaded || value.raw.contains("Size") || value.size.x!=1.0F || value.size.y!=1.0F) {
        const Json* raw_size=value.raw.is_object() && value.raw.contains("Size")?&value.raw.at("Size"):nullptr;
        json["Size"] = vec2_preserving(value.size,raw_size);
    }
    if(!loaded || value.raw.contains("Colour") || value.colour.r!=0.3F || value.colour.g!=0.3F || value.colour.b!=0.3F || value.colour.a!=1.0F) {
        const Json* raw_colour=value.raw.is_object() && value.raw.contains("Colour")?&value.raw.at("Colour"):nullptr;
        json["Colour"] = color_preserving(value.colour,raw_colour);
    }

    if(!value.input_pins.empty() || (loaded && value.raw.contains("InputPins"))) {
        Json::array inputs; for (const auto& pin : value.input_pins) inputs.push_back(pin_description_to_json(pin)); json["InputPins"] = std::move(inputs);
    }
    if(!value.output_pins.empty() || (loaded && value.raw.contains("OutputPins"))) {
        Json::array outputs; for (const auto& pin : value.output_pins) outputs.push_back(pin_description_to_json(pin)); json["OutputPins"] = std::move(outputs);
    }
    if(!value.subchips.empty() || (loaded && value.raw.contains("SubChips"))) {
        Json::array subchips; for (const auto& chip : value.subchips) subchips.push_back(subchip_to_json(chip)); json["SubChips"] = std::move(subchips);
    }
    if(!value.wires.empty() || (loaded && value.raw.contains("Wires"))) {
        Json::array wires; for (const auto& wire : value.wires) wires.push_back(wire_to_json(wire)); json["Wires"] = std::move(wires);
    }
    if(!value.displays.empty() || (loaded && value.raw.contains("Displays"))) {
        Json::array displays; for (const auto& display : value.displays) displays.push_back(display.raw); json["Displays"] = std::move(displays);
    }
    return json;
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

Json project_to_json(const ProjectDescription& value) {
    Json json = merge_raw(value.raw);
    const bool loaded=loaded_object(value.raw);
    json["ProjectName"] = value.project_name;
    if (!value.dls_version_last_saved.empty()) json["DLSVersion_LastSaved"] = value.dls_version_last_saved;
    if (!value.dls_version_earliest_compatible.empty()) json["DLSVersion_EarliestCompatible"] = value.dls_version_earliest_compatible;
    if(!value.custom_chip_names.empty() || (loaded && value.raw.contains("AllCustomChipNames"))) {
        Json::array names; for (const auto& name : value.custom_chip_names) names.emplace_back(name); json["AllCustomChipNames"] = std::move(names);
    }
    if(!loaded || value.raw.contains("Prefs_MainPinNamesDisplayMode") || value.main_pin_names_display_mode!=1) set_int_preserving(json,"Prefs_MainPinNamesDisplayMode",value.main_pin_names_display_mode);
    if(!loaded || value.raw.contains("Prefs_ChipPinNamesDisplayMode") || value.chip_pin_names_display_mode!=1) set_int_preserving(json,"Prefs_ChipPinNamesDisplayMode",value.chip_pin_names_display_mode);
    if(!loaded || value.raw.contains("Prefs_GridDisplayMode") || value.grid_display_mode!=1) set_int_preserving(json,"Prefs_GridDisplayMode",value.grid_display_mode);
    if(!loaded || value.raw.contains("Prefs_Snapping") || value.snapping!=1) set_int_preserving(json,"Prefs_Snapping",value.snapping);
    if(!loaded || value.raw.contains("Prefs_StraightWires") || value.straight_wires!=1) set_int_preserving(json,"Prefs_StraightWires",value.straight_wires);
    if(!loaded || value.raw.contains("Prefs_SimPaused") || value.sim_paused) json["Prefs_SimPaused"] = value.sim_paused;
    if(!loaded || value.raw.contains("Prefs_SimTargetStepsPerSecond") || value.sim_target_steps_per_second!=60) set_int_preserving(json,"Prefs_SimTargetStepsPerSecond",value.sim_target_steps_per_second);
    if(!loaded || value.raw.contains("Prefs_SimStepsPerClockTick") || value.sim_steps_per_clock_tick!=1) set_int_preserving(json,"Prefs_SimStepsPerClockTick",value.sim_steps_per_clock_tick);
    return json;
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
