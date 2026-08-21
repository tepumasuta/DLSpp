#include "dls/json.hpp"
#include "dls/yaml.hpp"
#include "dls/storage.hpp"
#include "dls/logic.hpp"
#include "dls/netlist.hpp"
#include "dls/project.hpp"
#include "dls/simulator.hpp"
#include "dls/execution.hpp"
#include "dls/instruction_memory.hpp"
#include "dls/multicpu_execution.hpp"

#include <array>
#include <filesystem>
#include <fstream>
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

void yaml_test() {
    const auto yaml = dls::parse_yaml(R"(format: dls-test
version: 1
name: 'CPU Evolution'
ambiguous: ['True', 'yes', 'on', 'null']
point: [-7, 1.25]
flags:
  enabled: true
  empty: null
items:
  - id: 42
    name: first
    tags: [a, 'b c']
  - id: 69
    name: 'hash # stays'
# ignored comment
)");
    check(yaml.at("format").as_string() == "dls-test", "yaml parses plain scalar");
    check(yaml.at("version").as_int() == 1, "yaml parses integer");
    check(yaml.at("point").as_array()[0].as_int() == -7, "yaml parses flow sequence");
    check(yaml.at("flags").at("enabled").as_bool(), "yaml parses nested mapping");
    check(yaml.at("items").as_array()[1].at("name").as_string() == "hash # stays", "yaml keeps quoted hash");

    const auto emitted = dls::dump_yaml(yaml);
    const auto round_trip = dls::parse_yaml(emitted);
    check(round_trip.at("name").as_string() == "CPU Evolution", "yaml round trip keeps quoted string");
    check(round_trip.at("ambiguous").as_array()[0].as_string() == "True" &&
          round_trip.at("ambiguous").as_array()[1].as_string() == "yes" &&
          round_trip.at("ambiguous").as_array()[2].as_string() == "on" &&
          round_trip.at("ambiguous").as_array()[3].as_string() == "null",
          "yaml emitter quotes boolean/null-like strings");
    check(round_trip.at("items").as_array()[0].at("tags").as_array()[1].as_string() == "b c", "yaml round trip keeps nested arrays");
}

void storage_test() {
    dls::ProjectDescription project;
    project.project_name = "YAML storage";
    project.dls_version_last_saved = "2.1.5";
    project.custom_chip_names = {"TEST"};
    project.sim_paused = true;
    project.raw = dls::Json::object{{"CustomProjectField", 1337}};

    auto project_storage = dls::project_to_storage(project);
    check(project_storage.at("format").as_string() == "dls-project", "project storage has explicit format tag");
    check(project_storage.at("version").as_int() == 1, "project storage has explicit version");
    check(project_storage.at("extensions").at("CustomProjectField").as_int() == 1337,
          "project storage preserves current extension fields");
    const auto project_round_trip = dls::project_from_storage(dls::parse_yaml(dls::dump_yaml(project_storage)));
    check(dls::dump_yaml(dls::project_to_storage(project_round_trip)) == dls::dump_yaml(project_storage),
          "project storage round trip preserves the canonical storage model");

    dls::ChipDescription chip;
    chip.name = "TEST";
    chip.short_name = "T";
    chip.description = "storage test";
    chip.size = {4.2F, 6.9F};
    chip.colour = {0.34F, 0.35F, 0.42F, 1.0F};
    auto in = pin("IN", 42, dls::PinDirection::Input, 8);
    in.position = {-2.0F, 0.0F};
    in.colour = 4;
    chip.input_pins.push_back(in);
    auto out = pin("OUT", 69, dls::PinDirection::Output, 8);
    out.position = {2.0F, 0.0F};
    chip.output_pins.push_back(out);
    dls::SubChipDescription component;
    component.name = "E-ADD8";
    component.id = 666;
    component.label = "ALU";
    component.group = "EXECUTE";
    component.position = {0.0F, 0.0F};
    component.semantic_id = "execute.alu";
    component.implementation_id = "E-ADD8:v1";
    component.raw = dls::Json::object{{"CustomInstanceField", 35}};
    chip.subchips.push_back(component);
    auto connection = wire({42, 0}, {666, 0});
    connection.points = {{-2.0F, 0.0F}, {-1.0F, 0.0F}, {0.0F, 0.0F}};
    chip.wires.push_back(connection);
    chip.layout_model = "stable-functional-slots-v8";
    chip.raw = dls::Json::object{{"CustomChipField", 34}};

    const auto chip_storage = dls::chip_to_storage(chip);
    check(chip_storage.contains("components") && !chip_storage.contains("SubChips"),
          "chip storage uses the new component schema rather than legacy JSON field names");
    const auto& stored_component = chip_storage.at("components").as_array().front();
    check(stored_component.at("semantic").as_string() == "execute.alu", "semantic role has a first-class storage field");
    check(stored_component.at("implementation").as_string() == "E-ADD8:v1", "implementation identity has a first-class storage field");
    check(stored_component.at("extensions").at("CustomInstanceField").as_int() == 35,
          "component storage preserves unknown fields under extensions");
    const auto chip_round_trip = dls::chip_from_storage(dls::parse_yaml(dls::dump_yaml(chip_storage)));
    check(dls::dump_yaml(dls::chip_to_storage(chip_round_trip)) == dls::dump_yaml(chip_storage),
          "chip storage round trip preserves the canonical storage model");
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
    std::filesystem::create_directories(root/"chips");
    dls::ProjectDescription pd;
    pd.project_name="invalid-contract";
    pd.custom_chip_names={"BAD"};
    dls::save_yaml(dls::project_to_storage(pd),root/"project.yaml");
    dls::ChipDescription bad;
    bad.name="BAD";
    bad.size={4.0F,3.0F};
    bad.input_pins={pin("IN",42,dls::PinDirection::Input)};
    bad.output_pins={pin("OUT",43,dls::PinDirection::Output)};
    bad.subchips={{.name="NAND",.id=42}}; // collides with root pin ID
    auto w=wire({42,0},{43,0});
    w.points={{-1.0F,0.0F},{1.0F,0.0F}};
    bad.wires.push_back(w);
    dls::save_yaml(dls::chip_to_storage(bad),root/"chips"/"BAD.yaml");
    const auto project=dls::Project::load(root);
    const auto issues=project.validate();
    bool collision_found{};
    for (const auto& issue:issues) collision_found = collision_found || issue.message.contains("collides with a root pin ID");
    check(collision_found,"project validation rejects ambiguous root/subchip IDs");
    std::filesystem::remove_all(root);
}

void storage_migration_test() {
    const auto root = std::filesystem::temp_directory_path() / "dls-cpp-storage-migration-test";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "Chips");

    dls::Json::parse(R"({
        "ProjectName":"legacy migration",
        "DLSVersion_LastSaved":"2.1.5",
        "AllCustomChipNames":["A"],
        "Prefs_SimTargetStepsPerSecond":1337,
        "LegacyProjectExtension":"kept"
    })").save(root / "ProjectDescription.json");
    dls::Json::parse(R"({
        "Name":"A",
        "ShortName":"A",
        "Size":{"x":4,"y":3},
        "Colour":{"r":0.3,"g":0.3,"b":0.3,"a":1},
        "SubChips":[{
            "Name":"NAND",
            "ID":42,
            "SemanticID":"logic.nand",
            "ImplementationID":"NAND",
            "Position":{"x":0,"y":0}
        }],
        "LegacyChipExtension":42
    })").save(root / "Chips" / "A.json");

    check(dls::Project::requires_migration(root), "legacy JSON project requires migration before it can be used");
    const auto migrated = dls::Project::load(root); // migration is mandatory on first open
    check(!dls::Project::requires_migration(root), "opening a legacy project completes the required migration");
    check(std::filesystem::exists(root / "project.yaml"), "required migration activates project.yaml");
    check(std::filesystem::exists(root / "chips" / "A.yaml"), "required migration writes YAML chip files");
    check(!std::filesystem::exists(root / "ProjectDescription.json"), "required migration removes legacy project JSON");
    check(!std::filesystem::exists(root / "Chips" / "A.json"), "required migration removes legacy chip JSON");
    check(migrated.description().sim_target_steps_per_second == 1337, "migration preserves project settings");
    check(migrated.description().raw.contains("LegacyProjectExtension"), "migration preserves unknown project extensions");
    const auto* migrated_chip = migrated.chips().find("A");
    check(migrated_chip && migrated_chip->raw.contains("LegacyChipExtension"), "migration preserves unknown chip extensions");
    check(migrated_chip && migrated_chip->subchips.size()==1 && migrated_chip->subchips[0].semantic_id==std::optional<std::string>{"logic.nand"},
          "legacy semantic identity is imported into the current model");
    check(migrated.validate().empty(), "migrated project validates");

    if (migrated_chip) {
        const auto before = dls::dump_yaml(dls::chip_to_storage(*migrated_chip));
        migrated.save_all();
        const auto reloaded = dls::Project::load(root);
        const auto* after_chip = reloaded.chips().find("A");
        check(after_chip && dls::dump_yaml(dls::chip_to_storage(*after_chip)) == before,
              "current YAML save is canonical after legacy migration");
        check(!std::filesystem::exists(root / "ProjectDescription.json") && !std::filesystem::exists(root / "Chips"),
              "current saves never recreate legacy JSON storage");
    }
    std::filesystem::remove_all(root);

    const auto invalid_root = std::filesystem::temp_directory_path() / "dls-cpp-storage-migration-failure-test";
    std::filesystem::remove_all(invalid_root);
    std::filesystem::create_directories(invalid_root / "Chips");
    dls::Json::parse(R"({"ProjectName":"broken","AllCustomChipNames":["MISSING"]})")
        .save(invalid_root / "ProjectDescription.json");
    bool rejected{};
    try { (void)dls::Project::load(invalid_root); }
    catch (const std::runtime_error& error) { rejected = std::string_view{error.what()}.contains("refusing to migrate invalid legacy project"); }
    check(rejected, "invalid legacy project is rejected before YAML activation");
    check(std::filesystem::exists(invalid_root / "ProjectDescription.json"), "failed migration keeps the legacy source intact");
    check(!std::filesystem::exists(invalid_root / "project.yaml"), "failed migration never activates a partial YAML project");
    check(!std::filesystem::exists(invalid_root / ".dls-yaml-migration"), "failed migration removes its staging directory");
    std::filesystem::remove_all(invalid_root);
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

    int boards_with_direct_rom=0, boards_with_cached_rom=0;
    for(const auto& name:cap_project.chips().names()) if(name.starts_with("BOARD-")) {
        const auto* board=cap_project.chips().find(name);
        const int stage=std::stoi(name.substr(6,2));
        int rom_count=0; int cpu_id=-1; int rom_id=-1;
        for(const auto& child:board->subchips) {
            if(child.semantic_id) {
                const auto& role=*child.semantic_id;
                if(role=="memory.program_rom") {
                    ++rom_count; rom_id=child.id;
                    if(stage<5) {
                        check(child.name=="E-CAP-PROGRAM-ROM","architectures 1--4 fetch directly from capacitor program ROM");
                        if(child.name=="E-CAP-PROGRAM-ROM") ++boards_with_direct_rom;
                    } else {
                        check(child.name=="E-CACHED-PROGRAM-ROM","architectures 5--16 fetch through the SRAM instruction cache");
                        if(child.name=="E-CACHED-PROGRAM-ROM") ++boards_with_cached_rom;
                    }
                }
                if(role=="cpu.core") cpu_id=child.id;
            }
        }
        int cross=0;
        for(const auto& w:board->wires) {
            const auto a=w.source.pin_owner_id, b=w.target.pin_owner_id;
            if((a==cpu_id && b==rom_id)||(a==rom_id && b==cpu_id)) ++cross;
        }
        check(rom_count==1,"every board has exactly one program-memory package");
        check(cross==2,"every board keeps the CPU address/instruction boundary at program memory");
    }
    check(boards_with_direct_rom==4,"architectures 1--4 expose direct capacitor-ROM fetch");
    check(boards_with_cached_rom==12,"architectures 5--16 place SRAM I-cache in front of the same capacitor ROM");

    const auto* icache=cap_project.chips().find("E-SRAM-ICACHE");
    check(icache!=nullptr,"SRAM instruction-cache structure is available before the pipeline transition");
    if(icache) {
        int data_words=0, tags=0, valid_bits=0;
        for(const auto& child:icache->subchips) {
            if(child.name=="E-REG8") ++data_words;
            else if(child.name=="E-REG4") ++tags;
            else if(child.name=="E-DFF") ++valid_bits;
        }
        check(data_words==16,"four-line instruction cache contains four static instruction words per line");
        check(tags==4 && valid_bits==4,"every SRAM instruction-cache line has tag and valid state");
    }
    const auto* cached_program=cap_project.chips().find("E-CACHED-PROGRAM-ROM");
    check(cached_program!=nullptr,"cached program-memory package is available from architecture 5 onward");
    if(cached_program) {
        bool has_rom=false, has_cache=false;
        for(const auto& child:cached_program->subchips) {
            has_rom |= child.name=="E-CAP-PROGRAM-ROM";
            has_cache |= child.name=="E-SRAM-ICACHE";
        }
        check(has_rom && has_cache,"cached program-memory package keeps capacitor ROM behind SRAM instruction cache");
    }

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
            if(child.semantic_id) {
                const auto& role=*child.semantic_id;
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
    check(boards_with_cap_ram==16,"all sixteen boards use the same external capacitor data RAM");
}



void instruction_memory_test() {
    std::array<std::uint16_t, 256> image{};
    image[0]=0x1234;
    image[4]=0x4567;
    image[5]=0x5678;
    image[6]=0x6789;
    image[7]=0x789a;
    image[20]=0xabcd;

    dls::InstructionMemory memory;
    memory.load(image);

    check(!memory.read_dram(0),"capacitor program store does not answer in the request cycle");
    for(int i=0;i<dls::InstructionMemory::dram_read_cycles-1;++i) {
        memory.tick();
        check(!memory.read_dram(0),"capacitor program store keeps the direct fetch waiting");
    }
    memory.tick();
    check(memory.read_dram(0)==std::optional<std::uint16_t>{0x1234},
          "capacitor program store returns the addressed word after its service latency");
    check(memory.dram_reads()==1 && memory.dram_wait_cycles()==dls::InstructionMemory::dram_read_cycles,
          "direct program-store access accounts for one dynamic-memory read");

    memory.reset_runtime();
    check(!memory.read_cached(5),"cold SRAM instruction cache starts a line refill");
    for(int i=0;i<dls::InstructionMemory::cache_refill_cycles-1;++i) {
        memory.tick();
        check(!memory.read_cached(5),"instruction-cache miss waits for the capacitor line refill");
    }
    memory.tick();
    check(memory.read_cached(5)==std::optional<std::uint16_t>{0x5678},
          "instruction-cache miss returns the requested word after filling the line");
    check(memory.read_cached(6)==std::optional<std::uint16_t>{0x6789},
          "neighbouring instruction hits the SRAM line without another capacitor read");
    check(memory.cache_misses()==1 && memory.cache_line_fills()==1 && memory.dram_reads()==4,
          "one cache miss fills exactly one four-word instruction line");

    check(!memory.read_cached(20),"same-index different-tag instruction causes a direct-map conflict miss");
    for(int i=0;i<dls::InstructionMemory::cache_refill_cycles;++i) memory.tick();
    check(memory.read_cached(20)==std::optional<std::uint16_t>{0xabcd},
          "conflicting instruction line replaces the previous SRAM line");

    memory.reset_runtime();
    check(!memory.read_dram(4),"direct program read can be outstanding");
    memory.cancel_request();
    for(int i=0;i<dls::InstructionMemory::dram_read_cycles;++i) memory.tick();
    check(!memory.read_dram(5),"cancelled wrong-path read does not leak a stale response");
}

void hierarchy_depth_test() {
    const auto root = std::filesystem::temp_directory_path() / "dls-cpp-hierarchy-cycle-test";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "chips");

    dls::ProjectDescription description;
    description.project_name = "hierarchy-cycle";
    description.custom_chip_names = {"A", "B"};
    dls::save_yaml(dls::project_to_storage(description), root / "project.yaml");

    dls::ChipDescription a;
    a.name = "A";
    a.subchips.push_back({.name="B", .id=1});
    dls::ChipDescription b;
    b.name = "B";
    b.subchips.push_back({.name="A", .id=2});
    dls::save_yaml(dls::chip_to_storage(a), root / "chips" / "A.yaml");
    dls::save_yaml(dls::chip_to_storage(b), root / "chips" / "B.yaml");

    bool rejected{};
    try {
        (void)dls::Project::load(root);
    } catch (const std::runtime_error& error) {
        rejected = std::string_view{error.what()}.contains("no finite depth");
    }
    check(rejected, "recursive custom-chip hierarchy is rejected during project load");
    std::filesystem::remove_all(root);
}

void execution_test() {
    auto run_to_halt=[](dls::ArchitectureKind kind, const dls::ProgramImage& program, int max_cycles=100000) {
        dls::CpuExecution cpu(kind,program);
        int guard=0;
        while(!cpu.halted() && guard++<max_cycles) cpu.cycle();
        return cpu;
    };
    auto expected_complete_cpu=[](int raw) { return raw!=static_cast<int>(dls::ArchitectureKind::Pipeline5); };

    const auto program = dls::assemble_program(R"(
        LDI 4
        ADDI 10
        LDI_B 7
        SUB
        MAR_I 6
        A>RAM
        RAM>A
        HALT
    )");
    check(program.code[0] == dls::encode_instruction(dls::OpCode::ARegSetConstant, 4), "assembler encodes original 16-bit ISA");
    check(program.code[1] == dls::encode_instruction(dls::OpCode::AddConst, 10), "assembler packs operand in low byte");
    {
        dls::CpuExecution cap_fetch(dls::ArchitectureKind::LiteralFde,program);
        check(cap_fetch.program_memory_word(0)==program.code[0] && cap_fetch.program_memory_word(1)==program.code[1],
              "ProgramImage programs the 256x16 capacitor instruction store at reset");
        cap_fetch.cycle();
        check(cap_fetch.program_memory_reads()==0,"direct capacitor-ROM fetch is not instantaneous");
        for(int i=0;i<dls::CpuExecution::capacitor_program_rom_service_cycles();++i) cap_fetch.cycle();
        check(cap_fetch.program_memory_reads()==1 &&
              cap_fetch.instruction_memory_wait_cycles()==dls::CpuExecution::capacitor_program_rom_service_cycles(),
              "literal F/D/E waits for the capacitor program-store read before decode");
    }
    {
        const auto cache_program=dls::assemble_program(R"(
            LDI_A 1
            ADDI 1
            ADDI 1
            HALT
        )");
        const auto direct=run_to_halt(dls::ArchitectureKind::Microcoded,cache_program);
        const auto cached=run_to_halt(dls::ArchitectureKind::InstructionCache,cache_program);
        check(cached.state().a==direct.state().a && cached.retired()==direct.retired(),
              "SRAM instruction-cache stage preserves the sequential microcoded machine");
        check(cached.instruction_cache_hits()>0 && cached.instruction_cache_misses()>0,
              "SRAM instruction-cache stage observes both refill misses and sequential hits");
        check(cached.instruction_memory_wait_cycles()<direct.instruction_memory_wait_cycles(),
              "SRAM instruction-cache stage reduces sequential instruction-supply wait before pipelining");
    }
    {
        auto data_image=dls::assemble_program(R"(
            MAR_I 5
            RAM>A
            ADDI 1
            A>RAM
            HALT
        )");
        data_image.data[5]=41;
        dls::CpuExecution cap_data(dls::ArchitectureKind::LiteralFde,data_image);
        check(cap_data.data_memory_byte(5)==41 && cap_data.state().data[5]==41,
              "ProgramImage initializes external data RAM capacitor charges and architectural mirror");
        int guard=0; while(!cap_data.halted() && guard++<1000) cap_data.cycle();
        check(cap_data.data_memory_byte(5)==42 && cap_data.state().data[5]==42,
              "stores charge external data-memory capacitors and keep ISA-visible RAM mirror synchronized");
    }
    check(dls::disassemble_instruction(dls::encode_instruction(dls::OpCode::RamToA)) == "RAM>A", "disassembler decodes original transfer op");
    auto assembly_rejected=[](std::string_view source) {
        try { (void)dls::assemble_program(source); return false; }
        catch (const std::exception&) { return true; }
    };
    check(assembly_rejected("LDI_A\nHALT\n"), "assembler rejects missing required operand");
    check(assembly_rejected("HALT 42\n"), "assembler rejects operand on operandless instruction");
    check(assembly_rejected("x:\nNOPISH:\nx:\nHALT\n"), "assembler rejects duplicate labels before opcode resolution");


    // The data memory is deliberately fixed across the whole F/D/E ladder: one
    // primitive single-port capacitor array, six service cycles per access.
    // Repeating the same address is not a cache/row-buffer hit and costs the
    // same again.
    auto cap_program=dls::assemble_program(R"(
        MAR_I 5
        RAM>A
        RAM>B
        HALT
    )");
    cap_program.data[5]=42;
    for(int raw=1;raw<=16;++raw) {
        if(!expected_complete_cpu(raw)) continue;
        const auto cpu=run_to_halt(static_cast<dls::ArchitectureKind>(raw),cap_program,200000);
        check(cpu.halted() && cpu.state().a==42 && cpu.state().b==42,
              "fixed capacitor RAM preserves repeated-read semantics on every complete architecture");
        check(cpu.memory_wait_cycles()==12,
              "two real RAM reads always consume two fixed six-cycle capacitor-memory services");
    }

    // Stage 7 is intentionally the unsafe half-step: simply slicing a correct
    // three-stage machine into IF/ID/EX/MEM/WB does not preserve semantics until
    // stage 8 adds interlocks. Every other numbered CPU is a complete machine.
    for (int raw = 1; raw <= 16; ++raw) {
        if(!expected_complete_cpu(raw)) continue;
        const auto cpu=run_to_halt(static_cast<dls::ArchitectureKind>(raw),program);
        check(cpu.halted(), "complete architecture halts shared original-ISA program");
        check(cpu.state().a == 7, "complete architecture preserves A register result");
        check(cpu.state().data[6] == 7, "complete architecture preserves RAM result");
    }

    // Control implementation alternatives are behaviorally distinct, not labels.
    dls::CpuExecution hardwired(dls::ArchitectureKind::HardwiredControl,program);
    for(int i=0;i<=dls::CpuExecution::capacitor_program_rom_service_cycles();++i) hardwired.cycle();
    check(hardwired.debug().phase.find("PLA")!=std::string::npos, "hardwired stage exposes decoded control word after ROM fetch");
    dls::CpuExecution microcoded(dls::ArchitectureKind::Microcoded,program);
    for(int i=0;i<=dls::CpuExecution::capacitor_program_rom_service_cycles();++i) microcoded.cycle();
    check(microcoded.debug().phase.find("uPC")!=std::string::npos, "microcoded stage advances a microprogram counter after ROM fetch");

    const auto hazard_program=dls::assemble_program(R"(
        LDI_A 1
        ADDI 1
        ADDI 1
        ADDI 1
        HALT
    )");
    const auto p5=run_to_halt(dls::ArchitectureKind::Pipeline3,hazard_program);
    const auto p6=run_to_halt(dls::ArchitectureKind::Pipeline5,hazard_program);
    const auto p7=run_to_halt(dls::ArchitectureKind::HazardDetection,hazard_program);
    const auto p8=run_to_halt(dls::ArchitectureKind::Forwarding,hazard_program);
    check(p5.state().a==4, "three-stage pipeline preserves dependency chain");
    check(p6.state().a!=4, "naive five-stage split visibly demonstrates an unresolved RAW hazard");
    check(p7.state().a==4 && p7.stalls()>0, "interlocks restore RAW correctness by stalling");
    check(p8.state().a==4 && p8.forwarded_operands()>0, "forwarding restores values without waiting for WB");
    check(p8.cycles()<p7.cycles(), "forwarding removes avoidable interlock cycles");

    const auto branch_program=dls::assemble_program(R"(
        LDI_A 0
    loop:
        ADDI 1
        CMPI 12
        JNZ loop
        HALT
    )");
    const auto b8=run_to_halt(dls::ArchitectureKind::Forwarding,branch_program);
    const auto b9=run_to_halt(dls::ArchitectureKind::BranchPrediction,branch_program);
    check(b8.state().a==12 && b9.state().a==12, "prediction does not change branch semantics");
    check(b9.branch_predictions()>0 && b9.branch_mispredictions()>0, "two-bit predictor sees warm-up and loop-exit misses");
    check(b9.cycles()<b8.cycles(), "learned branch prediction reduces control-hazard cycles");

    const auto wide_program=dls::assemble_program(R"(
        LDI_A 1
        LDI_B 101
        LDI_A 2
        LDI_B 102
        LDI_A 3
        LDI_B 103
        LDI_A 4
        LDI_B 104
        LDI_A 5
        LDI_B 105
        LDI_A 6
        LDI_B 106
        LDI_A 7
        LDI_B 107
        LDI_A 8
        LDI_B 108
        HALT
    )");
    const auto w9=run_to_halt(dls::ArchitectureKind::BranchPrediction,wide_program);
    const auto w10=run_to_halt(dls::ArchitectureKind::Superscalar2,wide_program);
    check(w10.state().a==8 && w10.state().b==108, "two-wide stage preserves independent-lane results");
    check(w10.cycles()<w9.cycles(), "two-wide in-order issue exploits independent instruction pairs");

    const auto memory_uops=dls::assemble_program(R"(
        LDI_A 42
        MAR_I 6
        A>RAM
        RAM>A
        HALT
    )");
    const auto u11=run_to_halt(dls::ArchitectureKind::MicroOps,memory_uops);
    check(u11.state().a==42 && u11.state().data[6]==42, "micro-op expansion preserves macro-instruction semantics");
    check(u11.issued_uops()>u11.retired(), "memory macro-instructions genuinely expand into multiple uops");

    const auto r12=run_to_halt(dls::ArchitectureKind::RegisterRenaming,memory_uops);
    check(r12.renamed_destinations()>0, "rename stage allocates fresh physical destinations");
    check(r12.out_of_order_issues()==0, "rename stage remains in-order before wakeup/select is introduced");

    const auto ooo_program=dls::assemble_program(R"(
        MAR_I 6
        RAM>A
        ADDI 1
        LDI_B 9
        MAR_I 7
        B>RAM
        LDI_B 10
        ADDI 2
        HALT
    )");
    const auto o13=run_to_halt(dls::ArchitectureKind::RegisterRenaming,ooo_program);
    const auto o14=run_to_halt(dls::ArchitectureKind::OutOfOrder,ooo_program);
    const auto o15=run_to_halt(dls::ArchitectureKind::MultipleExecutionUnits,ooo_program);
    check(o13.out_of_order_issues()==0 && o14.out_of_order_issues()>0, "wakeup/select allows ready younger uops to issue out of order");
    check(o14.state().a==o13.state().a && o14.state().data==o13.state().data,
          "out-of-order issue preserves the in-order architectural result under cold I-cache misses");
    check(o15.state().a==o14.state().a && o15.state().data==o14.state().data,
          "multiple execution units preserve the same result while instruction supply is held constant");

    // Stage 15 also introduces the minimal LSQ mathematics: unlike stage 14's
    // conservative memory order, loads may bypass older known non-aliasing stores.
    const auto lsq_program=dls::assemble_program(R"(
        MAR_I 7
        RAM>A
        LDI_B 42
        MAR_I 6
        B>RAM
        RAM>B
        HALT
    )");
    const auto l14=run_to_halt(dls::ArchitectureKind::OutOfOrder,lsq_program);
    const auto l15=run_to_halt(dls::ArchitectureKind::MultipleExecutionUnits,lsq_program);
    check(l14.state().b==42 && l15.state().b==42 && l15.state().data[6]==42, "LSQ/disambiguation preserves memory semantics");
    check(l15.cycles()<l14.cycles(), "LSU/LSQ lets a safe memory operation bypass conservative stage-14 ordering");
    check(l15.load_store_forwards()>0, "LSQ forwards from the youngest older same-address store before architectural memory commit");

    // Regression for a v8 stage-14 ordering bug. The older store could become
    // internally done while waiting behind earlier work; a younger load of the
    // same address then read architectural memory before that store committed.
    auto stage14_store_load=dls::assemble_program(R"(
        SUBI 187
        A>B
        SHL
        ANDI 64
        ST_I 49
        PIXEL
        OR
        PIXEL
        SUB
        SUBI 12
        ADDI 243
        A>MAR
        LDI_A 63
        PIXEL
        PIXEL
        B>RAM
        SHL
        RAM>A
        HALT
    )");
    for (std::size_t i=0;i<stage14_store_load.data.size();++i)
        stage14_store_load.data[i]=static_cast<std::uint8_t>((i*73U+19U)&0xFFU);
    // Address 231 is selected by the instruction stream; the correct final load
    // must observe the older store of B=69, not the pre-store memory value.
    const auto sl_ref=run_to_halt(dls::ArchitectureKind::LiteralFde,stage14_store_load);
    const auto sl_14=run_to_halt(dls::ArchitectureKind::OutOfOrder,stage14_store_load);
    check(sl_ref.state().a==sl_14.state().a && sl_ref.state().data==sl_14.state().data,
          "stage-14 conservative memory order waits for older stores to commit before loads");

    // ArchitecturalState is the retired ISA-visible state for every correct
    // architecture. Physical registers may complete speculatively in 13--16,
    // but that speculation is visible only through microarchitectural probes.
    const auto precise_program=dls::assemble_program(R"(
        LDI_A 42
        LDI_B 7
        HALT
    )");
    for (const auto kind : {dls::ArchitectureKind::RegisterRenaming,
                            dls::ArchitectureKind::OutOfOrder,
                            dls::ArchitectureKind::MultipleExecutionUnits,
                            dls::ArchitectureKind::ReorderBuffer}) {
        dls::CpuExecution cpu(kind,precise_program);
        for(int i=0;i<3;++i) cpu.cycle();
        check(cpu.retired()==0 && cpu.state().a==0 && cpu.state().b==0,
              "renamed backends do not leak completed speculative values into architectural state");
        while(!cpu.halted()) cpu.cycle();
        check(cpu.state().a==42 && cpu.state().b==7,
              "renamed backends expose values only through ordered ISA retirement");
    }

    // Regression for a v8 bug: younger work fetched after an older HALT could
    // complete into physical registers in stages 13--16 and remain visible after
    // the HALT squashed the ROB tail.
    auto halt_squash=dls::assemble_program(R"(
        MAR_I 6
        RAM>A
        HALT
        LDI_A 99
        LDI_B 88
    )");
    halt_squash.data[6]=42;
    for (const auto kind : {dls::ArchitectureKind::RegisterRenaming,
                            dls::ArchitectureKind::OutOfOrder,
                            dls::ArchitectureKind::MultipleExecutionUnits,
                            dls::ArchitectureKind::ReorderBuffer}) {
        const auto cpu=run_to_halt(kind,halt_squash);
        check(cpu.state().a==42 && cpu.state().b==0,
              "HALT squashes younger speculative register writes in renamed backends");
    }

    // Presentation labels are intentionally short; live model lookup must use
    // stable semantic roles instead of those labels.
    dls::CpuExecution probe_cpu(dls::ArchitectureKind::ReorderBuffer,precise_program);
    probe_cpu.cycle();
    check(!probe_cpu.probe_text("rename.map").empty(), "semantic rename-map role has a live probe");
    check(!probe_cpu.probe_text("issue.queue").empty(), "semantic issue-queue role has a live probe");
    check(!probe_cpu.probe_text("retire.rob").empty(), "semantic ROB role has a live probe");

    const auto original = dls::original_test_program();
    for (int raw = 1; raw <= 16; ++raw) {
        if(!expected_complete_cpu(raw)) continue;
        const auto cpu=run_to_halt(static_cast<dls::ArchitectureKind>(raw),original,100000);
        check(cpu.halted(), "original ALU/RAM/display test halts on every complete architecture");
        check(cpu.state().a == 70, "original test finishes with A = 70");
        for (int i = 0; i < 16; ++i) check(cpu.state().display[static_cast<std::size_t>(i) * 16 + i] == 1, "original test draws display diagonal");
    }

    const auto ca = dls::default_demo_program();
    check(ca.size > 150 && ca.size < 256, "cellular automaton demo occupies the original 256-word instruction memory");
    std::array<std::uint8_t, 256> expected_display{};
    std::array<std::uint8_t, 16> generation{};
    constexpr std::string_view seed = "1110011000111110";
    constexpr std::array<std::uint8_t, 8> rule{0,0,0,1,1,1,1,0};
    for (std::size_t i=0;i<generation.size();++i) generation[i]=seed[i]=='1';
    for (int y=0;y<16;++y) {
        std::array<std::uint8_t,16> next{};
        for (int x=0;x<16;++x) {
            const int left=generation[static_cast<std::size_t>((x+15)&15)];
            const int centre=generation[static_cast<std::size_t>(x)];
            const int right=generation[static_cast<std::size_t>((x+1)&15)];
            const int index=(left<<2)|(centre<<1)|right;
            next[static_cast<std::size_t>(x)]=rule[static_cast<std::size_t>(index)];
            expected_display[static_cast<std::size_t>(y)*16U+static_cast<std::size_t>(x)]=next[static_cast<std::size_t>(x)];
        }
        generation=next;
    }
    std::optional<dls::ArchitecturalState> reference;
    for (int raw = 1; raw <= 16; ++raw) {
        if(!expected_complete_cpu(raw)) continue;
        const auto cpu=run_to_halt(static_cast<dls::ArchitectureKind>(raw),ca,400000);
        check(cpu.halted(), "cellular automaton demo halts on every complete architecture");
        if (!reference) reference = cpu.state();
        else {
            check(cpu.state().a == reference->a && cpu.state().b == reference->b, "complete architectures agree on final registers");
            check(cpu.state().data == reference->data, "complete architectures agree on final RAM");
            check(cpu.state().display == reference->display, "complete architectures agree on final 16x16 display");
        }
        check(cpu.state().display == expected_display, "cellular automaton display matches the independent rule-table model");
        if (raw >= static_cast<int>(dls::ArchitectureKind::BranchPrediction)) {
            check(cpu.branch_predictions() > 0, "prediction-capable architectures observe dynamic branches");
            check(cpu.branch_mispredictions() > 0, "tour loop includes a visible predictor warm-up/exit miss");
            check(cpu.branch_mispredictions() < cpu.branch_predictions(), "two-bit predictor learns the mostly-taken tour loop");
        }
    }
}

void multicpu_execution_test() {
    const auto run=[](dls::MulticpuStage stage, const dls::ProgramImage& core0,
                      const dls::ProgramImage& core1, std::uint64_t max_cycles=200000) {
        dls::MulticpuExecution system(stage,{core0,core1});
        while(!system.halted() && system.metrics().system_cycles<max_cycles) system.cycle();
        return system;
    };
    const auto same_state=[](const dls::ArchitecturalState& lhs, const dls::ArchitecturalState& rhs) {
        return lhs.pc==rhs.pc && lhs.ir==rhs.ir && lhs.a==rhs.a && lhs.b==rhs.b &&
               lhs.ram_address==rhs.ram_address && lhs.display_register==rhs.display_register &&
               lhs.zero==rhs.zero && lhs.negative==rhs.negative && lhs.carry==rhs.carry &&
               lhs.halted==rhs.halted && lhs.data==rhs.data && lhs.display==rhs.display;
    };

    check(dls::multicpu_stage_from_chip_name("MBOARD-01-DUAL-PRIVATE")==dls::MulticpuStage::DualPrivateMemory,
          "multicpu board names map to their independent evolution namespace");
    check(dls::multicpu_stage_from_chip_name("CPU-01-LITERAL-FDE")==std::nullopt,
          "multicpu stage lookup cannot collide with the 16-stage FDE ladder");

    const auto reference_program=dls::original_test_program();
    dls::CpuExecution reference(dls::ArchitectureKind::LiteralFde,reference_program);
    while(!reference.halted() && reference.cycles()<200000) reference.cycle();
    const auto private_pair=run(dls::MulticpuStage::DualPrivateMemory,reference_program,reference_program);
    check(private_pair.halted(), "two private literal CPUs run concurrently to HALT");
    check(same_state(private_pair.state(0),reference.state()) && same_state(private_pair.state(1),reference.state()),
          "each multicpu requester preserves the complete CPU-01 ISA contract");
    check(private_pair.core_metrics(0).cycles==reference.cycles() &&
          private_pair.core_metrics(1).cycles==reference.cycles() &&
          private_pair.metrics().system_cycles==reference.cycles(),
          "two private CPUs overlap in system time without changing per-core timing");
    check(private_pair.core_metrics(0).memory_service_cycles==reference.memory_wait_cycles(),
          "multicpu capacitor RAM retains the measured six-cycle service contract");

    const auto private0=dls::assemble_program(R"(
        LDI_A 11
        MAR_I 0
        A>RAM
        HALT
    )");
    const auto private1=dls::assemble_program(R"(
        LDI_A 22
        MAR_I 0
        A>RAM
        HALT
    )");
    const auto isolated=run(dls::MulticpuStage::DualPrivateMemory,private0,private1);
    check(isolated.data_memory_byte(0,0)==11 && isolated.data_memory_byte(1,0)==22,
          "MC-01 keeps identical addresses private to their owning CPUs");

    const auto producer=dls::assemble_program(R"(
        LDI_A 42
        MAR_I 200
        A>RAM
        HALT
    )");
    const auto consumer=dls::assemble_program(R"(
        LDI_B 0
        LDI_B 0
        LDI_B 0
        LDI_B 0
        MAR_I 200
        RAM>A
        HALT
    )");
    const auto private_message=run(dls::MulticpuStage::DualPrivateMemory,producer,consumer);
    const auto shared_message=run(dls::MulticpuStage::SharedRoundRobin,producer,consumer);
    check(private_message.state(1).a==0 && shared_message.state(1).a==42,
          "shared capacitor RAM enables explicit inter-CPU communication without an OS");

    const auto bank0=dls::assemble_program(R"(
        MAR_I 0
        RAM>A
        HALT
    )");
    const auto bank1=dls::assemble_program(R"(
        MAR_I 1
        RAM>A
        HALT
    )");
    const auto bank0_again=dls::assemble_program(R"(
        MAR_I 2
        RAM>A
        HALT
    )");
    const auto fixed_port=run(dls::MulticpuStage::SharedFixedPriority,bank0,bank1);
    const auto single_port=run(dls::MulticpuStage::SharedRoundRobin,bank0,bank1);
    const auto different_banks=run(dls::MulticpuStage::SharedBanked,bank0,bank1);
    const auto same_bank=run(dls::MulticpuStage::SharedBanked,bank0,bank0_again);
    check(fixed_port.core_metrics(0).arbitration_wait_cycles==0 &&
          fixed_port.core_metrics(1).arbitration_wait_cycles>0 &&
          single_port.core_metrics(0).arbitration_wait_cycles>0 &&
          single_port.core_metrics(1).arbitration_wait_cycles==0,
          "round-robin turn state removes the hard-wired CPU-0 tie preference");
    check(single_port.metrics().contention_cycles>0 &&
          single_port.core_metrics(0).arbitration_wait_cycles+single_port.core_metrics(1).arbitration_wait_cycles>0,
          "one shared port measures contention and loser wait cycles");
    check(different_banks.metrics().parallel_memory_service_cycles==
              static_cast<std::uint64_t>(dls::MulticpuExecution::capacitor_ram_service_cycles),
          "two banks service different-bank requests concurrently for the complete access");
    check(different_banks.metrics().system_cycles<single_port.metrics().system_cycles,
          "banking solves the measured different-bank throughput problem");
    check(same_bank.metrics().parallel_memory_service_cycles==0 && same_bank.metrics().contention_cycles>0 &&
          same_bank.metrics().system_cycles==single_port.metrics().system_cycles,
          "same-bank requests still serialize and expose the remaining conflict");

    bool bounds_checked{};
    try { static_cast<void>(different_banks.state(2)); }
    catch(const std::out_of_range&) { bounds_checked=true; }
    check(bounds_checked, "multicpu public probes reject invalid core indices");
}


} // namespace

int main() {
    json_test();
    yaml_test();
    storage_test();
    storage_migration_test();
    logic_algebra_test();
    netlist_test();
    simulator_test();
    validation_contract_test();
    hierarchy_depth_test();
    instruction_memory_test();
    execution_test();
    multicpu_execution_test();
    if (failures) {
        std::cerr << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "all tests passed\n";
}
