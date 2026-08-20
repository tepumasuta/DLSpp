#pragma once

#include "dls/execution.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dls {

enum class MulticpuStage : std::uint8_t {
    DualPrivateMemory = 1,
    SharedFixedPriority,
    SharedRoundRobin,
    SharedBanked,
};

[[nodiscard]] std::string_view multicpu_stage_name(MulticpuStage stage) noexcept;
[[nodiscard]] std::optional<MulticpuStage> multicpu_stage_from_chip_name(std::string_view name) noexcept;

struct MulticpuCoreMetrics {
    std::uint64_t cycles{};
    std::uint64_t retired{};
    std::uint64_t memory_operations{};
    std::uint64_t memory_service_cycles{};
    std::uint64_t arbitration_wait_cycles{};
    std::uint64_t program_memory_reads{};
    std::uint64_t program_memory_wait_cycles{};
};

struct MulticpuMetrics {
    std::uint64_t system_cycles{};
    std::uint64_t contention_cycles{};
    std::uint64_t parallel_memory_service_cycles{};
};

class MulticpuExecution {
public:
    static constexpr std::size_t core_count = 2;
    static constexpr int capacitor_ram_service_cycles = CpuExecution::capacitor_ram_service_cycles();

    explicit MulticpuExecution(
        MulticpuStage stage,
        std::array<ProgramImage, core_count> programs = {default_demo_program(), default_demo_program()});

    void reset();
    void half_step();
    void cycle();

    [[nodiscard]] MulticpuStage stage() const noexcept { return stage_; }
    [[nodiscard]] bool clock_high() const noexcept { return clock_high_; }
    [[nodiscard]] bool halted() const noexcept;
    [[nodiscard]] bool core_halted(std::size_t core) const;
    [[nodiscard]] const ArchitecturalState& state(std::size_t core) const;
    [[nodiscard]] const ProgramImage& program(std::size_t core) const;
    [[nodiscard]] MulticpuCoreMetrics core_metrics(std::size_t core) const;
    [[nodiscard]] MulticpuMetrics metrics() const noexcept;
    [[nodiscard]] std::string_view core_phase(std::size_t core) const;

    [[nodiscard]] bool memory_request_active(std::size_t core) const;
    [[nodiscard]] bool memory_request_write_enable(std::size_t core) const;
    [[nodiscard]] std::uint8_t memory_request_address(std::size_t core) const;
    [[nodiscard]] std::uint8_t memory_request_write_data(std::size_t core) const;
    [[nodiscard]] std::uint8_t data_memory_byte(std::size_t core, std::uint8_t address) const;

private:
    struct PendingInstruction {
        std::uint8_t address{};
        std::uint16_t encoding{};
    };

    struct Core {
        ProgramImage program;
        ArchitecturalState state{};
        InstructionMemory instruction_memory{};
        std::optional<PendingInstruction> current;
        int phase{};
        bool memory_request_ready{};
        std::string phase_text;
        std::uint64_t cycles{};
        std::uint64_t retired{};
        std::uint64_t memory_operations{};
        std::uint64_t memory_service_cycles{};
        std::uint64_t arbitration_wait_cycles{};
    };

    struct MemoryRequest {
        std::size_t core{};
        std::uint8_t address{};
        bool write{};
        std::uint8_t write_data{};
    };

    struct MemoryPort {
        std::optional<MemoryRequest> request;
        int remaining{};
    };

    MulticpuStage stage_;
    std::array<Core, core_count> cores_;
    std::array<std::array<std::array<std::uint8_t, 8>, 256>, core_count> private_data_capacitors_{};
    std::array<std::array<std::uint8_t, 8>, 256> shared_data_capacitors_{};
    std::array<MemoryPort, 2> ports_{};
    std::array<std::size_t, 2> next_priority_{};
    std::uint64_t system_cycles_{};
    std::uint64_t contention_cycles_{};
    std::uint64_t parallel_memory_service_cycles_{};
    bool clock_high_{};

    [[nodiscard]] Core& checked_core(std::size_t core);
    [[nodiscard]] const Core& checked_core(std::size_t core) const;
    void advance_core(std::size_t core);
    void rising_edge();
    void service_memory();
    void commit_instruction(std::size_t core, std::optional<std::uint8_t> load_value);
    [[nodiscard]] std::optional<MemoryRequest> pending_memory_request(std::size_t core) const;
    [[nodiscard]] std::size_t port_for(const MemoryRequest& request) const noexcept;
    [[nodiscard]] std::uint8_t read_memory(std::size_t core, std::uint8_t address) const noexcept;
    void write_memory(std::size_t core, std::uint8_t address, std::uint8_t value) noexcept;
    void charge_memories() noexcept;
};

} // namespace dls
