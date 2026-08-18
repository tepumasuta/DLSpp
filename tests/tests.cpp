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


} // namespace

int main() {
    json_test();
    logic_algebra_test();
    netlist_test();
    validation_contract_test();
    if (failures) { std::cerr << failures << " failure(s)\n"; return 1; }
    std::cout << "all tests passed\n";
}
