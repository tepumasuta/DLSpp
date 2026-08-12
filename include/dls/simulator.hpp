#pragma once

#include "dls/logic.hpp"
#include "dls/project.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace dls {

class Simulator {
public:
    struct ObservedPin {
        int owner_id{};
        int pin_id{};
        int bit_count{1};
        SignalValue signal{};
        std::optional<SignalValue> drive;
    };

    struct Diagnostics {
        bool converged{true};
        int delta_cycles{};
    };

    struct RootInputDrive {
        int pin_description_id{};
        SignalValue drive{};
    };

    Simulator(const ChipLibrary& library, const ChipDescription& root);
    ~Simulator();
    Simulator(Simulator&&) noexcept;
    Simulator& operator=(Simulator&&) noexcept;
    Simulator(const Simulator&) = delete;
    Simulator& operator=(const Simulator&) = delete;

    void reset();
    void step();
    void step(int count);
    void set_root_input(int pin_description_id, SignalValue drive);
    void set_root_inputs(std::span<const RootInputDrive> drives);
    void toggle_root_input(int pin_description_id, int bit_index = 0);

    [[nodiscard]] std::uint64_t frame() const noexcept;
    [[nodiscard]] SignalValue root_output(int pin_description_id) const;
    [[nodiscard]] SignalValue root_input(int pin_description_id) const;
    [[nodiscard]] std::vector<ObservedPin> observed_pins() const;
    [[nodiscard]] SignalValue observed_signal(PinAddress address) const;
    [[nodiscard]] std::optional<SignalValue> observed_drive(PinAddress address) const;
    // Hierarchical observation. instance_path contains custom subchip instance IDs
    // from the current root to the circuit that owns `address`.
    [[nodiscard]] SignalValue observed_signal(const std::vector<int>& instance_path, PinAddress address) const;
    [[nodiscard]] std::optional<SignalValue> observed_drive(const std::vector<int>& instance_path, PinAddress address) const;
    [[nodiscard]] Diagnostics diagnostics() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace dls
