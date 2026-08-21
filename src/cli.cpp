#include "dls/project.hpp"
#include "dls/simulator.hpp"
#include "dls/execution.hpp"
#include "dls/multicpu_execution.hpp"

#include <iomanip>
#include <fstream>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void usage() {
    std::cerr << "usage:\n"
              << "  dls_cli validate <project>\n"
              << "  dls_cli list <project>\n"
              << "  dls_cli migrate <project>\n"
              << "  dls_cli dump <project> <chip>\n"
              << "  dls_cli simulate <project> <chip> [steps]\n"
              << "  dls_cli assemble <project> [program.asm]\n"
              << "  dls_cli run-arch <project> <1..16> [cycles]\n"
              << "  dls_cli run-program <project> <1..16> <program.asm> [max-cycles]\n"
              << "  dls_cli bench-program <project> <program.asm> [max-cycles]\n"
              << "  dls_cli run-multicpu <project> <1..4> <core0.asm> <core1.asm> [max-cycles]\n"
              << "  dls_cli bench-multicpu <project> <core0.asm> <core1.asm> [max-cycles]\n";
}

void print_pin(std::string_view prefix, const dls::PinDescription& pin) {
    std::cout << "  " << prefix << " id=" << pin.id << " bits=" << pin.bit_count << " name='" << pin.name << "'\n";
}

dls::ProgramImage load_program(const std::filesystem::path& path) {
    std::ifstream input{path};
    if (!input) throw std::runtime_error("cannot open assembly source: " + path.string());
    std::ostringstream source;
    source << input.rdbuf();
    return dls::assemble_program(source.str());
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 3) { usage(); return 2; }
        const std::string command = argv[1];

        if (command == "migrate") {
            const bool needed = dls::Project::requires_migration(argv[2]);
            dls::Project::migrate_legacy(argv[2]);
            const auto migrated = dls::Project::load(argv[2]);
            const auto issues = migrated.validate();
            if (!issues.empty()) throw std::runtime_error("migrated YAML project failed validation");
            if (needed) {
                std::cout << "migrated " << migrated.chips().names().size() << " chips to required YAML v1; legacy JSON removed\n";
            } else {
                std::cout << "project already uses required YAML v1\n";
            }
            return 0;
        }

        const bool migration_required = dls::Project::requires_migration(argv[2]);
        auto project = dls::Project::load(argv[2]);
        if (migration_required) {
            std::cerr << "migrated legacy project to required YAML v1 before executing '" << command << "'\n";
        }

        if (command == "validate") {
            const auto issues = project.validate();
            if (issues.empty()) {
                std::cout << "OK: " << project.chips().names().size() << " custom chips validated; max hierarchy depth " << project.maximum_hierarchy_depth() << "\n";
                return 0;
            }
            for (const auto& issue : issues) std::cout << issue.chip << ": " << issue.message << '\n';
            std::cout << issues.size() << " issue(s)\n";
            return 1;
        }

        if (command == "list") {
            for (const auto& name : project.chips().names()) std::cout << name << '\n';
            return 0;
        }

        if (command == "assemble") {
            const auto source_path = argc >= 4 ? std::filesystem::path{argv[3]} : project.directory() / "program.asm";
            std::ifstream input{source_path};
            if (!input) throw std::runtime_error("cannot open assembly source: " + source_path.string());
            std::ostringstream source;
            source << input.rdbuf();
            const auto image = dls::assemble_program(source.str());
            for (const auto& line : image.listing) {
                std::cout << std::hex << std::uppercase << std::setw(2) << std::setfill('0')
                          << static_cast<unsigned>(line.address) << "  "
                          << std::setw(4) << static_cast<unsigned>(line.encoding) << std::dec
                          << "  " << line.disassembly << '\n';
            }
            std::cout << "data:";
            for (std::size_t i = 0; i < image.data.size(); ++i) {
                std::cout << ' ' << std::hex << i << ':' << static_cast<unsigned>(image.data[i]);
            }
            std::cout << std::dec << '\n';
            return 0;
        }

        if (command == "bench-multicpu") {
            if (argc < 5) { usage(); return 2; }
            const int max_cycles = argc >= 6 ? std::stoi(argv[5]) : 1000000;
            if (max_cycles <= 0) throw std::runtime_error("max-cycles must be positive");
            const auto core0=load_program(argv[3]);
            const auto core1=load_program(argv[4]);
            std::cout << "stage\thalted\tcycles\tcontention\tparallel\t"
                         "c0_cycles\tc0_retired\tc0_mem\tc0_service\tc0_arb_wait\tc0_rom_wait\tc0_a\tc0_b\tc0_mar\t"
                         "c1_cycles\tc1_retired\tc1_mem\tc1_service\tc1_arb_wait\tc1_rom_wait\tc1_a\tc1_b\tc1_mar\n";
            for(int raw=1;raw<=4;++raw) {
                dls::MulticpuExecution system(static_cast<dls::MulticpuStage>(raw),{core0,core1});
                while(!system.halted() && system.metrics().system_cycles<static_cast<std::uint64_t>(max_cycles)) system.cycle();
                const auto total=system.metrics();
                const auto c0=system.core_metrics(0);
                const auto c1=system.core_metrics(1);
                std::cout << raw << '\t' << (system.halted()?1:0) << '\t' << total.system_cycles << '\t'
                          << total.contention_cycles << '\t' << total.parallel_memory_service_cycles << '\t'
                          << c0.cycles << '\t' << c0.retired << '\t' << c0.memory_operations << '\t'
                          << c0.memory_service_cycles << '\t' << c0.arbitration_wait_cycles << '\t'
                          << c0.program_memory_wait_cycles << '\t' << static_cast<unsigned>(system.state(0).a) << '\t'
                          << static_cast<unsigned>(system.state(0).b) << '\t' << static_cast<unsigned>(system.state(0).ram_address) << '\t'
                          << c1.cycles << '\t' << c1.retired << '\t' << c1.memory_operations << '\t'
                          << c1.memory_service_cycles << '\t' << c1.arbitration_wait_cycles << '\t'
                          << c1.program_memory_wait_cycles << '\t' << static_cast<unsigned>(system.state(1).a) << '\t'
                          << static_cast<unsigned>(system.state(1).b) << '\t' << static_cast<unsigned>(system.state(1).ram_address) << '\n';
            }
            return 0;
        }

        if (command == "run-multicpu") {
            if (argc < 6) { usage(); return 2; }
            const int raw = std::stoi(argv[3]);
            if (raw < 1 || raw > 4) throw std::runtime_error("multicpu stage must be 1..4");
            const int max_cycles = argc >= 7 ? std::stoi(argv[6]) : 1000000;
            if (max_cycles <= 0) throw std::runtime_error("max-cycles must be positive");
            dls::MulticpuExecution system(static_cast<dls::MulticpuStage>(raw),
                                          {load_program(argv[4]),load_program(argv[5])});
            while(!system.halted() && system.metrics().system_cycles<static_cast<std::uint64_t>(max_cycles)) system.cycle();
            const auto total=system.metrics();
            std::cout << dls::multicpu_stage_name(system.stage()) << '\n'
                      << "halted=" << (system.halted()?"yes":"no")
                      << " cycles=" << total.system_cycles
                      << " contention=" << total.contention_cycles
                      << " parallel-service=" << total.parallel_memory_service_cycles << '\n';
            for(std::size_t core=0;core<dls::MulticpuExecution::core_count;++core) {
                const auto metrics=system.core_metrics(core);
                const auto& state=system.state(core);
                std::cout << "core" << core
                          << " halted=" << (state.halted?"yes":"no")
                          << " cycles=" << metrics.cycles
                          << " retired=" << metrics.retired
                          << " mem=" << metrics.memory_operations
                          << " service=" << metrics.memory_service_cycles
                          << " arb-wait=" << metrics.arbitration_wait_cycles
                          << " rom-wait=" << metrics.program_memory_wait_cycles
                          << " pc=" << static_cast<unsigned>(state.pc)
                          << " a=" << static_cast<unsigned>(state.a)
                          << " b=" << static_cast<unsigned>(state.b)
                          << " mar=" << static_cast<unsigned>(state.ram_address) << '\n';
            }
            return system.halted()?0:3;
        }

        if (command == "bench-program") {
            if (argc < 4) { usage(); return 2; }
            const int max_cycles = argc >= 5 ? std::stoi(argv[4]) : 1000000;
            if (max_cycles <= 0) throw std::runtime_error("max-cycles must be positive");
            std::ifstream input{argv[3]};
            if (!input) throw std::runtime_error("cannot open assembly source: " + std::string(argv[3]));
            std::ostringstream source; source << input.rdbuf();
            const auto image=dls::assemble_program(source.str());
            std::cout << "stage\thalted\tcycles\tretired\tcpi\tstalls\tfwd\tpred\tmiss\tuops\tooo\tlsq_fwd\tram_wait\trom_wait\trom_reads\tic_hit\tic_miss\tic_fill\ta\tb\tmar\n";
            for(int raw=1;raw<=16;++raw) {
                dls::CpuExecution cpu(static_cast<dls::ArchitectureKind>(raw),image);
                while(!cpu.halted() && cpu.cycles()<static_cast<std::uint64_t>(max_cycles)) cpu.cycle();
                const double cpi=cpu.retired()?static_cast<double>(cpu.cycles())/static_cast<double>(cpu.retired()):0.0;
                std::cout << raw << '\t' << (cpu.halted()?1:0) << '\t' << cpu.cycles() << '\t' << cpu.retired() << '\t'
                          << std::fixed << std::setprecision(3) << cpi << '\t' << cpu.stalls() << '\t' << cpu.forwarded_operands() << '\t'
                          << cpu.branch_predictions() << '\t' << cpu.branch_mispredictions() << '\t' << cpu.issued_uops() << '\t'
                          << cpu.out_of_order_issues() << '\t' << cpu.load_store_forwards() << '\t' << cpu.memory_wait_cycles() << '\t'
                          << cpu.instruction_memory_wait_cycles() << '\t' << cpu.program_memory_reads() << '\t'
                          << cpu.instruction_cache_hits() << '\t' << cpu.instruction_cache_misses() << '\t' << cpu.instruction_cache_line_fills() << '\t'
                          << static_cast<unsigned>(cpu.state().a) << '\t' << static_cast<unsigned>(cpu.state().b) << '\t'
                          << static_cast<unsigned>(cpu.state().ram_address) << '\n';
            }
            return 0;
        }

        if (command == "run-program") {
            if (argc < 5) { usage(); return 2; }
            const int raw = std::stoi(argv[3]);
            if (raw < 1 || raw > 16) throw std::runtime_error("architecture must be 1..16");
            const int max_cycles = argc >= 6 ? std::stoi(argv[5]) : 1000000;
            if (max_cycles <= 0) throw std::runtime_error("max-cycles must be positive");
            std::ifstream input{argv[4]};
            if (!input) throw std::runtime_error("cannot open assembly source: " + std::string(argv[4]));
            std::ostringstream source; source << input.rdbuf();
            auto image=dls::assemble_program(source.str());
            dls::CpuExecution cpu(static_cast<dls::ArchitectureKind>(raw),std::move(image));
            while(!cpu.halted() && cpu.cycles()<static_cast<std::uint64_t>(max_cycles)) cpu.cycle();
            const double cpi=cpu.retired()?static_cast<double>(cpu.cycles())/static_cast<double>(cpu.retired()):0.0;
            std::cout << dls::architecture_name(cpu.architecture()) << '\n'
                      << "halted=" << (cpu.halted()?"yes":"no")
                      << " cycles=" << cpu.cycles() << " retired=" << cpu.retired()
                      << " cpi=" << std::fixed << std::setprecision(3) << cpi << '\n'
                      << "stalls=" << cpu.stalls()
                      << " fwd=" << cpu.forwarded_operands()
                      << " pred=" << cpu.branch_predictions()
                      << " miss=" << cpu.branch_mispredictions()
                      << " uops=" << cpu.issued_uops()
                      << " ooo=" << cpu.out_of_order_issues()
                      << " lsq-fwd=" << cpu.load_store_forwards()
                      << " ram-wait=" << cpu.memory_wait_cycles()
                      << " rom-wait=" << cpu.instruction_memory_wait_cycles()
                      << " rom-reads=" << cpu.program_memory_reads()
                      << " ic-hit=" << cpu.instruction_cache_hits()
                      << " ic-miss=" << cpu.instruction_cache_misses() << '\n'
                      << "pc=" << static_cast<unsigned>(cpu.state().pc)
                      << " a=" << static_cast<unsigned>(cpu.state().a)
                      << " b=" << static_cast<unsigned>(cpu.state().b)
                      << " mar=" << static_cast<unsigned>(cpu.state().ram_address) << '\n';
            return cpu.halted()?0:3;
        }

        if (command == "run-arch") {
            if (argc < 4) { usage(); return 2; }
            const int raw = std::stoi(argv[3]);
            if (raw < 1 || raw > 16) throw std::runtime_error("architecture must be 1..16");
            const int cycles = argc >= 5 ? std::stoi(argv[4]) : 32;
            if (cycles < 0) throw std::runtime_error("cycles must be non-negative");
            auto image = dls::default_demo_program();
            const auto source_path = project.directory() / "program.asm";
            if (std::ifstream input{source_path}) {
                std::ostringstream source;
                source << input.rdbuf();
                image = dls::assemble_program(source.str());
            }
            dls::CpuExecution cpu(static_cast<dls::ArchitectureKind>(raw), std::move(image));
            for (int i = 0; i < cycles; ++i) cpu.cycle();
            std::cout << dls::architecture_name(cpu.architecture()) << '\n'
                      << "cycles=" << cpu.cycles() << " retired=" << cpu.retired()
                      << " pc=" << static_cast<unsigned>(cpu.state().pc)
                      << " a=" << static_cast<unsigned>(cpu.state().a)
                      << " b=" << static_cast<unsigned>(cpu.state().b)
                      << " mar=" << static_cast<unsigned>(cpu.state().ram_address) << '\n';
            for (const auto& line : cpu.debug().lines) std::cout << "  " << line << '\n';
            return 0;
        }

        if (argc < 4) { usage(); return 2; }
        const auto* chip = project.chips().find(argv[3]);
        if (!chip) throw std::runtime_error("unknown custom chip: " + std::string(argv[3]));

        if (command == "dump") {
            std::cout << chip->name << "\n"
                      << "  size: " << chip->size.x << " x " << chip->size.y << '\n'
                      << "  inputs:\n";
            for (const auto& p : chip->input_pins) print_pin("IN ", p);
            std::cout << "  outputs:\n";
            for (const auto& p : chip->output_pins) print_pin("OUT", p);
            std::cout << "  hierarchy depth: " << project.hierarchy_depth(chip->name) << '\n';
            std::cout << "  subchips: " << chip->subchips.size() << '\n';
            for (const auto& s : chip->subchips) std::cout << "    " << s.id << "  " << s.name << '\n';
            std::cout << "  wires: " << chip->wires.size() << '\n';
            return 0;
        }

        if (command == "simulate") {
            const int steps = argc >= 5 ? std::stoi(argv[4]) : 1;
            if (steps < 0) throw std::runtime_error("steps must be non-negative");
            dls::Simulator sim(project.chips(), *chip);
            sim.step(steps);
            std::cout << "frame " << sim.frame() << '\n';
            const auto print_signal = [](std::string_view prefix, std::string_view name, const dls::SignalValue& signal) {
                std::cout << prefix << name << " = " << signal.bit_string();
                if (const auto value = signal.as_unsigned()) {
                    std::cout << " (0x" << std::hex << *value << std::dec << ')';
                }
                std::cout << '\n';
            };
            for (const auto& p : chip->input_pins) print_signal("IN  ", p.name, sim.root_input(p.id));
            for (const auto& p : chip->output_pins) print_signal("OUT ", p.name, sim.root_output(p.id));
            const auto diagnostics = sim.diagnostics();
            std::cout << "settle " << (diagnostics.converged ? "converged" : "UNSTABLE")
                      << " in <= " << diagnostics.delta_cycles << " delta cycle(s)\n";
            return 0;
        }

        usage();
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
