#include "dls/multicpu_execution.hpp"

#include <algorithm>
#include <charconv>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dls {
namespace {

OpCode decode_op(std::uint16_t encoding) noexcept {
    return static_cast<OpCode>((encoding >> 8U) & 0xffU);
}

std::uint8_t decode_arg(std::uint16_t encoding) noexcept {
    return static_cast<std::uint8_t>(encoding & 0xffU);
}

bool is_load(OpCode op) noexcept {
    return op == OpCode::RamToA || op == OpCode::RamToB;
}

bool is_store(OpCode op) noexcept {
    return op == OpCode::ConstToRam || op == OpCode::AToRam || op == OpCode::BToRam;
}

bool is_memory_operation(OpCode op) noexcept {
    return is_load(op) || is_store(op);
}

std::uint8_t request_write_data(const ArchitecturalState& state, std::uint16_t encoding) noexcept {
    switch (decode_op(encoding)) {
        case OpCode::ConstToRam: return decode_arg(encoding);
        case OpCode::AToRam: return state.a;
        case OpCode::BToRam: return state.b;
        default: return 0;
    }
}

void set_arithmetic_flags(ArchitecturalState& state, unsigned wide, std::uint8_t result) noexcept {
    state.zero = result == 0;
    state.negative = (result & 0x80U) != 0;
    state.carry = wide > 0xffU;
}

} // namespace

std::string_view multicpu_stage_name(MulticpuStage stage) noexcept {
    switch (stage) {
        case MulticpuStage::DualPrivateMemory: return "MC-01 DUAL PRIVATE CAP-RAM";
        case MulticpuStage::SharedFixedPriority: return "MC-02 SHARED RAM / FIXED PRIORITY";
        case MulticpuStage::SharedRoundRobin: return "MC-03 SHARED RAM / ROUND ROBIN";
        case MulticpuStage::SharedBanked: return "MC-04 TWO-BANK SHARED RAM";
    }
    return "MULTICPU";
}

std::optional<MulticpuStage> multicpu_stage_from_chip_name(std::string_view name) noexcept {
    std::size_t start{};
    if (name.starts_with("MBOARD-")) start = 7;
    else if (name.starts_with("MCPU-")) start = 5;
    else return std::nullopt;
    if (start + 2 > name.size()) return std::nullopt;
    unsigned number{};
    const auto [ptr, ec] = std::from_chars(name.data() + start, name.data() + start + 2, number);
    if (ec != std::errc{} || ptr != name.data() + start + 2 || number < 1 || number > 4) return std::nullopt;
    return static_cast<MulticpuStage>(number);
}

MulticpuExecution::MulticpuExecution(MulticpuStage stage, std::array<ProgramImage, core_count> programs)
    : stage_(stage) {
    for (std::size_t core = 0; core < core_count; ++core) cores_[core].program = std::move(programs[core]);
    reset();
}

MulticpuExecution::Core& MulticpuExecution::checked_core(std::size_t core) {
    if (core >= core_count) throw std::out_of_range("multicpu core index must be 0 or 1");
    return cores_[core];
}

const MulticpuExecution::Core& MulticpuExecution::checked_core(std::size_t core) const {
    if (core >= core_count) throw std::out_of_range("multicpu core index must be 0 or 1");
    return cores_[core];
}

void MulticpuExecution::charge_memories() noexcept {
    auto charge = [](auto& capacitors, const auto& bytes) {
        for (std::size_t address = 0; address < capacitors.size(); ++address) {
            for (std::size_t bit = 0; bit < capacitors[address].size(); ++bit)
                capacitors[address][bit] = static_cast<std::uint8_t>((bytes[address] >> bit) & 1U);
        }
    };
    for (std::size_t core = 0; core < core_count; ++core)
        charge(private_data_capacitors_[core], cores_[core].program.data);
    charge(shared_data_capacitors_, cores_[0].program.data);
}

void MulticpuExecution::reset() {
    for (auto& core : cores_) {
        core.state = {};
        core.state.data = core.program.data;
        core.instruction_memory.load(core.program.code);
        core.current.reset();
        core.phase = 0;
        core.memory_request_ready = false;
        core.phase_text = "RESET";
        core.cycles = 0;
        core.retired = 0;
        core.memory_operations = 0;
        core.memory_service_cycles = 0;
        core.arbitration_wait_cycles = 0;
    }
    charge_memories();
    if (stage_ != MulticpuStage::DualPrivateMemory) {
        cores_[0].state.data = cores_[0].program.data;
        cores_[1].state.data = cores_[0].program.data;
    }
    ports_ = {};
    // A deterministic power-on turn of CPU 1 makes the first tie visibly
    // different from fixed CPU-0 priority; every completed grant rotates it.
    next_priority_ = {1, 1};
    system_cycles_ = 0;
    contention_cycles_ = 0;
    parallel_memory_service_cycles_ = 0;
    clock_high_ = false;
}

bool MulticpuExecution::halted() const noexcept {
    return std::ranges::all_of(cores_, [](const Core& core) { return core.state.halted; });
}

bool MulticpuExecution::core_halted(std::size_t core) const {
    return checked_core(core).state.halted;
}

const ArchitecturalState& MulticpuExecution::state(std::size_t core) const {
    return checked_core(core).state;
}

const ProgramImage& MulticpuExecution::program(std::size_t core) const {
    return checked_core(core).program;
}

MulticpuCoreMetrics MulticpuExecution::core_metrics(std::size_t core) const {
    const auto& value = checked_core(core);
    return {
        value.cycles,
        value.retired,
        value.memory_operations,
        value.memory_service_cycles,
        value.arbitration_wait_cycles,
        value.instruction_memory.dram_reads(),
        value.instruction_memory.dram_wait_cycles(),
    };
}

MulticpuMetrics MulticpuExecution::metrics() const noexcept {
    return {system_cycles_, contention_cycles_, parallel_memory_service_cycles_};
}

std::string_view MulticpuExecution::core_phase(std::size_t core) const {
    return checked_core(core).phase_text;
}

std::optional<MulticpuExecution::MemoryRequest> MulticpuExecution::pending_memory_request(std::size_t core_index) const {
    const auto& core = checked_core(core_index);
    if (!core.current || core.phase != 2 || !core.memory_request_ready) return std::nullopt;
    const auto op = decode_op(core.current->encoding);
    if (!is_memory_operation(op)) return std::nullopt;
    return MemoryRequest{
        core_index,
        core.state.ram_address,
        is_store(op),
        request_write_data(core.state, core.current->encoding),
    };
}

bool MulticpuExecution::memory_request_active(std::size_t core) const {
    return pending_memory_request(core).has_value();
}

bool MulticpuExecution::memory_request_write_enable(std::size_t core) const {
    const auto request = pending_memory_request(core);
    return request && request->write;
}

std::uint8_t MulticpuExecution::memory_request_address(std::size_t core) const {
    const auto request = pending_memory_request(core);
    return request ? request->address : checked_core(core).state.ram_address;
}

std::uint8_t MulticpuExecution::memory_request_write_data(std::size_t core) const {
    const auto request = pending_memory_request(core);
    return request ? request->write_data : 0;
}

std::uint8_t MulticpuExecution::read_memory(std::size_t core, std::uint8_t address) const noexcept {
    const auto& capacitors = stage_ == MulticpuStage::DualPrivateMemory
        ? private_data_capacitors_[core][address]
        : shared_data_capacitors_[address];
    std::uint8_t value{};
    for (std::size_t bit = 0; bit < capacitors.size(); ++bit)
        value |= static_cast<std::uint8_t>((capacitors[bit] & 1U) << bit);
    return value;
}

std::uint8_t MulticpuExecution::data_memory_byte(std::size_t core, std::uint8_t address) const {
    static_cast<void>(checked_core(core));
    return read_memory(core, address);
}

void MulticpuExecution::write_memory(std::size_t core, std::uint8_t address, std::uint8_t value) noexcept {
    auto write_capacitors = [value](auto& capacitors) {
        for (std::size_t bit = 0; bit < capacitors.size(); ++bit)
            capacitors[bit] = static_cast<std::uint8_t>((value >> bit) & 1U);
    };
    if (stage_ == MulticpuStage::DualPrivateMemory) {
        write_capacitors(private_data_capacitors_[core][address]);
        cores_[core].state.data[address] = value;
    } else {
        write_capacitors(shared_data_capacitors_[address]);
        for (auto& value_core : cores_) value_core.state.data[address] = value;
    }
}

void MulticpuExecution::advance_core(std::size_t core_index) {
    auto& core = cores_[core_index];
    if (core.state.halted) {
        core.phase_text = "HALTED";
        return;
    }

    ++core.cycles;
    core.instruction_memory.tick();
    if (!core.current) {
        const auto encoding = core.instruction_memory.read_dram(core.state.pc);
        if (!encoding) {
            core.phase_text = "CAP-ROM WAIT";
            return;
        }
        core.current = PendingInstruction{core.state.pc, *encoding};
        core.phase = 0;
    }

    if (core.phase == 0) core.state.ir = core.current->encoding;
    if (core.phase == 2) {
        if (is_memory_operation(decode_op(core.current->encoding))) {
            core.memory_request_ready = true;
            core.phase_text = "CAP-RAM REQUEST";
            return;
        }
        commit_instruction(core_index, std::nullopt);
        return;
    }

    ++core.phase;
    core.phase_text = core.phase == 1 ? "DECODE" : "EXECUTE";
}

std::size_t MulticpuExecution::port_for(const MemoryRequest& request) const noexcept {
    if (stage_ == MulticpuStage::DualPrivateMemory) return request.core;
    if (stage_ == MulticpuStage::SharedBanked) return request.address & 1U;
    return 0;
}

void MulticpuExecution::service_memory() {
    std::array<std::optional<MemoryRequest>, core_count> pending{};
    for (std::size_t core = 0; core < core_count; ++core) pending[core] = pending_memory_request(core);

    const std::size_t port_count = (stage_ == MulticpuStage::SharedFixedPriority ||
                                    stage_ == MulticpuStage::SharedRoundRobin) ? 1 : 2;
    for (std::size_t port = 0; port < port_count; ++port) {
        std::vector<MemoryRequest> candidates;
        for (const auto& request : pending) {
            if (request && port_for(*request) == port) candidates.push_back(*request);
        }
        if (candidates.size() > 1) ++contention_cycles_;
        if (ports_[port].request || candidates.empty()) continue;

        auto selected = candidates.front();
        if (stage_ == MulticpuStage::SharedFixedPriority) {
            selected = *std::ranges::min_element(candidates, {}, &MemoryRequest::core);
        } else if (stage_ == MulticpuStage::SharedRoundRobin || stage_ == MulticpuStage::SharedBanked) {
            const auto preferred = next_priority_[port];
            if (const auto it = std::ranges::find(candidates, preferred, &MemoryRequest::core); it != candidates.end())
                selected = *it;
            else
                selected = *std::ranges::min_element(candidates, {}, &MemoryRequest::core);
        }
        ports_[port] = MemoryPort{selected, capacitor_ram_service_cycles};
    }

    for (std::size_t core = 0; core < core_count; ++core) {
        if (!pending[core]) continue;
        const auto port = port_for(*pending[core]);
        if (!ports_[port].request || ports_[port].request->core != core)
            ++cores_[core].arbitration_wait_cycles;
    }

    std::size_t active_ports{};
    for (std::size_t port = 0; port < port_count; ++port) {
        auto& memory_port = ports_[port];
        if (!memory_port.request) continue;
        ++active_ports;
        auto& core = cores_[memory_port.request->core];
        ++core.memory_service_cycles;
        --memory_port.remaining;
    }
    if (active_ports > 1) ++parallel_memory_service_cycles_;

    for (std::size_t port = 0; port < port_count; ++port) {
        auto& memory_port = ports_[port];
        if (!memory_port.request || memory_port.remaining > 0) continue;
        const auto request = *memory_port.request;
        const auto load_value = request.write ? std::optional<std::uint8_t>{}
                                              : std::optional<std::uint8_t>{read_memory(request.core, request.address)};
        commit_instruction(request.core, load_value);
        ++cores_[request.core].memory_operations;
        if (stage_ == MulticpuStage::SharedRoundRobin || stage_ == MulticpuStage::SharedBanked)
            next_priority_[port] = (request.core + 1U) % core_count;
        memory_port = {};
    }
}

void MulticpuExecution::commit_instruction(std::size_t core_index, std::optional<std::uint8_t> load_value) {
    auto& core = cores_[core_index];
    if (!core.current) throw std::logic_error("cannot commit without a current instruction");
    auto& state = core.state;
    const auto encoding = core.current->encoding;
    const auto address = core.current->address;
    const auto op = decode_op(encoding);
    const auto arg = decode_arg(encoding);
    std::uint8_t next_pc = static_cast<std::uint8_t>(address + 1U);

    const auto alu = [&](unsigned wide) {
        state.a = static_cast<std::uint8_t>(wide);
        set_arithmetic_flags(state, wide, state.a);
    };
    const auto compare = [&](unsigned wide) {
        set_arithmetic_flags(state, wide, static_cast<std::uint8_t>(wide));
    };

    switch (op) {
        case OpCode::Add: alu(static_cast<unsigned>(state.a) + state.b); break;
        case OpCode::AddConst: alu(static_cast<unsigned>(state.a) + arg); break;
        case OpCode::Subtract: alu(static_cast<unsigned>(state.a) - state.b); break;
        case OpCode::SubtractConst: alu(static_cast<unsigned>(state.a) - arg); break;
        case OpCode::Compare: compare(static_cast<unsigned>(state.a) - state.b); break;
        case OpCode::CompareConst: compare(static_cast<unsigned>(state.a) - arg); break;
        case OpCode::LeftShift: alu(static_cast<unsigned>(state.a) << 1U); break;
        case OpCode::BitwiseAnd: alu(state.a & state.b); break;
        case OpCode::BitwiseAndConst: alu(state.a & arg); break;
        case OpCode::BitwiseOr: alu(state.a | state.b); break;
        case OpCode::BitwiseOrConst: alu(state.a | arg); break;
        case OpCode::Jump: next_pc = arg; break;
        case OpCode::JumpIfZero: if (state.zero) next_pc = arg; break;
        case OpCode::JumpIfNotZero: if (!state.zero) next_pc = arg; break;
        case OpCode::ARegSetConstant: state.a = arg; break;
        case OpCode::RamToA:
            if (!load_value) throw std::logic_error("RAM_TO_A completed without memory data");
            state.a = *load_value;
            break;
        case OpCode::BToA: state.a = state.b; break;
        case OpCode::ConstToB: state.b = arg; break;
        case OpCode::RamToB:
            if (!load_value) throw std::logic_error("RAM_TO_B completed without memory data");
            state.b = *load_value;
            break;
        case OpCode::AToB: state.b = state.a; break;
        case OpCode::AToRamAddress: state.ram_address = state.a; break;
        case OpCode::ConstToRamAddress: state.ram_address = arg; break;
        case OpCode::ConstToRam: write_memory(core_index, state.ram_address, arg); break;
        case OpCode::AToRam: write_memory(core_index, state.ram_address, state.a); break;
        case OpCode::BToRam: write_memory(core_index, state.ram_address, state.b); break;
        case OpCode::AToDisplayReg: state.display_register = state.a; break;
        case OpCode::BToDisplayReg: state.display_register = state.b; break;
        case OpCode::DisplayWrite:
            state.display[static_cast<std::size_t>(state.b & 15U) * 16U + (state.a & 15U)] = state.display_register ? 1U : 0U;
            break;
        case OpCode::Halt:
            state.halted = true;
            next_pc = address;
            break;
    }

    state.ir = encoding;
    state.pc = next_pc;
    ++core.retired;
    core.current.reset();
    core.phase = 0;
    core.memory_request_ready = false;
    core.phase_text = state.halted ? "HALTED" : "RETIRED";
}

void MulticpuExecution::rising_edge() {
    if (halted()) return;
    ++system_cycles_;
    for (std::size_t core = 0; core < core_count; ++core) advance_core(core);
    service_memory();
}

void MulticpuExecution::half_step() {
    clock_high_ = !clock_high_;
    if (clock_high_) rising_edge();
}

void MulticpuExecution::cycle() {
    if (clock_high_) half_step();
    half_step();
    half_step();
}

} // namespace dls
