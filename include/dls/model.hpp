#pragma once

#include "dls/json.hpp"

#include <cstdint>
#include <optional>
#include <functional>
#include <string>
#include <vector>

namespace dls {

struct Vec2 {
    float x{};
    float y{};
};

struct Color {
    float r{};
    float g{};
    float b{};
    float a{1.0F};
};

enum class ChipType : int {
    Custom,
    Nand, TriStateBuffer, Clock, Pulse, Capacitor,
    DevRam8Bit, Rom256x16,
    SevenSegmentDisplay, DisplayRGB, DisplayDot, DisplayLED,
    Merge1To4Bit, Merge1To8Bit, Merge4To8Bit,
    Split4To1Bit, Split8To4Bit, Split8To1Bit,
    In1Bit, In4Bit, In8Bit,
    Out1Bit, Out4Bit, Out8Bit,
    Key,
    Bus1Bit, BusTerminus1Bit,
    Bus4Bit, BusTerminus4Bit,
    Bus8Bit, BusTerminus8Bit,
    Buzzer
};

enum class NameDisplayLocation : int { Centre, Top, Hidden };
enum class PinDirection : std::uint8_t { Input, Output };
enum class PinColour : int {
    Red,
    Orange,
    Yellow,
    Green,
    Blue,
    Violet,
    Pink,
    White,
};

struct PinDescription {
    std::string name;
    int id{};
    Vec2 position{};
    int bit_count{1};
    int colour{};
    int value_display_mode{};
    PinDirection direction{PinDirection::Input};
    Json raw;
};

struct PinAddress {
    int pin_id{};
    int pin_owner_id{};

    friend bool operator==(PinAddress, PinAddress) noexcept = default;
};

struct PinAddressHash {
    [[nodiscard]] std::size_t operator()(PinAddress address) const noexcept {
        const auto owner = std::hash<int>{}(address.pin_owner_id);
        const auto pin = std::hash<int>{}(address.pin_id);
        return owner ^ (pin + static_cast<std::size_t>(0x9e3779b9U) + (owner << 6U) + (owner >> 2U));
    }
};

struct OutputPinColourInfo {
    int pin_colour{};
    int pin_id{};
};

struct SubChipDescription {
    std::string name;
    int id{};
    std::optional<std::string> label;
    std::optional<std::string> group;
    std::optional<std::string> semantic_id;
    std::optional<std::string> implementation_id;
    Vec2 position{};
    std::optional<Color> colour_override;
    std::vector<OutputPinColourInfo> output_pin_colours;
    Json internal_data;
    Json raw;
};

struct WireDescription {
    PinAddress source;
    PinAddress target;
    int connection_type{};
    int connected_wire_index{-1};
    int connected_wire_segment_index{-1};
    std::vector<Vec2> points;
    Json raw;
};

struct DisplayDescription {
    Json raw;
};

struct ChipDescription {
    std::string dls_version;
    std::string name;
    // DLS-compatible projects do not require these three fields.  They are
    // optional descriptive metadata used by this port for readable,
    // explorable teaching circuits.  Unknown fields are already preserved by
    // the serializer, so older DLS versions simply ignore them.
    std::string short_name;
    std::string description;
    std::string math_model;
    NameDisplayLocation name_location{NameDisplayLocation::Centre};
    ChipType chip_type{ChipType::Custom};
    Vec2 size{1.0F, 1.0F};
    Color colour{0.3F, 0.3F, 0.3F, 1.0F};
    std::vector<PinDescription> input_pins;
    std::vector<PinDescription> output_pins;
    std::vector<SubChipDescription> subchips;
    std::vector<WireDescription> wires;
    std::vector<DisplayDescription> displays;
    std::optional<std::string> layout_model;
    std::vector<std::string> functional_groups;
    std::optional<bool> program_rom_model_backed;
    Json raw;
};

struct StarredItem {
    std::string name;
    bool collection{};
    Json raw;
};

struct ChipCollection {
    std::string name;
    std::vector<std::string> chips;
    bool open{};
    Json raw;
};

struct ProjectDescription {
    std::string project_name;
    std::string dls_version_last_saved;
    std::string dls_version_earliest_compatible;
    std::vector<std::string> custom_chip_names;
    int main_pin_names_display_mode{1};
    int chip_pin_names_display_mode{1};
    int grid_display_mode{1};
    int snapping{1};
    int straight_wires{1};
    bool sim_paused{};
    int sim_target_steps_per_second{60};
    int sim_steps_per_clock_tick{1};
    std::optional<std::string> created_at;
    std::optional<std::string> last_saved_at;
    std::vector<StarredItem> stars;
    std::vector<ChipCollection> collections;
    Json raw;
};

[[nodiscard]] Vec2 vec2_from_json(const Json& json);
[[nodiscard]] Color color_from_json(const Json& json);
[[nodiscard]] PinAddress pin_address_from_json(const Json& json);
[[nodiscard]] PinDescription pin_description_from_json(const Json& json);
[[nodiscard]] SubChipDescription subchip_from_json(const Json& json);
[[nodiscard]] WireDescription wire_from_json(const Json& json);
[[nodiscard]] ChipDescription chip_from_json(const Json& json);
[[nodiscard]] ProjectDescription project_from_json(const Json& json);

[[nodiscard]] std::string chip_type_name(ChipType type);

} // namespace dls
