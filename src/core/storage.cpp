#include "dls/storage.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <stdexcept>
#include <string_view>

namespace dls {
namespace {

void require_mapping(const Json& value, std::string_view field) {
    if (!value.is_object()) throw std::runtime_error("storage field '" + std::string(field) + "' must be a mapping");
}

void require_header(const Json& value, std::string_view format) {
    require_mapping(value, "document");
    if (json_string(value, "format") != format) throw std::runtime_error("expected storage format '" + std::string(format) + "'");
    const int version = json_int(value, "version", -1);
    if (version != storage_format_version) throw std::runtime_error("unsupported " + std::string(format) + " version " + std::to_string(version));
}

void put_extensions(Json& target, const Json& extensions) {
    if (extensions.is_null()) return;
    if (!extensions.is_object()) throw std::runtime_error("model extensions must be a mapping");
    if (!extensions.as_object().empty()) target["extensions"] = extensions;
}

Json read_extensions(const Json& storage) {
    if (!storage.contains("extensions")) return Json::object{};
    const auto& extensions = storage.at("extensions");
    if (!extensions.is_object()) throw std::runtime_error("storage field 'extensions' must be a mapping");
    return extensions;
}

double canonical_float(float value) {
    if (value == 0.0F) return 0.0;
    if (!std::isfinite(value)) return static_cast<double>(value);
    std::array<char, 64> buffer{};
    const auto [end, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value, std::chars_format::general);
    if (error != std::errc{}) return static_cast<double>(value);
    double parsed{};
    const auto [parsed_end, parse_error] = std::from_chars(buffer.data(), end, parsed, std::chars_format::general);
    if (parse_error != std::errc{} || parsed_end != end) return static_cast<double>(value);
    return parsed;
}

Json vec_to_flow(Vec2 value) {
    return Json::array{canonical_float(value.x), canonical_float(value.y)};
}

Vec2 flow_to_vec(const Json& value, std::string_view field) {
    if (!value.is_array() || value.as_array().size() != 2 || !value.as_array()[0].is_number() || !value.as_array()[1].is_number()) {
        throw std::runtime_error("storage field '" + std::string(field) + "' must be [x, y]");
    }
    return {
        static_cast<float>(value.as_array()[0].as_number()),
        static_cast<float>(value.as_array()[1].as_number()),
    };
}

Json colour_to_flow(Color value) {
    return Json::array{
        canonical_float(value.r), canonical_float(value.g), canonical_float(value.b), canonical_float(value.a),
    };
}

Color flow_to_colour(const Json& value, std::string_view field) {
    if (!value.is_array() || value.as_array().size() != 4) {
        throw std::runtime_error("storage field '" + std::string(field) + "' must be [r, g, b, a]");
    }
    for (const auto& item : value.as_array()) {
        if (!item.is_number()) throw std::runtime_error("storage field '" + std::string(field) + "' must contain numbers");
    }
    return {
        static_cast<float>(value.as_array()[0].as_number()),
        static_cast<float>(value.as_array()[1].as_number()),
        static_cast<float>(value.as_array()[2].as_number()),
        static_cast<float>(value.as_array()[3].as_number()),
    };
}

std::string name_location(NameDisplayLocation value) {
    switch (value) {
        case NameDisplayLocation::Centre: return "centre";
        case NameDisplayLocation::Top: return "top";
        case NameDisplayLocation::Hidden: return "hidden";
    }
    return std::to_string(static_cast<int>(value));
}

NameDisplayLocation name_location(std::string_view value) {
    if (value == "centre" || value == "center") return NameDisplayLocation::Centre;
    if (value == "top") return NameDisplayLocation::Top;
    if (value == "hidden") return NameDisplayLocation::Hidden;
    try { return static_cast<NameDisplayLocation>(std::stoi(std::string(value))); }
    catch (const std::exception&) { throw std::runtime_error("unknown name_location '" + std::string(value) + "'"); }
}

std::string pin_colour(int value) {
    static constexpr std::array<std::string_view, 8> names{"red", "orange", "yellow", "green", "blue", "violet", "pink", "white"};
    if (value >= 0 && static_cast<std::size_t>(value) < names.size()) return std::string(names[static_cast<std::size_t>(value)]);
    return std::to_string(value);
}

int pin_colour(const Json& value) {
    if (value.is_number()) return value.as_int();
    if (!value.is_string()) throw std::runtime_error("pin colour must be a name or integer");
    static constexpr std::array<std::string_view, 8> names{"red", "orange", "yellow", "green", "blue", "violet", "pink", "white"};
    for (std::size_t i = 0; i < names.size(); ++i) if (value.as_string() == names[i]) return static_cast<int>(i);
    try { return std::stoi(value.as_string()); }
    catch (const std::exception&) { throw std::runtime_error("unknown pin colour '" + value.as_string() + "'"); }
}

Json pin_to_storage(const PinDescription& pin) {
    Json out = Json::object{
        {"name", pin.name},
        {"id", pin.id},
        {"position", vec_to_flow(pin.position)},
        {"bits", pin.bit_count},
        {"colour", pin_colour(pin.colour)},
        {"value_display", pin.value_display_mode},
    };
    put_extensions(out, pin.raw);
    return out;
}

PinDescription pin_from_storage(const Json& storage, PinDirection direction) {
    require_mapping(storage, "pin");
    PinDescription out;
    out.name = json_string(storage, "name");
    out.id = json_int(storage, "id");
    if (storage.contains("position")) out.position = flow_to_vec(storage.at("position"), "pin.position");
    out.bit_count = json_int(storage, "bits", 1);
    out.colour = storage.contains("colour") ? pin_colour(storage.at("colour")) : 0;
    out.value_display_mode = json_int(storage, "value_display");
    out.direction = direction;
    out.raw = read_extensions(storage);
    return out;
}

Json component_to_storage(const SubChipDescription& component) {
    Json out = Json::object{{"id", component.id}, {"chip", component.name}};
    if (component.label) out["label"] = *component.label;
    if (component.group) out["group"] = *component.group;
    if (component.semantic_id) out["semantic"] = *component.semantic_id;
    if (component.implementation_id) out["implementation"] = *component.implementation_id;
    out["position"] = vec_to_flow(component.position);
    if (component.colour_override) out["colour"] = colour_to_flow(*component.colour_override);
    if (!component.output_pin_colours.empty()) {
        Json::array colours;
        for (const auto& info : component.output_pin_colours) {
            colours.emplace_back(Json::object{{"pin", info.pin_id}, {"colour", pin_colour(info.pin_colour)}});
        }
        out["output_colours"] = std::move(colours);
    }
    if (!component.internal_data.is_null()) out["state"] = component.internal_data;
    put_extensions(out, component.raw);
    return out;
}

SubChipDescription component_from_storage(const Json& storage) {
    require_mapping(storage, "component");
    SubChipDescription out;
    out.id = json_int(storage, "id");
    out.name = json_string(storage, "chip");
    if (storage.contains("label") && storage.at("label").is_string()) out.label = storage.at("label").as_string();
    if (storage.contains("group") && storage.at("group").is_string()) out.group = storage.at("group").as_string();
    if (storage.contains("semantic") && storage.at("semantic").is_string()) out.semantic_id = storage.at("semantic").as_string();
    if (storage.contains("implementation") && storage.at("implementation").is_string()) out.implementation_id = storage.at("implementation").as_string();
    if (storage.contains("position")) out.position = flow_to_vec(storage.at("position"), "component.position");
    if (storage.contains("colour")) out.colour_override = flow_to_colour(storage.at("colour"), "component.colour");
    if (storage.contains("output_colours")) {
        if (!storage.at("output_colours").is_array()) throw std::runtime_error("output_colours must be a sequence");
        for (const auto& info : storage.at("output_colours").as_array()) {
            require_mapping(info, "output_colours entry");
            out.output_pin_colours.push_back({info.contains("colour") ? pin_colour(info.at("colour")) : 0, json_int(info, "pin")});
        }
    }
    if (storage.contains("state")) out.internal_data = storage.at("state");
    out.raw = read_extensions(storage);
    return out;
}

Json address_to_storage(PinAddress address) {
    return Json::object{{"owner", address.pin_owner_id}, {"pin", address.pin_id}};
}

PinAddress address_from_storage(const Json& storage, std::string_view field) {
    require_mapping(storage, field);
    return {json_int(storage, "pin"), json_int(storage, "owner")};
}

Json wire_to_storage(const WireDescription& wire) {
    Json out = Json::object{
        {"from", address_to_storage(wire.source)},
        {"to", address_to_storage(wire.target)},
        {"connection", wire.connection_type},
    };
    if (wire.connected_wire_index >= 0 || wire.connected_wire_segment_index >= 0) {
        out["branch"] = Json::object{{"wire", wire.connected_wire_index}, {"segment", wire.connected_wire_segment_index}};
    }
    Json::array points;
    points.reserve(wire.points.size());
    for (const auto point : wire.points) points.push_back(vec_to_flow(point));
    out["points"] = std::move(points);
    put_extensions(out, wire.raw);
    return out;
}

WireDescription wire_from_storage(const Json& storage) {
    require_mapping(storage, "wire");
    WireDescription out;
    if (storage.contains("from")) out.source = address_from_storage(storage.at("from"), "wire.from");
    if (storage.contains("to")) out.target = address_from_storage(storage.at("to"), "wire.to");
    out.connection_type = json_int(storage, "connection");
    if (storage.contains("branch")) {
        require_mapping(storage.at("branch"), "wire.branch");
        out.connected_wire_index = json_int(storage.at("branch"), "wire", -1);
        out.connected_wire_segment_index = json_int(storage.at("branch"), "segment", -1);
    }
    if (storage.contains("points")) {
        if (!storage.at("points").is_array()) throw std::runtime_error("wire points must be a sequence");
        for (const auto& point : storage.at("points").as_array()) out.points.push_back(flow_to_vec(point, "wire.points"));
    }
    out.raw = read_extensions(storage);
    return out;
}

Json star_to_storage(const StarredItem& star) {
    Json out = Json::object{{"name", star.name}, {"collection", star.collection}};
    put_extensions(out, star.raw);
    return out;
}

StarredItem star_from_storage(const Json& storage) {
    require_mapping(storage, "star");
    StarredItem out;
    out.name = json_string(storage, "name");
    out.collection = json_bool(storage, "collection");
    out.raw = read_extensions(storage);
    return out;
}

Json collection_to_storage(const ChipCollection& collection) {
    Json::array chips;
    for (const auto& name : collection.chips) chips.emplace_back(name);
    Json out = Json::object{{"name", collection.name}, {"chips", std::move(chips)}, {"open", collection.open}};
    put_extensions(out, collection.raw);
    return out;
}

ChipCollection collection_from_storage(const Json& storage) {
    require_mapping(storage, "collection");
    ChipCollection out;
    out.name = json_string(storage, "name");
    out.open = json_bool(storage, "open");
    if (storage.contains("chips")) {
        if (!storage.at("chips").is_array()) throw std::runtime_error("collection chips must be a sequence");
        for (const auto& item : storage.at("chips").as_array()) {
            if (!item.is_string()) throw std::runtime_error("collection chip name must be a string");
            out.chips.push_back(item.as_string());
        }
    }
    out.raw = read_extensions(storage);
    return out;
}

} // namespace

Json project_to_storage(const ProjectDescription& value) {
    Json out = Json::object{
        {"format", std::string(project_storage_format)},
        {"version", storage_format_version},
        {"name", value.project_name},
    };

    Json dls = Json::object{};
    if (!value.dls_version_last_saved.empty()) dls["last_saved"] = value.dls_version_last_saved;
    if (!value.dls_version_earliest_compatible.empty()) dls["earliest_compatible"] = value.dls_version_earliest_compatible;
    if (!dls.as_object().empty()) out["compatibility"] = Json::object{{"dls", std::move(dls)}};

    Json metadata = Json::object{};
    if (value.created_at) metadata["created_at"] = *value.created_at;
    if (value.last_saved_at) metadata["last_saved_at"] = *value.last_saved_at;
    if (!metadata.as_object().empty()) out["metadata"] = std::move(metadata);

    out["preferences"] = Json::object{
        {"pin_names", Json::object{{"main", value.main_pin_names_display_mode}, {"chip", value.chip_pin_names_display_mode}}},
        {"grid", value.grid_display_mode},
        {"snapping", value.snapping},
        {"straight_wires", value.straight_wires},
        {"simulation", Json::object{
            {"paused", value.sim_paused},
            {"target_steps_per_second", value.sim_target_steps_per_second},
            {"steps_per_clock_tick", value.sim_steps_per_clock_tick},
        }},
    };

    Json::array chips;
    for (const auto& name : value.custom_chip_names) chips.emplace_back(name);
    out["chips"] = std::move(chips);

    if (!value.stars.empty()) {
        Json::array stars;
        for (const auto& star : value.stars) stars.push_back(star_to_storage(star));
        out["stars"] = std::move(stars);
    }
    if (!value.collections.empty()) {
        Json::array collections;
        for (const auto& collection : value.collections) collections.push_back(collection_to_storage(collection));
        out["collections"] = std::move(collections);
    }
    put_extensions(out, value.raw);
    return out;
}

ProjectDescription project_from_storage(const Json& value) {
    require_header(value, project_storage_format);
    ProjectDescription out;
    out.project_name = json_string(value, "name");

    if (value.contains("compatibility")) {
        require_mapping(value.at("compatibility"), "compatibility");
        if (value.at("compatibility").contains("dls")) {
            const auto& dls = value.at("compatibility").at("dls");
            require_mapping(dls, "compatibility.dls");
            out.dls_version_last_saved = json_string(dls, "last_saved");
            out.dls_version_earliest_compatible = json_string(dls, "earliest_compatible");
        }
    }
    if (value.contains("metadata")) {
        const auto& metadata = value.at("metadata");
        require_mapping(metadata, "metadata");
        if (metadata.contains("created_at") && metadata.at("created_at").is_string()) out.created_at = metadata.at("created_at").as_string();
        if (metadata.contains("last_saved_at") && metadata.at("last_saved_at").is_string()) out.last_saved_at = metadata.at("last_saved_at").as_string();
    }
    if (value.contains("preferences")) {
        const auto& preferences = value.at("preferences");
        require_mapping(preferences, "preferences");
        if (preferences.contains("pin_names")) {
            const auto& pin_names = preferences.at("pin_names");
            require_mapping(pin_names, "preferences.pin_names");
            out.main_pin_names_display_mode = json_int(pin_names, "main", 1);
            out.chip_pin_names_display_mode = json_int(pin_names, "chip", 1);
        }
        out.grid_display_mode = json_int(preferences, "grid", 1);
        out.snapping = json_int(preferences, "snapping", 1);
        out.straight_wires = json_int(preferences, "straight_wires", 1);
        if (preferences.contains("simulation")) {
            const auto& simulation = preferences.at("simulation");
            require_mapping(simulation, "preferences.simulation");
            out.sim_paused = json_bool(simulation, "paused");
            out.sim_target_steps_per_second = json_int(simulation, "target_steps_per_second", 60);
            out.sim_steps_per_clock_tick = json_int(simulation, "steps_per_clock_tick", 1);
        }
    }
    if (value.contains("chips")) {
        if (!value.at("chips").is_array()) throw std::runtime_error("chips must be a sequence");
        for (const auto& item : value.at("chips").as_array()) {
            if (!item.is_string()) throw std::runtime_error("chip name must be a string");
            out.custom_chip_names.push_back(item.as_string());
        }
    }
    if (value.contains("stars")) {
        if (!value.at("stars").is_array()) throw std::runtime_error("stars must be a sequence");
        for (const auto& item : value.at("stars").as_array()) out.stars.push_back(star_from_storage(item));
    }
    if (value.contains("collections")) {
        if (!value.at("collections").is_array()) throw std::runtime_error("collections must be a sequence");
        for (const auto& item : value.at("collections").as_array()) out.collections.push_back(collection_from_storage(item));
    }
    out.raw = read_extensions(value);
    return out;
}

Json chip_to_storage(const ChipDescription& value) {
    Json out = Json::object{
        {"format", std::string(chip_storage_format)},
        {"version", storage_format_version},
        {"name", value.name},
    };
    if (!value.short_name.empty()) out["short_name"] = value.short_name;
    if (!value.description.empty()) out["description"] = value.description;
    if (!value.math_model.empty()) out["math_model"] = value.math_model;
    if (!value.dls_version.empty()) out["compatibility"] = Json::object{{"dls_version", value.dls_version}};
    if (value.chip_type != ChipType::Custom) out["type"] = static_cast<int>(value.chip_type);

    out["symbol"] = Json::object{
        {"colour", colour_to_flow(value.colour)},
        {"size", vec_to_flow(value.size)},
        {"name_location", name_location(value.name_location)},
    };

    Json layout = Json::object{};
    if (value.layout_model) layout["model"] = *value.layout_model;
    if (!value.functional_groups.empty()) {
        Json::array groups;
        for (const auto& group : value.functional_groups) groups.emplace_back(group);
        layout["functional_groups"] = std::move(groups);
    }
    if (value.program_rom_model_backed) layout["program_rom_model_backed"] = *value.program_rom_model_backed;
    if (!layout.as_object().empty()) out["layout"] = std::move(layout);

    Json::array inputs;
    for (const auto& pin : value.input_pins) inputs.push_back(pin_to_storage(pin));
    Json::array outputs;
    for (const auto& pin : value.output_pins) outputs.push_back(pin_to_storage(pin));
    out["pins"] = Json::object{{"inputs", std::move(inputs)}, {"outputs", std::move(outputs)}};

    Json::array components;
    for (const auto& component : value.subchips) components.push_back(component_to_storage(component));
    out["components"] = std::move(components);

    Json::array wires;
    for (const auto& wire : value.wires) wires.push_back(wire_to_storage(wire));
    out["wires"] = std::move(wires);

    if (!value.displays.empty()) {
        Json::array displays;
        for (const auto& display : value.displays) displays.push_back(display.raw);
        out["displays"] = std::move(displays);
    }
    put_extensions(out, value.raw);
    return out;
}

ChipDescription chip_from_storage(const Json& value) {
    require_header(value, chip_storage_format);
    ChipDescription out;
    out.name = json_string(value, "name");
    out.short_name = json_string(value, "short_name");
    out.description = json_string(value, "description");
    out.math_model = json_string(value, "math_model");
    out.chip_type = static_cast<ChipType>(json_int(value, "type", static_cast<int>(ChipType::Custom)));
    if (value.contains("compatibility")) {
        const auto& compatibility = value.at("compatibility");
        require_mapping(compatibility, "compatibility");
        out.dls_version = json_string(compatibility, "dls_version");
    }
    if (value.contains("symbol")) {
        const auto& symbol = value.at("symbol");
        require_mapping(symbol, "symbol");
        out.name_location = name_location(json_string(symbol, "name_location", "centre"));
        if (symbol.contains("size")) out.size = flow_to_vec(symbol.at("size"), "symbol.size");
        if (symbol.contains("colour")) out.colour = flow_to_colour(symbol.at("colour"), "symbol.colour");
    }
    if (value.contains("layout")) {
        const auto& layout = value.at("layout");
        require_mapping(layout, "layout");
        if (layout.contains("model") && layout.at("model").is_string()) out.layout_model = layout.at("model").as_string();
        if (layout.contains("functional_groups")) {
            if (!layout.at("functional_groups").is_array()) throw std::runtime_error("layout.functional_groups must be a sequence");
            for (const auto& group : layout.at("functional_groups").as_array()) {
                if (!group.is_string()) throw std::runtime_error("layout functional group must be a string");
                out.functional_groups.push_back(group.as_string());
            }
        }
        if (layout.contains("program_rom_model_backed") && layout.at("program_rom_model_backed").is_bool()) {
            out.program_rom_model_backed = layout.at("program_rom_model_backed").as_bool();
        }
    }
    if (value.contains("pins")) {
        const auto& pins = value.at("pins");
        require_mapping(pins, "pins");
        if (pins.contains("inputs")) {
            if (!pins.at("inputs").is_array()) throw std::runtime_error("pins.inputs must be a sequence");
            for (const auto& pin : pins.at("inputs").as_array()) out.input_pins.push_back(pin_from_storage(pin, PinDirection::Input));
        }
        if (pins.contains("outputs")) {
            if (!pins.at("outputs").is_array()) throw std::runtime_error("pins.outputs must be a sequence");
            for (const auto& pin : pins.at("outputs").as_array()) out.output_pins.push_back(pin_from_storage(pin, PinDirection::Output));
        }
    }
    if (value.contains("components")) {
        if (!value.at("components").is_array()) throw std::runtime_error("components must be a sequence");
        for (const auto& component : value.at("components").as_array()) out.subchips.push_back(component_from_storage(component));
    }
    if (value.contains("wires")) {
        if (!value.at("wires").is_array()) throw std::runtime_error("wires must be a sequence");
        for (const auto& wire : value.at("wires").as_array()) out.wires.push_back(wire_from_storage(wire));
    }
    if (value.contains("displays")) {
        if (!value.at("displays").is_array()) throw std::runtime_error("displays must be a sequence");
        for (const auto& display : value.at("displays").as_array()) out.displays.push_back({display});
    }
    out.raw = read_extensions(value);
    return out;
}

} // namespace dls
