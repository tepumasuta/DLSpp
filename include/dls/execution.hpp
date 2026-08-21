#pragma once

#include "dls/instruction_memory.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dls {

enum class ArchitectureKind : std::uint8_t {
    LiteralFde = 1,
    Multicycle,
    HardwiredControl,
    Microcoded,
    InstructionCache,
    Pipeline3,
    Pipeline5,
    HazardDetection,
    Forwarding,
    BranchPrediction,
    Superscalar2,
    MicroOps,
    RegisterRenaming,
    OutOfOrder,
    MultipleExecutionUnits,
    ReorderBuffer,
};

[[nodiscard]] std::string_view architecture_name(ArchitectureKind kind) noexcept;
[[nodiscard]] std::optional<ArchitectureKind> architecture_from_chip_name(std::string_view name) noexcept;

enum class OpCode : std::uint8_t {
    Add,
    AddConst,
    Subtract,
    SubtractConst,
    Compare,
    CompareConst,
    LeftShift,
    BitwiseAnd,
    BitwiseAndConst,
    BitwiseOr,
    BitwiseOrConst,
    Jump,
    JumpIfZero,
    JumpIfNotZero,
    ARegSetConstant,
    RamToA,
    BToA,
    ConstToB,
    RamToB,
    AToB,
    AToRamAddress,
    ConstToRamAddress,
    ConstToRam,
    AToRam,
    BToRam,
    AToDisplayReg,
    BToDisplayReg,
    DisplayWrite,
    Halt,
};

struct ProgramLine {
    std::uint8_t address{};
    std::uint16_t encoding{};
    std::string source;
    std::string disassembly;
};

struct ProgramImage {
    std::array<std::uint16_t, 256> code{};
    std::array<std::uint8_t, 256> data{};
    std::vector<ProgramLine> listing;
    std::uint16_t size{};
};

[[nodiscard]] constexpr std::uint16_t encode_instruction(OpCode op, std::uint8_t operand = 0) noexcept {
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(op) << 8U) | operand);
}
[[nodiscard]] ProgramImage assemble_program(std::string_view source);
[[nodiscard]] ProgramImage default_demo_program();
[[nodiscard]] ProgramImage original_test_program();
[[nodiscard]] std::string disassemble_instruction(std::uint16_t encoding);

struct ArchitecturalState {
    std::uint8_t pc{};
    std::uint16_t ir{};
    std::uint8_t a{};
    std::uint8_t b{};
    std::uint8_t ram_address{};
    std::uint8_t display_register{};
    bool zero{};
    bool negative{};
    bool carry{};
    bool halted{};
    std::array<std::uint8_t, 256> data{};
    std::array<std::uint8_t, 16 * 16> display{};
};

struct ArchitectureDebugState {
    std::string phase;
    std::vector<std::string> lines;
};

class CpuExecution {
public:
    explicit CpuExecution(ArchitectureKind architecture, ProgramImage program = default_demo_program());

    void reset();
    void set_program(ProgramImage program);
    void half_step();
    void cycle();
    void instruction();

    [[nodiscard]] ArchitectureKind architecture() const noexcept { return architecture_; }
    [[nodiscard]] bool clock_high() const noexcept { return clock_high_; }
    [[nodiscard]] std::uint64_t cycles() const noexcept { return cycles_; }
    [[nodiscard]] std::uint64_t retired() const noexcept { return retired_; }
    [[nodiscard]] std::uint64_t branch_predictions() const noexcept { return branch_predictions_; }
    [[nodiscard]] std::uint64_t branch_mispredictions() const noexcept { return branch_mispredictions_; }
    [[nodiscard]] std::uint64_t stalls() const noexcept { return stalls_; }
    [[nodiscard]] std::uint64_t forwarded_operands() const noexcept { return forwarded_operands_; }
    [[nodiscard]] std::uint64_t issued_uops() const noexcept { return issued_uops_; }
    [[nodiscard]] std::uint64_t out_of_order_issues() const noexcept { return out_of_order_issues_; }
    [[nodiscard]] std::uint64_t renamed_destinations() const noexcept { return renamed_destinations_; }
    [[nodiscard]] std::uint64_t load_store_forwards() const noexcept { return load_store_forwards_; }
    [[nodiscard]] std::uint64_t memory_wait_cycles() const noexcept { return memory_wait_cycles_; }
    [[nodiscard]] std::uint64_t program_memory_reads() const noexcept { return instruction_memory_.dram_reads(); }
    [[nodiscard]] std::uint64_t instruction_memory_wait_cycles() const noexcept { return instruction_memory_.dram_wait_cycles(); }
    [[nodiscard]] std::uint64_t instruction_cache_hits() const noexcept { return instruction_memory_.cache_hits(); }
    [[nodiscard]] std::uint64_t instruction_cache_misses() const noexcept { return instruction_memory_.cache_misses(); }
    [[nodiscard]] std::uint64_t instruction_cache_line_fills() const noexcept { return instruction_memory_.cache_line_fills(); }
    [[nodiscard]] std::uint16_t program_memory_word(std::uint8_t address) const noexcept { return instruction_memory_.inspect(address); }
    [[nodiscard]] std::uint8_t data_memory_byte(std::uint8_t address) const noexcept { return read_data_memory(address); }
    [[nodiscard]] bool data_memory_bus_active() const noexcept;
    [[nodiscard]] bool data_memory_bus_write_enable() const noexcept;
    [[nodiscard]] std::uint8_t data_memory_bus_address() const noexcept;
    [[nodiscard]] std::uint8_t data_memory_bus_write_data() const noexcept;
    [[nodiscard]] std::uint8_t data_memory_bus_read_data() const noexcept;
    [[nodiscard]] static constexpr int capacitor_ram_service_cycles() noexcept { return 6; }
    [[nodiscard]] static constexpr int capacitor_program_rom_service_cycles() noexcept { return InstructionMemory::dram_read_cycles; }
    [[nodiscard]] bool halted() const noexcept { return state_.halted; }
    [[nodiscard]] const ArchitecturalState& state() const noexcept { return state_; }
    [[nodiscard]] const ProgramImage& program() const noexcept { return program_; }
    [[nodiscard]] const ArchitectureDebugState& debug() const noexcept { return debug_; }

    [[nodiscard]] std::string probe_text(std::string_view role) const;
    [[nodiscard]] std::string probe_hex_text(std::string_view role) const;

private:
    static constexpr int logical_register_count = 5;
    static constexpr int physical_register_count = 64;

    enum LogicalRegister : int { RegA=0, RegB=1, RegMar=2, RegFlags=3, RegDisplay=4 };

    struct Effect {
        std::uint8_t next_pc{};
        bool write_a{}; std::uint8_t a{};
        bool write_b{}; std::uint8_t b{};
        bool write_mar{}; std::uint8_t mar{};
        bool write_flags{}; bool zero{}; bool negative{}; bool carry{};
        bool write_display_register{}; std::uint8_t display_register{};
        bool write_memory{}; std::uint8_t memory_address{}; std::uint8_t memory_value{};
        bool write_pixel{}; std::uint8_t pixel_x{}; std::uint8_t pixel_y{}; std::uint8_t pixel_value{};
        bool halt{};
    };

    struct Token {
        std::uint64_t serial{};
        std::uint8_t address{};
        std::uint16_t encoding{};
        std::uint8_t predicted_next{};
        std::uint8_t read_mask{};
        std::uint8_t write_mask{};

        std::uint8_t operand_a{};
        std::uint8_t operand_b{};
        std::uint8_t operand_mar{};
        std::uint8_t operand_display{};
        bool operand_zero{};
        bool operand_negative{};
        bool operand_carry{};
        bool operands_latched{};

        Effect effect{};
        bool effect_ready{};
        bool memory_address_ready{};
        std::uint8_t memory_address{};
        bool store_data_ready{};
        std::uint8_t store_data{};
        bool memory_bypassed{};
        bool branch_resolved{};
        bool mispredicted{};

        int remaining{};
        bool issued{};
        bool done{};

        int uop_index{};
        int uop_count{1};
        std::string uop;

        std::array<int,logical_register_count> source_physical{{-1,-1,-1,-1,-1}};
        std::array<int,logical_register_count> destination_physical{{-1,-1,-1,-1,-1}};
        std::array<int,logical_register_count> stale_physical{{-1,-1,-1,-1,-1}};
        std::array<int,logical_register_count> rename_checkpoint{{-1,-1,-1,-1,-1}};
        bool has_rename_checkpoint{};
    };

    ArchitectureKind architecture_;
    ProgramImage program_;
    ArchitecturalState state_{};
    ArchitectureDebugState debug_{};
    bool clock_high_{};
    std::uint64_t cycles_{};
    std::uint64_t retired_{};
    std::uint64_t next_serial_{};
    std::uint64_t branch_predictions_{};
    std::uint64_t branch_mispredictions_{};
    std::uint64_t stalls_{};
    std::uint64_t forwarded_operands_{};
    std::uint64_t issued_uops_{};
    std::uint64_t out_of_order_issues_{};
    std::uint64_t renamed_destinations_{};
    std::uint64_t load_store_forwards_{};
    std::uint64_t memory_wait_cycles_{};
    InstructionMemory instruction_memory_{};
    // 256 x 8 ideal capacitor charges backing the external data RAM.
    // ArchitecturalState::data is the ISA-visible mirror, not the storage source.
    std::array<std::array<std::uint8_t,8>,256> data_capacitors_{};
    std::array<std::uint8_t,256> branch_predictor_{};
    std::uint8_t fetch_pc_{};
    int phase_index_{};
    int micro_pc_{};
    std::optional<Token> current_;
    std::vector<std::optional<Token>> stages_;
    std::vector<Token> queue_;
    std::vector<Token> rob_;

    struct Pipeline5Features {
        bool detects_hazards{};
        bool forwards_operands{};
        bool predicts_branches{};

        [[nodiscard]] static constexpr Pipeline5Features naive() noexcept { return {}; }
        [[nodiscard]] static constexpr Pipeline5Features hazard_detection() noexcept {
            return {true, false, false};
        }
        [[nodiscard]] static constexpr Pipeline5Features forwarding() noexcept {
            return {true, true, false};
        }
        [[nodiscard]] static constexpr Pipeline5Features branch_prediction() noexcept {
            return {true, true, true};
        }
    };

    struct RenamedBackendFeatures {
        bool out_of_order{};
        bool multiple_units{};
        bool precise_retirement{};

        [[nodiscard]] static constexpr RenamedBackendFeatures register_renaming() noexcept { return {}; }
        [[nodiscard]] static constexpr RenamedBackendFeatures out_of_order_issue() noexcept {
            return {true, false, false};
        }
        [[nodiscard]] static constexpr RenamedBackendFeatures multiple_execution_units() noexcept {
            return {true, true, false};
        }
        [[nodiscard]] static constexpr RenamedBackendFeatures reorder_buffer() noexcept {
            return {true, true, true};
        }
    };

    std::array<int,logical_register_count> rename_map_{{0,1,2,3,4}};
    std::array<int,logical_register_count> committed_map_{{0,1,2,3,4}};
    std::array<std::uint8_t,physical_register_count> physical_values_{};
    std::array<bool,physical_register_count> physical_ready_{};
    std::array<bool,physical_register_count> physical_in_use_{};

    void rising_edge();
    void advance_sequential(int phases, std::string_view label);
    void advance_hardwired();
    void advance_microcoded();
    void advance_pipeline3();
    void advance_pipeline5(Pipeline5Features features);
    void advance_superscalar();
    void advance_microops();
    void advance_renamed_backend(RenamedBackendFeatures features);

    [[nodiscard]] std::optional<Token> fetch_token(bool prediction = false);
    [[nodiscard]] Effect evaluate_effect(const Token& token, bool read_memory) const;
    void latch_architectural_operands(Token& token) const;
    void commit_effect(const Token& token);
    void resolve_branch(Token& token);
    void flush_pipeline_to(std::uint8_t pc);
    void flush_backend_after(std::size_t branch_index, const Token& branch);

    void reset_physical_registers();
    void charge_data_memory() noexcept;
    [[nodiscard]] std::uint8_t read_data_memory(std::uint8_t address) const noexcept;
    void write_data_memory(std::uint8_t address, std::uint8_t value) noexcept;
    [[nodiscard]] int allocate_physical();
    void release_physical(int tag);
    void rename_token(Token& token);
    [[nodiscard]] bool physical_sources_ready(const Token& token) const;
    void latch_physical_operands(Token& token) const;
    void writeback_physical(Token& token);
    void commit_backend_token(Token& token);

    [[nodiscard]] static bool is_memory_operation(OpCode op) noexcept;
    [[nodiscard]] const Token* active_data_memory_token() const noexcept;
    [[nodiscard]] bool memory_port_busy(const std::vector<Token>& tokens, const Token* except = nullptr) const noexcept;
    void update_debug();
};

} // namespace dls
