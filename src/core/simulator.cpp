#include "dls/simulator.hpp"

#include "dls/netlist.hpp"

#include <algorithm>
#include <deque>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace dls {
namespace {

constexpr int max_delta_cycles = 128;

struct RuntimeChip;

struct RuntimePort {
    const PinDescription* description{};
    SignalValue value{};

    [[nodiscard]] int id() const noexcept { return description ? description->id : -1; }
    [[nodiscard]] int width() const noexcept { return description ? description->bit_count : 1; }
};

struct RuntimeChip {
    std::string name;
    int instance_id{};
    ChipType type{ChipType::Custom};
    bool builtin{};
    bool collapsed_cap_data_ram{};
    const ChipDescription* description{};
    const SubChipDescription* instance_description{};

    std::vector<RuntimePort> inputs;
    std::vector<RuntimePort> outputs;
    std::vector<std::unique_ptr<RuntimeChip>> subchips;
    std::unordered_map<int, RuntimeChip*> sub_by_id;

    Netlist topology;
    std::vector<SignalValue> net_values;
    std::vector<std::uint32_t> internal_state;

    bool converged{true};
    int delta_cycles{};

    [[nodiscard]] RuntimePort* input(int pin_id) noexcept {
        for (auto& port : inputs) if (port.id() == pin_id) return &port;
        return nullptr;
    }
    [[nodiscard]] const RuntimePort* input(int pin_id) const noexcept {
        for (const auto& port : inputs) if (port.id() == pin_id) return &port;
        return nullptr;
    }
    [[nodiscard]] RuntimePort* output(int pin_id) noexcept {
        for (auto& port : outputs) if (port.id() == pin_id) return &port;
        return nullptr;
    }
    [[nodiscard]] const RuntimePort* output(int pin_id) const noexcept {
        for (const auto& port : outputs) if (port.id() == pin_id) return &port;
        return nullptr;
    }
    [[nodiscard]] RuntimePort* pin(int pin_id) noexcept {
        if (auto* port = input(pin_id)) return port;
        return output(pin_id);
    }
    [[nodiscard]] const RuntimePort* pin(int pin_id) const noexcept {
        if (const auto* port = input(pin_id)) return port;
        return output(pin_id);
    }
};

const ChipDescription& lookup_type(const ChipLibrary& library, std::string_view name,
                                   std::deque<ChipDescription>& builtin_lifetime) {
    if (const auto* custom = library.find(name)) return *custom;
    auto builtin = builtin_description(name);
    if (!builtin) throw std::runtime_error("unknown chip type while building simulator: " + std::string(name));
    builtin_lifetime.push_back(std::move(*builtin));
    return builtin_lifetime.back();
}

RuntimePort make_port(const PinDescription& description) {
    return {&description, description.direction == PinDirection::Output
        ? SignalValue::low(description.bit_count)
        : SignalValue::disconnected(description.bit_count)};
}

std::unique_ptr<RuntimeChip> build_chip(const ChipLibrary& library, const ChipDescription& type,
                                        int instance_id, const SubChipDescription* instance,
                                        std::deque<ChipDescription>& builtin_lifetime) {
    auto chip = std::make_unique<RuntimeChip>();
    chip->name = type.name;
    chip->instance_id = instance_id;
    chip->type = type.chip_type;
    chip->builtin = type.chip_type != ChipType::Custom;
    chip->description = &type;
    chip->instance_description = instance;

    for (const auto& pin : type.input_pins) chip->inputs.push_back(make_port(pin));
    for (const auto& pin : type.output_pins) chip->outputs.push_back(make_port(pin));
    // A 256x8 teaching RAM expands to 2048 capacitor cells and thousands of
    // gate-level descendants.  Keep that full hierarchy when the RAM itself is
    // opened as the simulator root, but collapse a nested board instance to an
    // equivalent byte-array state model so every BOARD does not pay the full
    // electrical expansion cost on each delta cycle.  The renderer still uses
    // the custom-chip description for semantic zoom, so opening the RAM reveals
    // row -> byte -> word -> cell -> CAPACITOR exactly as saved.
    if (instance && type.name == "E-CAP-DATA-RAM256X8") {
        chip->collapsed_cap_data_ram = true;
        chip->internal_state.assign(256,0U);
    }
    if (instance_id < 0) {
        // A root output is an observation/sink from the root circuit and must
        // not manufacture a drive merely because child components use a
        // deterministic power-on seed.
        for (auto& output : chip->outputs) output.value = SignalValue::disconnected(output.width());
    }

    if (chip->collapsed_cap_data_ram) {
        for (auto& output : chip->outputs) output.value = SignalValue::low(output.width());
        return chip;
    }

    if (chip->builtin) {
        for (auto& output : chip->outputs) output.value = SignalValue::filled(output.width(), LogicLevel::High);
        switch (chip->type) {
            case ChipType::DevRam8Bit: chip->internal_state.resize(258); break;
            case ChipType::Rom256x16: chip->internal_state.resize(256); break;
            case ChipType::Pulse:
            case ChipType::Clock: chip->internal_state.resize(2); break;
            default: chip->internal_state.resize(4); break;
        }
        if (instance && instance->internal_data.is_array()) {
            const auto& data = instance->internal_data.as_array();
            for (std::size_t i = 0; i < data.size() && i < chip->internal_state.size(); ++i) {
                if (data[i].is_number()) chip->internal_state[i] = static_cast<std::uint32_t>(data[i].as_i64());
            }
        }
        if (chip->type == ChipType::In1Bit || chip->type == ChipType::In4Bit ||
            chip->type == ChipType::In8Bit || chip->type == ChipType::Key) {
            if (!chip->outputs.empty()) chip->outputs.front().value = SignalValue::low(chip->outputs.front().width());
        }
        return chip;
    }

    for (const auto& subdescription : type.subchips) {
        const auto& subtype = lookup_type(library, subdescription.name, builtin_lifetime);
        auto subchip = build_chip(library, subtype, subdescription.id, &subdescription, builtin_lifetime);
        chip->sub_by_id.emplace(subdescription.id, subchip.get());
        chip->subchips.push_back(std::move(subchip));
    }

    chip->topology = Netlist::compile(library, type);
    chip->net_values.reserve(chip->topology.nets().size());
    for (const auto& net : chip->topology.nets()) chip->net_values.push_back(SignalValue::disconnected(net.bit_count));
    return chip;
}

RuntimePort* endpoint_port(RuntimeChip& chip, PinAddress address) {
    if (address.pin_id == 0) {
        if (auto* port = chip.input(address.pin_owner_id)) return port;
        if (auto* port = chip.output(address.pin_owner_id)) return port;
    }
    const auto it = chip.sub_by_id.find(address.pin_owner_id);
    if (it == chip.sub_by_id.end()) return nullptr;
    return it->second->pin(address.pin_id);
}

const RuntimePort* endpoint_port(const RuntimeChip& chip, PinAddress address) {
    if (address.pin_id == 0) {
        if (const auto* port = chip.input(address.pin_owner_id)) return port;
        if (const auto* port = chip.output(address.pin_owner_id)) return port;
    }
    const auto it = chip.sub_by_id.find(address.pin_owner_id);
    if (it == chip.sub_by_id.end()) return nullptr;
    return it->second->pin(address.pin_id);
}

bool replace_if_changed(SignalValue& target, SignalValue value) {
    if (target == value) return false;
    target = std::move(value);
    return true;
}

SignalValue non_binary_result(const SignalValue& input, int width) {
    return input.any(LogicLevel::Contention)
        ? SignalValue::contention(width)
        : SignalValue::disconnected(width);
}

SignalValue merge_single_bit_inputs(const RuntimeChip& chip) {
    const int width = static_cast<int>(chip.inputs.size());
    auto out = SignalValue::disconnected(width);
    for (int input_index = 0; input_index < width; ++input_index) {
        const int destination_bit = width - 1 - input_index;
        out = out.with_bit(static_cast<std::size_t>(destination_bit), chip.inputs[static_cast<std::size_t>(input_index)].value[0]);
    }
    return out;
}

} // namespace

struct Simulator::Impl {
    const ChipLibrary* library{};
    const ChipDescription* root_description{};
    std::deque<ChipDescription> builtin_lifetime;
    std::unique_ptr<RuntimeChip> root;
    std::uint64_t frame{};
    Diagnostics last_diagnostics{};

    explicit Impl(const ChipLibrary& source_library, const ChipDescription& description)
        : library(&source_library), root_description(&description) {
        rebuild();
    }

    void rebuild() {
        builtin_lifetime.clear();
        root = build_chip(*library, *root_description, -1, nullptr, builtin_lifetime);
        frame = 0;
        for (auto& input : root->inputs) input.value = SignalValue::low(input.width());
        settle_root();
    }

    [[nodiscard]] SignalValue input_value(const RuntimeChip& chip, std::size_t index) const {
        if (index >= chip.inputs.size()) return SignalValue::disconnected(1);
        return chip.inputs[index].value;
    }

    bool evaluate_collapsed_cap_data_ram(RuntimeChip& chip) {
        if (chip.inputs.size() < 4 || chip.outputs.empty()) return false;
        const auto address = chip.inputs[0].value.as_unsigned();
        SignalValue value = address
            ? SignalValue::from_unsigned(static_cast<std::uint16_t>(chip.internal_state[*address & 0xffU] & 0xffU),8)
            : non_binary_result(chip.inputs[0].value,8);
        return replace_if_changed(chip.outputs[0].value,std::move(value));
    }

    bool evaluate_builtin(RuntimeChip& chip) {
        auto in = [&](std::size_t index) { return input_value(chip, index); };
        auto set_out = [&](std::size_t index, SignalValue value) {
            if (index >= chip.outputs.size()) return false;
            if (value.width() != chip.outputs[index].width()) {
                throw std::runtime_error("builtin '" + chip.name + "' produced a signal with the wrong width");
            }
            return replace_if_changed(chip.outputs[index].value, std::move(value));
        };

        bool changed{};
        switch (chip.type) {
            case ChipType::Nand:
                changed |= set_out(0, SignalValue::from_bit(~(in(0)[0] & in(1)[0])));
                break;

            case ChipType::TriStateBuffer: {
                const auto enable = in(1)[0];
                if (enable == LogicLevel::Low) changed |= set_out(0, SignalValue::disconnected(chip.outputs[0].width()));
                else if (enable == LogicLevel::High) changed |= set_out(0, in(0));
                else changed |= set_out(0, enable == LogicLevel::Contention ? SignalValue::contention(chip.outputs[0].width()) : SignalValue::disconnected(chip.outputs[0].width()));
                break;
            }

            case ChipType::Clock: {
                const std::uint32_t half_period = chip.internal_state.empty() || chip.internal_state[0] == 0
                    ? 1U : chip.internal_state[0];
                changed |= set_out(0, SignalValue::from_unsigned(static_cast<std::uint16_t>((frame / half_period) & 1U), 1));
                break;
            }

            case ChipType::Pulse: {
                const auto current = in(0)[0];
                if (current == LogicLevel::Low) changed |= set_out(0, SignalValue::low(1));
                else if (current == LogicLevel::High) {
                    const bool previous = !chip.internal_state.empty() && chip.internal_state[0] != 0;
                    changed |= set_out(0, SignalValue::from_unsigned(previous ? 0U : 1U, 1));
                } else changed |= set_out(0, current == LogicLevel::Contention ? SignalValue::contention(1) : SignalValue::disconnected(1));
                break;
            }

            case ChipType::Capacitor:
                changed |= set_out(0, SignalValue::from_unsigned(
                    chip.internal_state.empty() ? 0U : static_cast<std::uint16_t>(chip.internal_state[0] & 1U), 1));
                break;

            case ChipType::Split4To1Bit:
                for (int i = 0; i < 4; ++i) changed |= set_out(static_cast<std::size_t>(i), SignalValue::from_bit(in(0)[static_cast<std::size_t>(3 - i)]));
                break;
            case ChipType::Split8To1Bit:
                for (int i = 0; i < 8; ++i) changed |= set_out(static_cast<std::size_t>(i), SignalValue::from_bit(in(0)[static_cast<std::size_t>(7 - i)]));
                break;
            case ChipType::Split8To4Bit:
                changed |= set_out(0, in(0).slice(4, 4));
                changed |= set_out(1, in(0).slice(0, 4));
                break;

            case ChipType::Merge1To4Bit:
            case ChipType::Merge1To8Bit:
                changed |= set_out(0, merge_single_bit_inputs(chip));
                break;
            case ChipType::Merge4To8Bit:
                changed |= set_out(0, SignalValue::concat(in(0), in(1)));
                break;

            case ChipType::Bus1Bit:
            case ChipType::Bus4Bit:
            case ChipType::Bus8Bit:
                changed |= set_out(0, in(0));
                break;

            case ChipType::In1Bit:
            case ChipType::In4Bit:
            case ChipType::In8Bit:
            case ChipType::Key:
                break; // output is retained interactive drive

            case ChipType::DevRam8Bit: {
                const auto enable = chip.inputs.size() < 4 ? LogicLevel::High : in(3)[0];
                if (enable == LogicLevel::Low) {
                    changed |= set_out(0, SignalValue::disconnected(8));
                    break;
                }
                if (enable != LogicLevel::High) {
                    changed |= set_out(0, enable == LogicLevel::Contention ? SignalValue::contention(8) : SignalValue::disconnected(8));
                    break;
                }
                const auto address = in(0).as_unsigned();
                if (!address) changed |= set_out(0, non_binary_result(in(0), 8));
                else changed |= set_out(0, SignalValue::from_unsigned(static_cast<std::uint16_t>(chip.internal_state[*address & 0xffU] & 0xffU), 8));
                break;
            }

            case ChipType::Rom256x16: {
                const auto address = in(0).as_unsigned();
                if (!address) {
                    changed |= set_out(0, non_binary_result(in(0), 8));
                    changed |= set_out(1, non_binary_result(in(0), 8));
                } else {
                    const auto word = chip.internal_state[*address & 0xffU] & 0xffffU;
                    changed |= set_out(0, SignalValue::from_unsigned(static_cast<std::uint16_t>((word >> 8U) & 0xffU), 8));
                    changed |= set_out(1, SignalValue::from_unsigned(static_cast<std::uint16_t>(word & 0xffU), 8));
                }
                break;
            }

            case ChipType::Out1Bit:
            case ChipType::Out4Bit:
            case ChipType::Out8Bit:
            case ChipType::BusTerminus1Bit:
            case ChipType::BusTerminus4Bit:
            case ChipType::BusTerminus8Bit:
            case ChipType::SevenSegmentDisplay:
            case ChipType::DisplayRGB:
            case ChipType::DisplayDot:
            case ChipType::DisplayLED:
            case ChipType::Buzzer:
            case ChipType::Custom:
                break;
        }
        return changed;
    }

    bool resolve_nets(RuntimeChip& chip) {
        bool changed{};
        for (const auto& net : chip.topology.nets()) {
            auto resolved = SignalValue::disconnected(net.bit_count);
            for (const auto& endpoint : net.endpoints) {
                if (endpoint.role != EndpointRole::Driver) continue;
                const auto* port = endpoint_port(chip, endpoint.address);
                if (!port) throw std::runtime_error("runtime net endpoint disappeared in '" + chip.name + "'");
                resolved = resolve(std::move(resolved), port->value);
            }
            changed |= replace_if_changed(chip.net_values[net.id], resolved);
            for (const auto& endpoint : net.endpoints) {
                if (endpoint.role != EndpointRole::Sink) continue;
                auto* port = endpoint_port(chip, endpoint.address);
                if (!port) throw std::runtime_error("runtime net endpoint disappeared in '" + chip.name + "'");
                changed |= replace_if_changed(port->value, resolved);
            }
        }
        return changed;
    }

    bool settle_chip(RuntimeChip& chip) {
        if (chip.collapsed_cap_data_ram) return evaluate_collapsed_cap_data_ram(chip);
        if (chip.builtin) return evaluate_builtin(chip);

        std::vector<SignalValue> previous_outputs;
        previous_outputs.reserve(chip.outputs.size());
        for (const auto& output : chip.outputs) previous_outputs.push_back(output.value);

        chip.converged = false;
        chip.delta_cycles = 0;
        for (int cycle = 1; cycle <= max_delta_cycles; ++cycle) {
            chip.delta_cycles = cycle;
            bool changed = resolve_nets(chip);

            // Gauss-Seidel style settling: after each child changes its drive,
            // propagate nets immediately before evaluating the next child.
            // This gives deterministic propagation order to feedback storage
            // instead of synchronously flipping symmetric NAND loops forever.
            for (auto& child : chip.subchips) {
                changed |= settle_chip(*child);
                changed |= resolve_nets(chip);
            }

            if (!changed) {
                chip.converged = true;
                break;
            }
        }

        if (!chip.converged) {
            // The signal domain intentionally has no generic Unknown state.
            // Non-settling feedback is retained as a diagnostic and exposed
            // electrically as contention/instability.
            for (const auto& net : chip.topology.nets()) {
                const auto unstable = SignalValue::contention(net.bit_count);
                chip.net_values[net.id] = unstable;
                for (const auto& endpoint : net.endpoints) {
                    if (endpoint.role == EndpointRole::Sink) {
                        if (auto* port = endpoint_port(chip, endpoint.address)) port->value = unstable;
                    }
                }
            }
        }

        bool public_output_changed{};
        for (std::size_t i = 0; i < chip.outputs.size(); ++i) {
            public_output_changed |= chip.outputs[i].value != previous_outputs[i];
        }
        return public_output_changed;
    }

    void commit_stateful(RuntimeChip& chip) {
        if (chip.collapsed_cap_data_ram) {
            if (chip.inputs.size() >= 4) {
                const auto address=chip.inputs[0].value.as_unsigned();
                const auto data=chip.inputs[1].value.as_unsigned();
                const auto write=chip.inputs[2].value[0];
                const auto clock=chip.inputs[3].value[0];
                if (address && data && write==LogicLevel::High && clock==LogicLevel::High)
                    chip.internal_state[*address & 0xffU]=*data & 0xffU;
            }
            return;
        }
        if (chip.builtin) {
            auto in = [&](std::size_t index) { return input_value(chip, index); };
            if (chip.type == ChipType::Pulse) {
                if (!chip.internal_state.empty()) chip.internal_state[0] = in(0)[0] == LogicLevel::High ? 1U : 0U;
            } else if (chip.type == ChipType::Capacitor) {
                if (in(1)[0] == LogicLevel::High) {
                    const auto bit = in(0)[0];
                    if (bit == LogicLevel::Low || bit == LogicLevel::High)
                        chip.internal_state[0] = bit == LogicLevel::High ? 1U : 0U;
                }
            } else if (chip.type == ChipType::DevRam8Bit) {
                const auto enabled = chip.inputs.size() < 4 || in(3)[0] == LogicLevel::High;
                const auto write = in(2)[0] == LogicLevel::High;
                const auto address = in(0).as_unsigned();
                const auto data = in(1).as_unsigned();
                if (enabled && write && address && data) chip.internal_state[*address & 0xffU] = *data & 0xffU;
            }
            return;
        }
        for (auto& child : chip.subchips) commit_stateful(*child);
    }

    void gather_diagnostics(const RuntimeChip& chip, Diagnostics& result) const {
        if (!chip.builtin) {
            result.converged = result.converged && chip.converged;
            result.delta_cycles = std::max(result.delta_cycles, chip.delta_cycles);
            for (const auto& child : chip.subchips) gather_diagnostics(*child, result);
        }
    }

    void settle_root() {
        settle_chip(*root);
        last_diagnostics = {};
        gather_diagnostics(*root, last_diagnostics);
    }

    void do_step() {
        ++frame;
        settle_root();
        commit_stateful(*root);
    }

    RuntimePort* root_public_pin(int description_id, bool input_pin) {
        return input_pin ? root->input(description_id) : root->output(description_id);
    }
    const RuntimePort* root_public_pin(int description_id, bool input_pin) const {
        return input_pin ? root->input(description_id) : root->output(description_id);
    }

    [[nodiscard]] const RuntimeChip* chip_at(const std::vector<int>& path) const {
        const RuntimeChip* chip = root.get();
        for (int id : path) {
            const auto it = chip->sub_by_id.find(id);
            if (it == chip->sub_by_id.end()) return nullptr;
            chip = it->second;
        }
        return chip;
    }

    [[nodiscard]] EndpointRole endpoint_role(const RuntimeChip& circuit, PinAddress address) const {
        if (address.pin_id == 0) {
            if (circuit.input(address.pin_owner_id)) return EndpointRole::Driver;
            return EndpointRole::Sink;
        }
        const auto it = circuit.sub_by_id.find(address.pin_owner_id);
        if (it == circuit.sub_by_id.end()) return EndpointRole::Sink;
        return it->second->output(address.pin_id) ? EndpointRole::Driver : EndpointRole::Sink;
    }

    [[nodiscard]] SignalValue observed_signal(const RuntimeChip& circuit, PinAddress address) const {
        if (const auto net = circuit.topology.net_for(address)) return circuit.net_values[*net];
        if (const auto* port = endpoint_port(circuit, address)) return port->value;
        return SignalValue::disconnected(1);
    }

    [[nodiscard]] std::optional<SignalValue> observed_drive(const RuntimeChip& circuit, PinAddress address) const {
        if (endpoint_role(circuit, address) != EndpointRole::Driver) return std::nullopt;
        if (const auto* port = endpoint_port(circuit, address)) return port->value;
        return std::nullopt;
    }

    [[nodiscard]] SignalValue observed_signal(PinAddress address) const { return observed_signal(*root, address); }
    [[nodiscard]] std::optional<SignalValue> observed_drive(PinAddress address) const { return observed_drive(*root, address); }
};

Simulator::Simulator(const ChipLibrary& library, const ChipDescription& root)
    : impl_(std::make_unique<Impl>(library, root)) {}
Simulator::~Simulator() = default;
Simulator::Simulator(Simulator&&) noexcept = default;
Simulator& Simulator::operator=(Simulator&&) noexcept = default;

void Simulator::reset() { impl_->rebuild(); }
void Simulator::step() { impl_->do_step(); }
void Simulator::step(int count) { for (int i = 0; i < count; ++i) impl_->do_step(); }

void Simulator::set_root_input(int pin_description_id, SignalValue drive) {
    const RootInputDrive update{pin_description_id, std::move(drive)};
    set_root_inputs(std::span<const RootInputDrive>{&update, 1});
}

void Simulator::set_root_inputs(std::span<const RootInputDrive> drives) {
    for (const auto& update : drives) {
        auto* pin = impl_->root_public_pin(update.pin_description_id, true);
        if (!pin) throw std::runtime_error("unknown root input pin " + std::to_string(update.pin_description_id));
        if (update.drive.width() != pin->width()) throw std::invalid_argument("root input drive width does not match pin width");
    }
    for (const auto& update : drives) {
        impl_->root_public_pin(update.pin_description_id, true)->value = update.drive;
    }
    impl_->settle_root();
}

void Simulator::toggle_root_input(int pin_description_id, int bit_index) {
    auto* pin = impl_->root_public_pin(pin_description_id, true);
    if (!pin) return;
    if (bit_index < 0 || bit_index >= pin->width()) return;
    const auto current = pin->value[static_cast<std::size_t>(bit_index)];
    const auto next = current == LogicLevel::High ? LogicLevel::Low : LogicLevel::High;
    pin->value = pin->value.with_bit(static_cast<std::size_t>(bit_index), next);
    impl_->settle_root();
}

std::uint64_t Simulator::frame() const noexcept { return impl_->frame; }

SignalValue Simulator::root_output(int pin_description_id) const {
    const auto* pin = impl_->root_public_pin(pin_description_id, false);
    return pin ? pin->value : SignalValue::disconnected(1);
}

SignalValue Simulator::root_input(int pin_description_id) const {
    const auto* pin = impl_->root_public_pin(pin_description_id, true);
    return pin ? pin->value : SignalValue::disconnected(1);
}

std::vector<Simulator::ObservedPin> Simulator::observed_pins() const {
    std::vector<ObservedPin> result;
    for (const auto& pin : impl_->root->inputs) {
        const PinAddress address{0, pin.id()};
        result.push_back({address.pin_owner_id, address.pin_id, pin.width(), impl_->observed_signal(address), impl_->observed_drive(address)});
    }
    for (const auto& pin : impl_->root->outputs) {
        const PinAddress address{0, pin.id()};
        result.push_back({address.pin_owner_id, address.pin_id, pin.width(), impl_->observed_signal(address), impl_->observed_drive(address)});
    }
    for (const auto& child : impl_->root->subchips) {
        for (const auto& pin : child->inputs) {
            const PinAddress address{pin.id(), child->instance_id};
            result.push_back({address.pin_owner_id, address.pin_id, pin.width(), impl_->observed_signal(address), impl_->observed_drive(address)});
        }
        for (const auto& pin : child->outputs) {
            const PinAddress address{pin.id(), child->instance_id};
            result.push_back({address.pin_owner_id, address.pin_id, pin.width(), impl_->observed_signal(address), impl_->observed_drive(address)});
        }
    }
    return result;
}

SignalValue Simulator::observed_signal(PinAddress address) const { return impl_->observed_signal(address); }
std::optional<SignalValue> Simulator::observed_drive(PinAddress address) const { return impl_->observed_drive(address); }
SignalValue Simulator::observed_signal(const std::vector<int>& path, PinAddress address) const {
    const auto* chip = impl_->chip_at(path);
    return chip ? impl_->observed_signal(*chip, address) : SignalValue::disconnected(1);
}
std::optional<SignalValue> Simulator::observed_drive(const std::vector<int>& path, PinAddress address) const {
    const auto* chip = impl_->chip_at(path);
    return chip ? impl_->observed_drive(*chip, address) : std::nullopt;
}
Simulator::Diagnostics Simulator::diagnostics() const noexcept { return impl_->last_diagnostics; }

} // namespace dls
