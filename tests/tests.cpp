#include "dls/json.hpp"
#include "dls/logic.hpp"
#include "dls/netlist.hpp"
#include "dls/project.hpp"
#include "dls/simulator.hpp"
#include "dls/execution.hpp"

#include <array>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>

namespace {
int failures{};

void check(bool value, std::string_view message) {
    if (!value) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

dls::PinDescription pin(std::string name, int id, dls::PinDirection direction, int bits = 1) {
    dls::PinDescription result;
    result.name = std::move(name);
    result.id = id;
    result.bit_count = bits;
    result.direction = direction;
    return result;
}

dls::WireDescription wire(dls::PinAddress source, dls::PinAddress target) {
    dls::WireDescription result;
    result.source = source;
    result.target = target;
    return result;
}

dls::ChipDescription make_and() {
    dls::ChipDescription chip;
    chip.name = "AND_TEST";
    chip.input_pins = {
        pin("A", 10, dls::PinDirection::Input),
        pin("B", 11, dls::PinDirection::Input),
    };
    chip.output_pins = {pin("Y", 12, dls::PinDirection::Output)};
    chip.subchips = {
        {.name="NAND", .id=100},
        {.name="NAND", .id=101},
    };
    chip.wires = {
        wire({0,10},{0,100}), wire({0,11},{1,100}),
        wire({2,100},{0,101}), wire({2,100},{1,101}),
        wire({2,101},{0,12}),
    };
    return chip;
}

dls::ChipDescription make_contention() {
    dls::ChipDescription chip;
    chip.name = "CONTENTION_TEST";
    chip.input_pins = {
        pin("A", 10, dls::PinDirection::Input),
        pin("B", 11, dls::PinDirection::Input),
    };
    chip.output_pins = {pin("Y", 12, dls::PinDirection::Output)};
    chip.wires = {wire({0,10},{0,12}), wire({0,11},{0,12})};
    return chip;
}

dls::ChipDescription make_tristate() {
    dls::ChipDescription chip;
    chip.name = "TRISTATE_TEST";
    chip.input_pins = {
        pin("D", 10, dls::PinDirection::Input),
        pin("EN", 11, dls::PinDirection::Input),
    };
    chip.output_pins = {pin("Y", 12, dls::PinDirection::Output)};
    chip.subchips = {{.name="3-STATE BUFFER", .id=100}};
    chip.wires = {
        wire({0,10},{0,100}), wire({0,11},{1,100}), wire({2,100},{0,12}),
    };
    return chip;
}

void json_test() {
    auto rejects=[](auto&& fn) {
        try { fn(); return false; }
        catch (const std::exception&) { return true; }
    };

    auto json = dls::Json::parse(R"({"a":[1,true,null,"x"],"b":{"x":-2.5}})");
    check(json.at("a").as_array().size() == 4, "json array size");
    check(json.at("b").at("x").as_number() == -2.5, "json nested number");
    auto round_trip = dls::Json::parse(json.dump());
    check(round_trip.at("a").as_array()[3].as_string() == "x", "json round trip");

    const auto emoji=dls::Json::parse(R"("\uD83D\uDE00")").as_string();
    check(emoji == std::string("\xF0\x9F\x98\x80",4), "json combines UTF-16 surrogate pairs into one UTF-8 scalar");
    check(rejects([] { (void)dls::Json::parse(R"("\uD83D")"); }), "json rejects isolated high surrogate");
    check(rejects([] { (void)dls::Json::parse(R"("\uDE00")"); }), "json rejects isolated low surrogate");
    check(rejects([] { (void)dls::Json::parse("1e10000"); }), "json rejects non-finite parsed numbers");
    check(rejects([] { (void)dls::Json{std::numeric_limits<double>::infinity()}.dump(); }), "json refuses to serialize infinity");
    check(rejects([] { (void)dls::Json{1.5}.as_int(); }), "json integer conversion rejects fractional values");
    check(rejects([] { (void)dls::Json{9223372036854775808.0}.as_i64(); }), "json int64 conversion rejects 2^63 boundary");
}

void logic_algebra_test() {
    using dls::LogicLevel;
    constexpr std::array levels{
        LogicLevel::Disconnected,
        LogicLevel::Low,
        LogicLevel::High,
        LogicLevel::Contention,
    };

    // The four observable states are also the complete electrical algebra:
    // D is the identity, 0/1 are active drives, and 0 joined with 1 is contention.
    for (const auto a : levels) {
        const auto sa=dls::SignalValue::from_bit(a);
        check(dls::resolve(dls::SignalValue::disconnected(1), sa) == sa,
              "disconnected is resolution identity");
        check(dls::resolve(sa, sa) == sa, "driver-summary resolution is idempotent");
        for (const auto b : levels) {
            const auto sb=dls::SignalValue::from_bit(b);
            check(dls::resolve(sa, sb) == dls::resolve(sb, sa), "driver-summary resolution is commutative");
            for (const auto c : levels) {
                const auto sc=dls::SignalValue::from_bit(c);
                check(dls::resolve(dls::resolve(sa, sb), sc) == dls::resolve(sa, dls::resolve(sb, sc)),
                      "driver-summary resolution is associative");
            }
        }
    }

    check(dls::resolve(dls::SignalValue::from_bit(LogicLevel::Low),
                       dls::SignalValue::from_bit(LogicLevel::High))[0] == LogicLevel::Contention,
          "conflicting active drives resolve to contention");
    check(~LogicLevel::Low == LogicLevel::High, "~ is logic NOT");
    check(~LogicLevel::Disconnected == LogicLevel::Disconnected, "NOT preserves disconnected");
    check(~LogicLevel::Contention == LogicLevel::Contention, "NOT preserves contention");
    check((LogicLevel::Low & LogicLevel::Contention) == LogicLevel::Low,
          "AND controlling zero collapses contention");
    check((LogicLevel::High & LogicLevel::Contention) == LogicLevel::Contention,
          "AND propagates contention without a controlling zero");
    check((LogicLevel::High | LogicLevel::Contention) == LogicLevel::High,
          "OR controlling one collapses contention");
    check((LogicLevel::Low | LogicLevel::Contention) == LogicLevel::Contention,
          "OR propagates contention without a controlling one");
    check((LogicLevel::Low | LogicLevel::Disconnected) == LogicLevel::Disconnected,
          "disconnected Boolean input stays disconnected");
    check((LogicLevel::High ^ LogicLevel::Low) == LogicLevel::High, "XOR handles binary inputs");
    check((LogicLevel::High ^ LogicLevel::Disconnected) == LogicLevel::Disconnected,
          "XOR preserves a disconnected input");

    const auto bus = dls::SignalValue::from_unsigned(0b1010, 4)
        .with_bit(1, LogicLevel::Disconnected)
        .with_bit(2, LogicLevel::Contention);
    check(bus.bit_string() == "1!D0", "four-state bus indexing and formatting");
    check(!bus.as_unsigned().has_value(), "non-binary bus has no numeric value");

    const auto lhs = dls::SignalValue::from_unsigned(0b1010, 4);
    const auto rhs = dls::SignalValue::from_unsigned(0b1100, 4);
    check((lhs & rhs).bit_string() == "1000", "SignalValue & is componentwise AND");
    check((lhs | rhs).bit_string() == "1110", "SignalValue | is componentwise OR");
    check((lhs ^ rhs).bit_string() == "0110", "SignalValue ^ is componentwise XOR");
    check((~lhs).bit_string() == "0101", "SignalValue ~ is componentwise NOT");

    const auto drive0 = dls::SignalValue::from_unsigned(0b00, 2);
    const auto drive1 = dls::SignalValue::from_unsigned(0b01, 2);
    const auto resolved = dls::resolve(drive0, drive1);
    check(resolved[0] == LogicLevel::Contention && resolved[1] == LogicLevel::Low,
          "bus resolution records contention independently from logical OR");
}

void netlist_test() {
    dls::ChipLibrary library;
    auto chip = make_contention();
    library.add(chip);
    const auto* description = library.find("CONTENTION_TEST");
    check(description != nullptr, "contention chip inserted");
    if (!description) return;

    const auto netlist = dls::Netlist::compile(library, *description);
    check(netlist.nets().size() == 1, "connected wires compile into one net");
    check(netlist.nets()[0].driver_count() == 2, "net records two drivers");
    check(netlist.nets()[0].sink_count() == 1, "net records one sink");
    check(netlist.net_for({0, 10}) == netlist.net_for({0, 12}), "endpoints map to same net");
}


void validation_contract_test() {
    dls::ChipLibrary library;
    auto chip=make_contention();
    chip.wires[0].connected_wire_index=99;
    bool bad_branch_rejected{};
    try { (void)dls::Netlist::compile(library,chip); }
    catch (const std::runtime_error& error) { bad_branch_rejected=std::string_view{error.what()}.contains("ConnectedWireIndex"); }
    check(bad_branch_rejected, "netlist rejects out-of-range branch-wire references");

    const auto root=std::filesystem::temp_directory_path()/"dls-cpp-validation-contract-test";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root/"Chips");
    dls::ProjectDescription pd;
    pd.project_name="invalid-contract";
    pd.custom_chip_names={"BAD"};
    dls::project_to_json(pd).save(root/"ProjectDescription.json");
    dls::ChipDescription bad;
    bad.name="BAD";
    bad.size={4.0F,3.0F};
    bad.input_pins={pin("IN",42,dls::PinDirection::Input)};
    bad.output_pins={pin("OUT",43,dls::PinDirection::Output)};
    bad.subchips={{.name="NAND",.id=42}}; // collides with root pin ID
    auto w=wire({42,0},{43,0});
    w.points={{-1.0F,0.0F},{1.0F,0.0F}};
    bad.wires.push_back(w);
    dls::chip_to_json(bad).save(root/"Chips"/"BAD.json");
    const auto project=dls::Project::load(root);
    const auto issues=project.validate();
    bool collision_found{};
    for (const auto& issue:issues) collision_found = collision_found || issue.message.contains("collides with a root pin ID");
    check(collision_found,"project validation rejects ambiguous root/subchip IDs");
    std::filesystem::remove_all(root);
}

void simulator_test() {
    dls::ChipLibrary library;
    library.add(make_and());
    library.add(make_contention());
    library.add(make_tristate());

    const auto* and_chip = library.find("AND_TEST");
    check(and_chip != nullptr, "and chip inserted");
    if (and_chip) {
        dls::Simulator simulator(library, *and_chip);
        for (int a = 0; a < 2; ++a) for (int b = 0; b < 2; ++b) {
            simulator.reset();
            simulator.set_root_input(10, dls::SignalValue::from_unsigned(static_cast<std::uint16_t>(a), 1));
            simulator.set_root_input(11, dls::SignalValue::from_unsigned(static_cast<std::uint16_t>(b), 1));
            simulator.step();
            const auto y = simulator.root_output(12)[0];
            check(y == ((a & b) ? dls::LogicLevel::High : dls::LogicLevel::Low),
                  "NAND-built AND truth table");
        }
    }

    const auto* contention = library.find("CONTENTION_TEST");
    if (contention) {
        dls::Simulator simulator(library, *contention);
        simulator.set_root_input(10, dls::SignalValue::low(1));
        simulator.set_root_input(11, dls::SignalValue::from_unsigned(1, 1));
        check(simulator.root_output(12)[0] == dls::LogicLevel::Contention,
              "0 and 1 active drivers resolve to contention");
        check(simulator.observed_drive({0, 10}).has_value(), "driver observation is separate from net signal");
        check(simulator.observed_drive({0, 12}) == std::nullopt, "sink has no drive value");
    }

    const auto* tristate = library.find("TRISTATE_TEST");
    if (tristate) {
        dls::Simulator simulator(library, *tristate);
        simulator.set_root_input(10, dls::SignalValue::from_unsigned(1, 1));
        simulator.set_root_input(11, dls::SignalValue::low(1));
        check(simulator.root_output(12)[0] == dls::LogicLevel::Disconnected,
              "disabled tri-state produces Z");
        simulator.set_root_input(11, dls::SignalValue::from_unsigned(1, 1));
        check(simulator.root_output(12)[0] == dls::LogicLevel::High,
              "enabled tri-state drives data");
    }

    const auto capacitor=dls::builtin_description("CAPACITOR");
    check(capacitor.has_value(), "capacitor storage primitive is available");
    if(capacitor) {
        dls::Simulator simulator(library,*capacitor);
        simulator.set_root_input(0,dls::SignalValue::from_unsigned(1,1));
        simulator.set_root_input(1,dls::SignalValue::from_unsigned(1,1));
        simulator.step();   // charge is committed after settling
        simulator.set_root_input(1,dls::SignalValue::low(1));
        simulator.set_root_input(0,dls::SignalValue::low(1));
        check(simulator.root_output(2)[0]==dls::LogicLevel::High,
              "capacitor retains its charged bit when STORE is removed");
        simulator.set_root_input(1,dls::SignalValue::from_unsigned(1,1));
        simulator.step();
        simulator.set_root_input(1,dls::SignalValue::low(1));
        check(simulator.root_output(2)[0]==dls::LogicLevel::Low,
              "capacitor can be discharged and retain zero");
    }

    // The saved teaching RAM must not merely contain capacitor-shaped blocks: it
    // must actually preserve independent word state through the hierarchical
    // electrical simulator.  Write 0b1010 to word 2, inspect untouched word 1,
    // then return to word 2 and observe the retained charge.
    const auto cap_project=dls::Project::load(DLS_TEST_PROJECT_DIR);
    const auto* cap_ram=cap_project.chips().find("E-RAM4X4");
    check(cap_ram!=nullptr,"capacitor RAM hierarchy is present in the project");
    if(cap_ram) {
        dls::Simulator ram(cap_project.chips(),*cap_ram);
        const auto bit=[](unsigned v){ return dls::SignalValue::from_unsigned(static_cast<std::uint16_t>(v),1); };
        const auto word=[](unsigned v){ return dls::SignalValue::from_unsigned(static_cast<std::uint16_t>(v),4); };

        ram.set_root_input(100001210,word(0b1010));
        ram.set_root_input(100001211,bit(0));  // A0
        ram.set_root_input(100001212,bit(1));  // A1: word 2
        ram.set_root_input(100001213,bit(1));  // WE
        ram.set_root_input(100001214,bit(1));  // CLK
        ram.step();
        ram.set_root_input(100001213,bit(0));
        ram.set_root_input(100001214,bit(0));
        ram.step();
        check(ram.root_output(100001215).as_unsigned()==std::optional<std::uint16_t>{0b1010},
              "capacitor RAM reads the charged word");

        ram.set_root_input(100001211,bit(1));
        ram.set_root_input(100001212,bit(0));  // word 1
        ram.step();
        check(ram.root_output(100001215).as_unsigned()==std::optional<std::uint16_t>{0},
              "untouched capacitor RAM word remains independently discharged");

        ram.set_root_input(100001211,bit(0));
        ram.set_root_input(100001212,bit(1));  // word 2 again
        ram.step();
        check(ram.root_output(100001215).as_unsigned()==std::optional<std::uint16_t>{0b1010},
              "capacitor RAM retains a word while another address is selected");
    }

    // Program ROM is no longer a decoder/constant pseudo-ROM.  Its word types
    // contain only ideal CAPACITOR storage plus a bus join, and the top-level
    // selector must reproduce the old teaching ROM byte-for-byte.
    const auto* cap_rom=cap_project.chips().find("E-CAP-PROGRAM-ROM");
    check(cap_rom!=nullptr,"capacitor program ROM hierarchy is present in the project");
    check(cap_project.chips().find("E-DEMO-ROM")==nullptr,"old combinational pseudo-ROM is removed");
    for(const auto value : std::array<unsigned,4>{0x00,0x11,0x21,0x31}) {
        const auto name="E-CAPROMWORD8-" + [] (unsigned v) {
            constexpr char hex[]="0123456789ABCDEF";
            std::string out(2,'0'); out[0]=hex[(v>>4)&15U]; out[1]=hex[v&15U]; return out;
        }(value);
        const auto* word_chip=cap_project.chips().find(name);
        check(word_chip!=nullptr,"capacitor program word type exists");
        if(word_chip) {
            int capacitors=0;
            for(const auto& child:word_chip->subchips) if(child.name=="CAPACITOR") ++capacitors;
            check(capacitors==8,"each 8-bit program word is physically eight capacitor primitives");
        }
    }
    if(cap_rom) {
        dls::Simulator rom(cap_project.chips(),*cap_rom);
        constexpr std::array<std::uint16_t,16> expected{0x11,0x21,0x21,0x21,0x31,0,0,0,0,0,0,0,0,0,0,0};
        for(unsigned address=0;address<16;++address) {
            rom.set_root_input(100000243,dls::SignalValue::from_unsigned(static_cast<std::uint16_t>(address),4));
            rom.step(8);
            check(rom.root_output(100000244).as_unsigned()==std::optional<std::uint16_t>{expected[address]},
                  "capacitor program ROM preserves the old teaching truth table");
        }
    }

    int boards_with_cap_rom=0;
    for(const auto& name:cap_project.chips().names()) if(name.starts_with("BOARD-")) {
        const auto* board=cap_project.chips().find(name);
        int rom_count=0; int cpu_id=-1; int rom_id=-1;
        for(const auto& child:board->subchips) {
            if(child.raw.is_object() && child.raw.contains("SemanticID") && child.raw.at("SemanticID").is_string()) {
                const auto role=child.raw.at("SemanticID").as_string();
                if(role=="memory.program_rom") { ++rom_count; rom_id=child.id; check(child.name=="E-CAP-PROGRAM-ROM","every board uses capacitor program ROM"); }
                if(role=="cpu.core") cpu_id=child.id;
            }
        }
        if(rom_count==1) ++boards_with_cap_rom;
        int cross=0;
        for(const auto& w:board->wires) {
            const auto a=w.source.pin_owner_id, b=w.target.pin_owner_id;
            if((a==cpu_id && b==rom_id)||(a==rom_id && b==cpu_id)) ++cross;
        }
        check(rom_count==1,"every board has exactly one program ROM");
        check(cross==2,"every board physically connects CPU address and instruction paths to program ROM");
    }
    check(boards_with_cap_rom==15,"all fifteen boards use the same capacitor program ROM");

    // Data RAM is equally persistent and external.  The top-level chip is not a
    // hidden DevRam primitive: its reusable hierarchy expands to exactly
    // 256 bytes * 8 capacitor cells = 2048 storage capacitors.
    const auto* cap_data_ram=cap_project.chips().find("E-CAP-DATA-RAM256X8");
    const auto* cap_row=cap_project.chips().find("E-CAPROW16X8");
    const auto* cap_byte=cap_project.chips().find("E-CAPBYTE8");
    const auto* cap_word=cap_project.chips().find("E-CAPWORD4");
    const auto* cap_cell=cap_project.chips().find("E-CAPCELL1");
    check(cap_data_ram && cap_row && cap_byte && cap_word && cap_cell,
          "external capacitor data-RAM hierarchy is present");
    if(cap_data_ram && cap_row && cap_byte && cap_word && cap_cell) {
        auto count_named=[](const dls::ChipDescription& chip,std::string_view name) {
            int count=0; for(const auto& child:chip.subchips) if(child.name==name) ++count; return count;
        };
        check(count_named(*cap_data_ram,"E-CAPROW16X8")==16,"256-byte RAM has sixteen 16-byte rows");
        check(count_named(*cap_row,"E-CAPBYTE8")==16,"each data-RAM row has sixteen bytes");
        check(count_named(*cap_byte,"E-CAPWORD4")==2,"each data byte contains two four-bit capacitor words");
        check(count_named(*cap_word,"E-CAPCELL1")==4,"each four-bit word contains four capacitor cells");
        check(count_named(*cap_cell,"CAPACITOR")==1,"each one-bit cell contains one primitive capacitor");
        constexpr int expanded_capacitors=16*16*2*4;
        check(expanded_capacitors==2048,"256x8 hierarchy expands to exactly 2048 storage capacitors");

        // Exercise the saved hierarchy itself, not only the specialised CPU-side
        // storage model.  A byte written through the top-level data-RAM pins must
        // survive address changes and an untouched neighbour must remain zero.
        dls::Simulator ram(cap_project.chips(),*cap_data_ram);
        const auto bit=[](unsigned v) { return dls::SignalValue::from_unsigned(v,1); };
        const auto byte=[](unsigned v) { return dls::SignalValue::from_unsigned(v,8); };
        ram.set_root_input(213020001,byte(0x23));
        ram.set_root_input(213020002,byte(0xA5));
        ram.set_root_input(213020003,bit(1));
        ram.set_root_input(213020004,bit(1));
        ram.step();
        ram.set_root_input(213020003,bit(0));
        ram.set_root_input(213020004,bit(0));
        ram.step();
        check(ram.root_output(213020005).as_unsigned()==std::optional<std::uint16_t>{0xA5},
              "full 256x8 capacitor hierarchy stores and reads a written byte");
        ram.set_root_input(213020001,byte(0x22));
        ram.step();
        check(ram.root_output(213020005).as_unsigned()==std::optional<std::uint16_t>{0},
              "an unwritten neighbouring capacitor-RAM byte remains zero");
        ram.set_root_input(213020001,byte(0x23));
        ram.step();
        check(ram.root_output(213020005).as_unsigned()==std::optional<std::uint16_t>{0xA5},
              "full capacitor-RAM hierarchy retains a byte across address changes");
    }

    int boards_with_cap_ram=0;
    for(const auto& name:cap_project.chips().names()) if(name.starts_with("BOARD-")) {
        const auto* board=cap_project.chips().find(name);
        int ram_count=0; int cpu_id=-1; int ram_id=-1;
        for(const auto& child:board->subchips) {
            if(child.raw.is_object() && child.raw.contains("SemanticID") && child.raw.at("SemanticID").is_string()) {
                const auto role=child.raw.at("SemanticID").as_string();
                if(role=="memory.data_ram") { ++ram_count; ram_id=child.id; check(child.name=="E-CAP-DATA-RAM256X8","every board uses external capacitor data RAM"); }
                if(role=="cpu.core") cpu_id=child.id;
            }
        }
        if(ram_count==1) ++boards_with_cap_ram;
        int cpu_ram_cross=0;
        for(const auto& w:board->wires) {
            const auto a=w.source.pin_owner_id, b=w.target.pin_owner_id;
            if((a==cpu_id && b==ram_id)||(a==ram_id && b==cpu_id)) ++cpu_ram_cross;
        }
        check(ram_count==1,"every board has exactly one external data RAM");
        check(cpu_ram_cross==4,"every board connects RAM address, write data, write-enable, and read-data paths");
    }
    check(boards_with_cap_ram==15,"all fifteen boards use the same external capacitor data RAM");
}


void hierarchy_depth_test() {
    const auto root = std::filesystem::temp_directory_path() / "dls-cpp-hierarchy-cycle-test";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "Chips");

    dls::ProjectDescription description;
    description.project_name = "hierarchy-cycle";
    dls::project_to_json(description).save(root / "ProjectDescription.json");

    dls::ChipDescription a;
    a.name = "A";
    a.subchips.push_back({.name="B", .id=1});
    dls::ChipDescription b;
    b.name = "B";
    b.subchips.push_back({.name="A", .id=2});
    dls::chip_to_json(a).save(root / "Chips" / "A.json");
    dls::chip_to_json(b).save(root / "Chips" / "B.json");

    bool rejected{};
    try {
        (void)dls::Project::load(root);
    } catch (const std::runtime_error& error) {
        rejected = std::string_view{error.what()}.contains("no finite depth");
    }
    check(rejected, "recursive custom-chip hierarchy is rejected during project load");
    std::filesystem::remove_all(root);
}


} // namespace

int main() {
    json_test();
    logic_algebra_test();
    netlist_test();
    validation_contract_test();
    simulator_test();
    hierarchy_depth_test();
    if (failures) { std::cerr << failures << " failure(s)\n"; return 1; }
    std::cout << "all tests passed\n";
}
