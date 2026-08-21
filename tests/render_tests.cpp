#include "dls/project.hpp"
#include "dls/yaml.hpp"
#include "dls/simulator.hpp"
#include "editor.hpp"
#include "editor_layout.hpp"
#include "software_render_device.hpp"
#include "renderer.hpp"

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>

#ifndef DLS_TEST_PROJECT_DIR
#error DLS_TEST_PROJECT_DIR must be defined
#endif

namespace {
void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

int pin_id(const std::vector<dls::PinDescription>& pins, std::string_view name) {
    for(const auto& pin:pins) if(pin.name==name) return pin.id;
    throw std::runtime_error("missing pin: "+std::string(name));
}

class CombinationRunner {
public:
    explicit CombinationRunner(const dls::Project& project) : project_(project) {}

    std::uint16_t run(std::string_view chip_name,
                      const std::vector<std::pair<std::string,std::uint16_t>>& inputs,
                      std::string_view output_name) {
        auto& entry = entries_[std::string(chip_name)];
        if (!entry.simulator) {
            entry.chip = project_.chips().find(chip_name);
            if (!entry.chip) {
                auto builtin = dls::builtin_description(chip_name);
                require(builtin.has_value(), "missing teaching chip: " + std::string(chip_name));
                entry.owned_builtin = std::make_unique<dls::ChipDescription>(std::move(*builtin));
                entry.chip = entry.owned_builtin.get();
            }
            entry.simulator = std::make_unique<dls::Simulator>(project_.chips(), *entry.chip);
        }

        std::vector<dls::Simulator::RootInputDrive> drives;
        drives.reserve(inputs.size());
        for (const auto& [name,value] : inputs) {
            const int id = pin_id(entry.chip->input_pins, name);
            const auto it = std::find_if(entry.chip->input_pins.begin(), entry.chip->input_pins.end(),
                                         [&](const auto& p){ return p.id == id; });
            drives.push_back({id, dls::SignalValue::from_unsigned(value, it->bit_count)});
        }
        entry.simulator->set_root_inputs(drives);
        const auto out = entry.simulator->root_output(pin_id(entry.chip->output_pins, output_name));
        require(out.is_binary(), std::string(chip_name) + " produced non-binary output " + out.bit_string());
        return *out.as_unsigned();
    }

private:
    struct Entry {
        std::unique_ptr<dls::ChipDescription> owned_builtin;
        const dls::ChipDescription* chip{};
        std::unique_ptr<dls::Simulator> simulator;
    };

    const dls::Project& project_;
    std::unordered_map<std::string, Entry> entries_;
};


std::string semantic_id(const dls::SubChipDescription& sub) {
    if (sub.semantic_id) return *sub.semantic_id;
    return {};
}

void audit_saved_geometry_and_hardwired_stage(const std::filesystem::path& project_dir) {
    const auto project=dls::Project::load(project_dir);
    for (const auto& name:project.chips().names()) {
        const auto* chip=project.chips().find(name);
        require(chip!=nullptr,"missing chip during saved-geometry audit: "+name);
        for (std::size_t i=0;i<chip->wires.size();++i)
            require(chip->wires[i].points.size()>=2,
                    name+" wire "+std::to_string(i)+" has incomplete saved geometry");
    }

    const auto* hardwired=project.chips().find("CPU-03-HARDWIRED-CONTROL");
    require(hardwired!=nullptr,"missing hardwired-control CPU");
    require(hardwired->wires.size()>=35,"hardwired-control CPU regressed to a disconnected block diagram");
    std::unordered_map<int,int> degree;
    for (const auto& wire:hardwired->wires) {
        if (wire.source.pin_id!=0) ++degree[wire.source.pin_owner_id];
        if (wire.target.pin_id!=0) ++degree[wire.target.pin_owner_id];
    }
    for (const auto& sub:hardwired->subchips)
        require(degree[sub.id]>0,"hardwired-control component is disconnected: "+sub.label.value_or(sub.name));

    const auto* board=project.chips().find("BOARD-03-HARDWIRED-CONTROL");
    require(board!=nullptr,"missing hardwired-control board");
    int cpu_id=-1,rom_id=-1;
    for (const auto& sub:board->subchips) {
        if (semantic_id(sub)=="cpu.core") cpu_id=sub.id;
        if (semantic_id(sub)=="memory.program_rom") rom_id=sub.id;
    }
    require(cpu_id>=0&&rom_id>=0,"hardwired board must contain semantic CPU and program-ROM roles");
    bool cpu_to_rom{},rom_to_cpu{};
    for (const auto& wire:board->wires) {
        cpu_to_rom=cpu_to_rom || (wire.source.pin_owner_id==cpu_id && wire.target.pin_owner_id==rom_id);
        rom_to_cpu=rom_to_cpu || (wire.source.pin_owner_id==rom_id && wire.target.pin_owner_id==cpu_id);
    }
    require(cpu_to_rom&&rom_to_cpu,"hardwired board must electrically connect CPU PC->ROM and ROM instruction->CPU");
}

void audit_project_save_fidelity(const std::filesystem::path& project_dir) {
    const auto temp=std::filesystem::temp_directory_path()/"dls-cpp-save-fidelity-audit";
    std::filesystem::remove_all(temp);
    std::filesystem::copy(project_dir,temp,std::filesystem::copy_options::recursive);
    std::unordered_map<std::string,std::string> before;
    for (const auto& entry:std::filesystem::recursive_directory_iterator(temp)) {
        if (!entry.is_regular_file() || entry.path().extension()!=".yaml") continue;
        const auto key=std::filesystem::relative(entry.path(),temp).generic_string();
        before[key]=dls::dump_yaml(dls::load_yaml(entry.path()));
    }
    auto project=dls::Project::load(temp);
    require(std::filesystem::exists(project_dir/"project.yaml"),"example project must use YAML storage");
    require(!std::filesystem::exists(project_dir/"ProjectDescription.json"),"example project must not ship legacy JSON storage");
    project.save_all();
    for (const auto& [key,expected]:before) {
        const auto actual=dls::dump_yaml(dls::load_yaml(temp/key));
        require(actual==expected,"load/save changed YAML structure or values in "+key);
    }
    std::filesystem::remove_all(temp);
}

void audit_unicode_text() {
    dls::app::SoftwareRenderDevice device;
    dls::app::Renderer2D renderer(device);
    const float question=renderer.text_width("?",1.0F);
    const float pair=renderer.text_width("??",1.0F);
    const float multiply=renderer.text_width("×",1.0F);
    const float middle=renderer.text_width("·",1.0F);
    const float dash=renderer.text_width("—",1.0F);
    require(multiply>0.0F&&middle>0.0F&&dash>0.0F,"required Unicode UI glyphs have no measured width");
    require(multiply<pair*0.8F&&middle<pair*0.8F&&dash<pair*1.5F,
            "UTF-8 UI text is still being decoded as multiple replacement bytes");
    require(question>0.0F,"replacement glyph must remain available");
}


void audit_saved_wire_route_is_render_route(const std::filesystem::path& project_dir) {
    auto project=dls::Project::load(project_dir);
    const auto* chip=project.chips().find("CPU-16-ROB-RETIREMENT");
    require(chip!=nullptr,"missing CPU-16 for saved-wire-route audit");
    std::size_t index=0;
    while(index<chip->wires.size() && chip->wires[index].points.size()<5) ++index;
    require(index<chip->wires.size(),"CPU-16 needs a routed wire with multiple saved bends");
    const auto expected=chip->wires[index].points;
    dls::app::SoftwareRenderDevice device;
    dls::app::Editor editor(nullptr,std::move(project),"CPU-16-ROB-RETIREMENT",device);
    const auto actual=editor.test_saved_wire_route(index);
    require(actual.size()==expected.size(),"renderer discarded saved wire bends");
    for(std::size_t i=0;i<actual.size();++i) {
        require(std::abs(actual[i].x-expected[i].x)<1e-5F && std::abs(actual[i].y-expected[i].y)<1e-5F,
                "renderer route differs from saved Wire.Points at bend "+std::to_string(i));
    }
}

void audit_foundation_math(const std::filesystem::path& project_dir) {
    const auto project=dls::Project::load(project_dir);
    CombinationRunner runner(project);
    auto run=[&](std::string_view chip,
                 const std::vector<std::pair<std::string,std::uint16_t>>& inputs,
                 std::string_view out){ return runner.run(chip, inputs, out); };
    auto bit=[&](std::string_view chip,int a,int b,std::string_view out){
        return run(chip,{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)}},out);
    };

    for(int a=0;a<2;++a){
        require(run("E-NOT",{{"A",static_cast<std::uint16_t>(a)}},"Y")==static_cast<unsigned>(!a),"NOT equation failed");
        for(int b=0;b<2;++b){
            require(bit("E-AND",a,b,"Y")==static_cast<unsigned>(a&b),"AND equation failed");
            require(bit("E-OR",a,b,"Y")==static_cast<unsigned>(a|b),"OR equation failed");
            require(bit("E-XOR",a,b,"Y")==static_cast<unsigned>(a^b),"XOR equation failed");
            require(bit("E-EQ1",a,b,"EQ")==static_cast<unsigned>(a==b),"EQ equation failed");
            require(bit("E-HALFADD",a,b,"SUM")==static_cast<unsigned>(a^b),"HADD sum failed");
            require(bit("E-HALFADD",a,b,"CARRY")==static_cast<unsigned>(a&b),"HADD carry failed");
            require(run("NAND",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)}},"OUT")==static_cast<unsigned>(!(a&b)),"NAND equation failed");
            for(int sel=0;sel<2;++sel){
                require(run("E-MUX1",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)},{"SEL",static_cast<std::uint16_t>(sel)}},"Y")==static_cast<unsigned>(sel?b:a),"MUX equation failed");
            }
            for(int cin=0;cin<2;++cin){
                const int total=a+b+cin;
                require(run("E-FULLADD",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)},{"CIN",static_cast<std::uint16_t>(cin)}},"SUM")==static_cast<unsigned>(total&1),"FADD sum failed");
                require(run("E-FULLADD",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)},{"CIN",static_cast<std::uint16_t>(cin)}},"COUT")==static_cast<unsigned>((total>>1)&1),"FADD carry failed");
            }
        }
    }

    for(int a=0;a<16;++a){
        require(run("E-INC4",{{"X",static_cast<std::uint16_t>(a)}},"Y")==static_cast<unsigned>((a+1)&0xF),"INC4 equation failed");
        for(int b=0;b<16;++b){
            require(run("E-MUX4",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)},{"SEL",0}},"Y")==static_cast<unsigned>(a),"MUX4 select A failed");
            require(run("E-MUX4",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)},{"SEL",1}},"Y")==static_cast<unsigned>(b),"MUX4 select B failed");
            require(run("E-EQ4",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)}},"EQ")==static_cast<unsigned>(a==b),"EQ4 equation failed");
            require(run("E-ADD4",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)}},"SUM")==static_cast<unsigned>((a+b)&0xF),"ADD4 equation failed");
            for(int op=0;op<4;++op){
                unsigned expected=0;
                if(op==0) expected=a&b;
                else if(op==1) expected=a|b;
                else if(op==2) expected=a^b;
                else expected=(a+b)&0xF;
                require(run("E-ALU4",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)},{"OP0",static_cast<std::uint16_t>(op&1)},{"OP1",static_cast<std::uint16_t>((op>>1)&1)}},"Y")==expected,"ALU4 equation failed");
            }
        }
    }

    for(int code=0;code<4;++code){
        const int a=(code>>1)&1,b=code&1;
        for(int d=0;d<4;++d){
            require(run("E-DEC2",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)}},"D"+std::to_string(d))==static_cast<unsigned>(d==code),"DEC2 one-hot equation failed");
        }
    }

    constexpr std::array<std::pair<int,int>,12> samples{{{0,0},{1,1},{15,1},{31,17},{63,64},{127,1},{127,129},{128,128},{200,55},{254,1},{255,0},{255,255}}};
    for(auto [a,b]:samples){
        require(run("E-ADD8",{{"A",static_cast<std::uint16_t>(a)},{"B",static_cast<std::uint16_t>(b)}},"SUM")==static_cast<unsigned>((a+b)&0xFF),"ADD8 equation failed");
    }
}

void audit_project_runtime(const std::filesystem::path& project_dir) {
    const auto project = dls::Project::load(project_dir);
    require(project.maximum_hierarchy_depth() == 7,
            "unexpected project hierarchy depth: " + std::to_string(project.maximum_hierarchy_depth()));
    require(project.hierarchy_depth("BOARD-04-MICROCODED") == 7,
            "BOARD-04 hierarchy depth should include the external capacitor data-RAM hierarchy");
    require(project.hierarchy_depth("E-ADD8") == 3,
            "E-ADD8 hierarchy depth should reach FADD/XOR/NAND in three custom-chip edges");

    const auto* phase = project.chips().find("E-PHASE3");
    require(phase != nullptr, "missing phase controller");
    dls::Simulator simulator(project.chips(), *phase);
    const int clock = pin_id(phase->input_pins, "CLOCK");
    const int fetch = pin_id(phase->output_pins, "FETCH");
    const int decode = pin_id(phase->output_pins, "DECODE");
    const int execute = pin_id(phase->output_pins, "EXECUTE");
    auto state = [&] {
        return std::array{
            simulator.root_output(fetch)[0],
            simulator.root_output(decode)[0],
            simulator.root_output(execute)[0],
        };
    };
    using L = dls::LogicLevel;
    require(state() == std::array{L::High,L::Low,L::Low}, "phase controller must power on in FETCH");
    simulator.set_root_input(clock, dls::SignalValue::from_unsigned(1,1));
    require(state() == std::array{L::Low,L::High,L::Low}, "first rising edge must enter DECODE");
    simulator.set_root_input(clock, dls::SignalValue::low(1));
    require(state() == std::array{L::Low,L::High,L::Low}, "falling edge must retain DECODE");
    simulator.set_root_input(clock, dls::SignalValue::from_unsigned(1,1));
    require(state() == std::array{L::Low,L::Low,L::High}, "second rising edge must enter EXECUTE");
    simulator.set_root_input(clock, dls::SignalValue::low(1));
    simulator.set_root_input(clock, dls::SignalValue::from_unsigned(1,1));
    require(state() == std::array{L::High,L::Low,L::Low}, "third rising edge must return to FETCH");
    require(simulator.diagnostics().converged, "phase controller must settle without unstable feedback");

    // Every architecture board must start with defined public outputs. A board
    // may contain disconnected internal nets, but its user-facing state must
    // never boot as contention/disconnected merely because storage lacked a
    // deterministic power-on condition.
    for (const auto& name : project.chips().names()) {
        if (!name.starts_with("BOARD-")) continue;
        const auto* board = project.chips().find(name);
        dls::Simulator board_sim(project.chips(), *board);
        for (const auto& output : board->output_pins) {
            require(board_sim.root_output(output.id).is_binary(),
                    name + " powers on with non-binary output " + output.name + "=" + board_sim.root_output(output.id).bit_string());
        }
    }
}

void audit_layouts() {
    dls::app::SoftwareRenderDevice metric_device;
    dls::app::Renderer2D metrics(metric_device);
    constexpr std::array sizes = {
        std::pair{900, 600},
        std::pair{1024, 640},
        std::pair{1024, 768},
        std::pair{1280, 720},
        std::pair{1440, 900},
        std::pair{1920, 1080},
    };
    for (auto [w,h] : sizes) {
        const auto layout=dls::app::make_editor_layout(w,h);
        const auto issues=dls::app::audit_editor_layout(layout);
        if(!issues.empty()) {
            std::string message="layout audit failed at "+std::to_string(w)+"x"+std::to_string(h)+":";
            for(const auto& issue:issues) message+="\n  - "+issue.message;
            throw std::runtime_error(message);
        }

        const bool compact=w<1000;
        const std::array labels = {
            std::pair{"BACK",layout.toolbar.back}, std::pair{"FIT",layout.toolbar.fit},
            std::pair{"ADD",layout.toolbar.add}, std::pair{compact?"EXP":"EXPLORE",layout.toolbar.explore},
            std::pair{compact?"MV":"MOVE",layout.toolbar.move}, std::pair{compact?"WIR":"WIRE",layout.toolbar.wire},
            std::pair{compact?"CMP":"COMPARE",layout.toolbar.compare}, std::pair{"RUN",layout.toolbar.run}, std::pair{"1/2",layout.toolbar.half},
            std::pair{compact?"CYC":"CYCLE",layout.toolbar.cycle}, std::pair{compact?"RET":"RETIRE",layout.toolbar.inst},
            std::pair{compact?"RST":"RESET",layout.toolbar.reset}, std::pair{compact?"?":"HELP",layout.toolbar.help},
            std::pair{"SAVE",layout.toolbar.save},
        };
        for(const auto& [label,rect]:labels) {
            float scale=0.94F;
            const float natural=std::max(metrics.text_width(label,scale),1.0F);
            if(natural>rect.w-8.0F) scale=std::max(0.60F,scale*(rect.w-8.0F)/natural);
            require(metrics.text_width(label,scale)<=rect.w-7.5F,
                    std::string{"toolbar label overflows its fitted button: "}+label+" at "+std::to_string(w)+"x"+std::to_string(h));
            require(metrics.text_height(scale)<=rect.h-6.0F,
                    std::string{"toolbar label is too tall: "}+label);
        }
    }
}


class CountingRenderDevice final : public dls::app::RenderDevice {
public:
    void begin(int,int,dls::app::UiColor) override { vertices=0; }
    void draw(std::span<const dls::app::RenderVertex> value,
              const dls::app::FontAtlas&,const dls::app::FontAtlas&) override { vertices+=value.size(); }
    void finish() override {}
    std::size_t vertices{};
};

void audit_semantic_transition_phases() {
    constexpr float viewport=756.0F;
    const auto close=dls::app::Editor::test_semantic_transition(500.0F,0,viewport);
    require(close[0]==0.0F && close[1]==0.0F && close[2]==0.0F,
            "semantic package changes before the hand-off starts");

    const auto before_handoff=dls::app::Editor::test_semantic_transition(700.0F,0,viewport);
    require(before_handoff[0]==0.0F && before_handoff[2]==0.0F,
            "semantic package fades before child geometry is renderable");

    const auto handoff=dls::app::Editor::test_semantic_transition(705.0F,0,viewport);
    require(handoff[0]>0.0F && handoff[0]<1.0F,
            "semantic hand-off never enters its cross-fade range");
    require(std::abs(handoff[0]-handoff[2])<1e-6F,
            "semantic package fades before its internals become visible");
    require(std::abs(handoff[1]-handoff[2])<1e-6F,
            "semantic label fade is detached from the package hand-off");

    const auto open=dls::app::Editor::test_semantic_transition(900.0F,0,viewport);
    require(open[0]>0.99F && open[2]>0.99F,
            "semantic internals never reach their fully revealed state");

    const auto nested=dls::app::Editor::test_semantic_transition(300.0F,1,viewport);
    require(nested[0]>0.0F && nested[2]>0.0F && std::abs(nested[0]-nested[2])<1e-6F,
            "nested semantic hand-off is not a cross-fade");
}

void audit_semantic_zoom_budget(const std::filesystem::path& project_dir) {
    CountingRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),"FOUNDATION-13-ADD8",device);
    editor.render_snapshot_zoomed(1600,1000,50.0F);
    // A deep zoom should reveal only the visible branch of the hierarchy.
    // Hidden siblings are not recursively expanded or tessellated.
    require(device.vertices < 20000,
            "semantic zoom emitted too much geometry: "+std::to_string(device.vertices)+" vertices");
}

void audit_help_close(const std::filesystem::path& project_dir) {
    dls::app::SoftwareRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),"BOARD-01-LITERAL-FDE",device);
    editor.render_snapshot(1440,900,true);
    require(editor.test_help_visible(),"help overlay was not opened for close-button audit");
    // 1440x900 -> 660x540 modal at (390,180), close button at (938,198)-(1022,228).
    editor.test_click_ui(980.0F,213.0F);
    require(!editor.test_help_visible(),"help CLOSE button does not dismiss the overlay");
}

void audit_sidebar_scroll_bounds(const std::filesystem::path& project_dir) {
    dls::app::SoftwareRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),"BOARD-16-ROB-RETIREMENT",device);
    editor.test_set_sidebar_scroll(100000.0F);
    editor.render_snapshot(900,600,false);
    require(std::abs(editor.test_sidebar_scroll()-editor.test_sidebar_scroll_limit())<0.01F,
            "sidebar overscroll is not clamped before rendering");
    editor.test_set_sidebar_scroll(-1000.0F);
    editor.render_snapshot(900,600,false);
    require(std::abs(editor.test_sidebar_scroll())<0.01F,
            "sidebar negative overscroll is not clamped before rendering");
}

void render_one(const std::filesystem::path& project_dir,
                const std::filesystem::path& out_dir,
                std::string chip,
                int width,
                int height,
                bool help=false) {
    dls::app::SoftwareRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),chip,device);
    editor.render_snapshot(width,height,help);
    const auto file=out_dir/(chip+"-"+std::to_string(width)+"x"+std::to_string(height)+(help?"-help":"")+".png");
    device.save_png(file);
    require(std::filesystem::file_size(file)>4096,"snapshot is unexpectedly small: "+file.string());
}
void render_zoomed(const std::filesystem::path& project_dir,
                   const std::filesystem::path& out_dir,
                   std::string chip,
                   int width,
                   int height,
                   float zoom_multiplier) {
    dls::app::SoftwareRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),chip,device);
    editor.render_snapshot_zoomed(width,height,zoom_multiplier);
    const auto file=out_dir/(chip+"-semantic-x"+std::to_string(static_cast<int>(zoom_multiplier))+"-"+std::to_string(width)+"x"+std::to_string(height)+".png");
    device.save_png(file);
    require(std::filesystem::file_size(file)>4096,"semantic-zoom snapshot is unexpectedly small: "+file.string());
}

void render_comparison(const std::filesystem::path& project_dir,
                       const std::filesystem::path& out_dir,
                       std::string chip, int width, int height) {
    dls::app::SoftwareRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),chip,device);
    editor.render_snapshot_comparison(width,height);
    const auto file=out_dir/(chip+"-comparison-"+std::to_string(width)+"x"+std::to_string(height)+".png");
    device.save_png(file);
    require(std::filesystem::file_size(file)>4096,"comparison snapshot is unexpectedly small: "+file.string());
}

void render_comparison_zoomed(const std::filesystem::path& project_dir,
                              const std::filesystem::path& out_dir,
                              std::string chip, int width, int height, float zoom_multiplier) {
    dls::app::SoftwareRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),chip,device);
    editor.render_snapshot_comparison_zoomed(width,height,zoom_multiplier);
    const auto file=out_dir/(chip+"-comparison-semantic-x"+std::to_string(static_cast<int>(zoom_multiplier))+"-"+
                             std::to_string(width)+"x"+std::to_string(height)+".png");
    device.save_png(file);
    require(std::filesystem::file_size(file)>4096,"zoomed comparison snapshot is unexpectedly small: "+file.string());
}

void render_selected_comparison(const std::filesystem::path& project_dir,
                                const std::filesystem::path& out_dir,
                                std::string chip, int left_stage, int right_stage,
                                std::string_view suffix, int width, int height,
                                float right_zoom=1.0F) {
    dls::app::SoftwareRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),chip,device);
    editor.render_snapshot_comparison(width,height);
    editor.test_set_comparison_architectures(left_stage,right_stage);
    if(right_zoom!=1.0F) editor.test_scale_comparison_camera(true,right_zoom);
    editor.test_redraw_without_overlays();
    const auto file=out_dir/(chip+"-compare-"+std::to_string(left_stage)+"-to-"+
                             std::to_string(right_stage)+"-"+std::string(suffix)+".png");
    device.save_png(file);
    require(std::filesystem::file_size(file)>4096,"selected comparison snapshot is unexpectedly small: "+file.string());
}

void render_comparison_independent_cameras(const std::filesystem::path& project_dir,
                                           const std::filesystem::path& out_dir,
                                           std::string chip, int width, int height) {
    dls::app::SoftwareRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),chip,device);
    editor.render_snapshot_comparison(width,height);
    editor.test_scale_comparison_camera(true,3.0F);
    editor.test_pan_comparison_camera(true,2.0F,-1.0F);
    editor.test_redraw_without_overlays();
    const auto file=out_dir/(chip+"-comparison-independent-cameras-"+std::to_string(width)+"x"+std::to_string(height)+".png");
    device.save_png(file);
    require(std::filesystem::file_size(file)>4096,"independent-camera snapshot is unexpectedly small: "+file.string());
}


void audit_comparison_semantic_zoom(const std::filesystem::path& project_dir) {
    CountingRenderDevice base_device;
    auto base_project=dls::Project::load(project_dir);
    dls::app::Editor base(nullptr,std::move(base_project),"CPU-10-BRANCH-PREDICTION",base_device);
    base.render_snapshot_comparison(1600,1000);
    const auto base_depth=base.test_comparison_max_depth_drawn();

    CountingRenderDevice zoom_device;
    auto zoom_project=dls::Project::load(project_dir);
    dls::app::Editor zoomed(nullptr,std::move(zoom_project),"CPU-10-BRANCH-PREDICTION",zoom_device);
    zoomed.render_snapshot_comparison(1600,1000);
    // Zoom only the current pane and center it on the decode column. This
    // proves recursive comparison depth without expanding every custom block
    // in both panes at once (which is both slow and unlike real navigation).
    zoomed.test_scale_comparison_camera(true,20.0F);
    const auto centers=zoomed.test_comparison_camera_centers();
    zoomed.test_pan_comparison_camera(true,-10.0F-centers[2],1.3F-centers[3]);
    zoomed.test_redraw_without_overlays();
    const auto zoom_depth=zoomed.test_comparison_max_depth_drawn();
    require(zoom_depth>base_depth,
            "comparison zoom did not reveal a deeper hierarchy: base-depth="+
            std::to_string(base_depth)+" zoom-depth="+std::to_string(zoom_depth));
}

void audit_independent_comparison_cameras(const std::filesystem::path& project_dir) {
    CountingRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),"CPU-10-BRANCH-PREDICTION",device);
    editor.render_snapshot_comparison(1600,1000);
    const auto before=editor.test_comparison_camera_zooms();
    editor.test_scale_comparison_camera(true,1.75F);
    const auto current_changed=editor.test_comparison_camera_zooms();
    require(std::abs(current_changed.first-before.first)<0.001F,
            "zooming current comparison pane changed previous-pane camera");
    require(current_changed.second>before.second*1.70F,
            "current comparison pane did not keep its own zoom state");
    editor.test_scale_comparison_camera(false,0.60F);
    const auto both_changed=editor.test_comparison_camera_zooms();
    require(std::abs(both_changed.second-current_changed.second)<0.001F,
            "zooming previous comparison pane changed current-pane camera");
    require(both_changed.first<current_changed.first*0.65F,
            "previous comparison pane did not keep its own zoom state");

    const auto centers_before=editor.test_comparison_camera_centers();
    editor.test_pan_comparison_camera(true,3.25F,-1.5F);
    const auto centers_after=editor.test_comparison_camera_centers();
    require(std::abs(centers_after[0]-centers_before[0])<0.001F &&
            std::abs(centers_after[1]-centers_before[1])<0.001F,
            "panning current comparison pane moved previous-pane camera");
    require(std::abs((centers_after[2]-centers_before[2])-3.25F)<0.001F &&
            std::abs((centers_after[3]-centers_before[3])+1.5F)<0.001F,
            "current comparison pane did not keep its own pan state");
}

void audit_architecture_diff_semantics(const std::filesystem::path& project_dir) {
    // CPU 09 -> 10 is the transition that exposed the old non-cumulative
    // generator: prediction must be added without making forwarding vanish.
    CountingRenderDevice cpu_device;
    auto cpu_project=dls::Project::load(project_dir);
    dls::app::Editor cpu_editor(nullptr,std::move(cpu_project),"CPU-10-BRANCH-PREDICTION",cpu_device);
    cpu_editor.render_snapshot_comparison(1600,1000);
    cpu_editor.test_set_comparison_architectures(9,10);
    require(cpu_editor.test_comparison_architectures()==std::pair{9,10},
            "comparison endpoints are not independently selectable");
    const auto forward_to_prediction=cpu_editor.test_comparison_diff_counts();
    require(forward_to_prediction[3]==0,
            "09 -> 10 removed a semantic component; prediction must retain forwarding/interlock machinery");
    require(forward_to_prediction[1]>=4,
            "09 -> 10 did not expose predictor/target/next-PC/recovery as additions");
    const auto wires_forward_to_prediction=cpu_editor.test_comparison_wire_diff_counts();
    require(wires_forward_to_prediction[2]==0,
            "09 -> 10 removed semantic connectivity while adding prediction");

    cpu_editor.test_set_comparison_architectures(10,9);
    const auto prediction_to_forward=cpu_editor.test_comparison_diff_counts();
    require(prediction_to_forward[1]==forward_to_prediction[3] &&
            prediction_to_forward[3]==forward_to_prediction[1],
            "reversing comparison direction did not invert added/removed sets");
    const auto wires_prediction_to_forward=cpu_editor.test_comparison_wire_diff_counts();
    require(wires_prediction_to_forward[1]==wires_forward_to_prediction[2] &&
            wires_prediction_to_forward[2]==wires_forward_to_prediction[1],
            "reversing comparison direction did not invert added/removed wire sets");

    // Arbitrary, non-adjacent endpoints are a first-class comparison, not an
    // implicit previous/current lookup inside each pane.
    cpu_editor.test_set_comparison_architectures(4,16);
    require(cpu_editor.test_comparison_architectures()==std::pair{4,16},
            "non-adjacent comparison endpoint selection failed");
    const auto four_to_sixteen=cpu_editor.test_comparison_diff_counts();
    require(four_to_sixteen[1]>0 && four_to_sixteen[3]>0,
            "04 -> 16 arbitrary comparison produced an implausibly empty structural delta");

    // BOARD views must compare BOARD to BOARD.  The old code compared a board
    // against the previous CPU internals, so CPU and ROM were both reported
    // as disappearing/reappearing.  ROM and data RAM are now retained and CPU is one stable
    // semantic role whose implementation changes with the selected stage.
    CountingRenderDevice board_device;
    auto board_project=dls::Project::load(project_dir);
    dls::app::Editor board_editor(nullptr,std::move(board_project),"BOARD-10-BRANCH-PREDICTION",board_device);
    board_editor.render_snapshot_comparison(1600,1000);
    board_editor.test_set_comparison_architectures(9,10);
    const auto board_delta=board_editor.test_comparison_diff_counts();
    require(board_delta==std::array<int,4>{2,0,1,0},
            "BOARD 09 -> 10 must retain both ROM and data RAM while only the CPU implementation changes");

    // 04 -> 05 changes only instruction memory: the sequential microcoded
    // core keeps the same implementation identity while the direct
    // capacitor ROM is replaced by the cached ROM package.  05 -> 06 is the
    // complementary step: the cached program memory is retained and the CPU
    // implementation becomes the three-stage pipeline.
    board_editor.test_set_comparison_architectures(4,5);
    const auto rom_to_cache=board_editor.test_comparison_diff_counts();
    require(rom_to_cache==std::array<int,4>{2,0,1,0},
            "BOARD 04 -> 05 must change only the program-memory implementation");
    board_editor.test_set_comparison_architectures(5,6);
    const auto cache_to_pipeline=board_editor.test_comparison_diff_counts();
    require(cache_to_pipeline==std::array<int,4>{2,0,1,0},
            "BOARD 05 -> 06 must retain cached program memory while only the CPU implementation changes");

    // Additive teaching transitions must not accidentally delete the mechanism
    // they are meant to build on.  Replacement transitions (pipeline split,
    // superscalar reorganization, in-order -> OoO issue) are intentionally
    // excluded from this invariant.
    for(const auto [left,right]:std::array{
            std::pair{7,8}, std::pair{8,9}, std::pair{9,10},
            std::pair{11,12}, std::pair{12,13}, std::pair{14,15}, std::pair{15,16}}) {
        cpu_editor.test_set_comparison_architectures(left,right);
        const auto delta=cpu_editor.test_comparison_diff_counts();
        require(delta[3]==0,
                "additive architecture transition "+std::to_string(left)+" -> "+
                std::to_string(right)+" unexpectedly removed a semantic component");
    }

    // 02 -> 03 is intentionally a controller replacement, not a purely
    // additive step: the factored accumulator write-decode/enable pair is
    // replaced by explicit opcode/state product terms plus their OR.
    cpu_editor.test_set_comparison_architectures(2,3);
    const auto multicycle_to_hardwired=cpu_editor.test_comparison_diff_counts();
    require(multicycle_to_hardwired[1]>=3 && multicycle_to_hardwired[2]>=1 && multicycle_to_hardwired[3]==2,
            "02 -> 03 must replace the old factored write-control pair with connected hardwired product terms");

    cpu_editor.test_set_comparison_architectures(13,14);
    const auto rename_to_ooo=cpu_editor.test_comparison_diff_counts();
    require(rename_to_ooo[3]==1 && rename_to_ooo[1]>=3,
            "13 -> 14 must replace in-order issue with issue-queue/wakeup/select rather than erase prior rename machinery");
}

void audit_persistent_board_skeleton(const std::filesystem::path& project_dir) {
    const auto project=dls::Project::load(project_dir);
    for(int stage=1;stage<=16;++stage) {
        char prefix[16]{};
        std::snprintf(prefix,sizeof(prefix),"BOARD-%02d-",stage);
        const dls::ChipDescription* board=nullptr;
        for(const auto& name:project.chips().names()) if(name.starts_with(prefix)) {board=project.chips().find(name);break;}
        require(board!=nullptr,"missing board for stage "+std::to_string(stage));
        int cpu=0,rom=0,ram=0;
        int cpu_id=-1,ram_id=-1;
        for(const auto& sub:board->subchips) {
            if(sub.semantic_id) {
                const auto& id=*sub.semantic_id;
                if(id=="cpu.core") { ++cpu; cpu_id=sub.id; }
                if(id=="memory.program_rom") ++rom;
                if(id=="memory.data_ram") { ++ram; ram_id=sub.id; }
            }
        }
        require(cpu==1 && rom==1 && ram==1 && board->subchips.size()==3,
                board->name+" must be exactly CPU + persistent program memory + persistent data RAM");
        int cpu_ram_cross=0;
        for(const auto& wire:board->wires) {
            const auto a=wire.source.pin_owner_id,b=wire.target.pin_owner_id;
            if((a==cpu_id&&b==ram_id)||(a==ram_id&&b==cpu_id)) ++cpu_ram_cross;
        }
        require(cpu_ram_cross==4,board->name+" must expose RAM address, write-data, write-enable, and read-data buses");
    }
}

void audit_no_component_symbol_overlaps(const std::filesystem::path& project_dir) {
    const auto project=dls::Project::load(project_dir);
    auto type=[&](std::string_view name)->std::optional<dls::ChipDescription>{
        if(const auto* custom=project.chips().find(name)) return *custom;
        return dls::builtin_description(name);
    };

    for(const auto& chip_name:project.chips().names()) {
        const auto* chip=project.chips().find(chip_name);
        require(chip!=nullptr,"missing chip during layout audit: "+chip_name);
        for(std::size_t i=0;i<chip->subchips.size();++i) {
            const auto left_type=type(chip->subchips[i].name);
            require(left_type.has_value(),"missing subchip type during layout audit: "+chip->subchips[i].name);
            const auto& lp=chip->subchips[i].position;
            const float ll=lp.x-left_type->size.x*0.5F, lr=lp.x+left_type->size.x*0.5F;
            const float lb=lp.y-left_type->size.y*0.5F, lt=lp.y+left_type->size.y*0.5F;
            for(std::size_t j=i+1;j<chip->subchips.size();++j) {
                const auto right_type=type(chip->subchips[j].name);
                require(right_type.has_value(),"missing subchip type during layout audit: "+chip->subchips[j].name);
                const auto& rp=chip->subchips[j].position;
                const float rl=rp.x-right_type->size.x*0.5F, rr=rp.x+right_type->size.x*0.5F;
                const float rb=rp.y-right_type->size.y*0.5F, rt=rp.y+right_type->size.y*0.5F;
                const float overlap_x=std::min(lr,rr)-std::max(ll,rl);
                const float overlap_y=std::min(lt,rt)-std::max(lb,rb);
                if(overlap_x>1e-4F && overlap_y>1e-4F) {
                    const auto left_label=chip->subchips[i].label.value_or(chip->subchips[i].name);
                    const auto right_label=chip->subchips[j].label.value_or(chip->subchips[j].name);
                    throw std::runtime_error(chip_name+": overlapping component symbols: "+left_label+" <> "+right_label);
                }
            }
        }
    }

    const auto* board=project.chips().find("BOARD-10-BRANCH-PREDICTION");
    require(board!=nullptr,"missing branch-prediction board");
    const auto cpu=std::find_if(board->subchips.begin(),board->subchips.end(),[](const auto& sub){return semantic_id(sub)=="cpu.core";});
    const auto rom=std::find_if(board->subchips.begin(),board->subchips.end(),[](const auto& sub){return semantic_id(sub)=="memory.program_rom";});
    require(cpu!=board->subchips.end() && rom!=board->subchips.end(),"branch-prediction board must contain CPU and ROM");
    const auto cpu_type=type(cpu->name), rom_type=type(rom->name);
    require(cpu_type.has_value() && rom_type.has_value(),"CPU/ROM types missing during board audit");
    const float cpu_right=cpu->position.x+cpu_type->size.x*0.5F;
    const float rom_left=rom->position.x-rom_type->size.x*0.5F;
    const float rom_right=rom->position.x+rom_type->size.x*0.5F;
    const float cpu_left=cpu->position.x-cpu_type->size.x*0.5F;
    require(cpu_right<=rom_left+1e-4F || rom_right<=cpu_left+1e-4F,
            "BOARD-09 CPU and ROM must be horizontally separated");
}

struct AuditBox {
    float left{};
    float bottom{};
    float right{};
    float top{};
};

std::optional<dls::ChipDescription> audit_type(const dls::Project& project, std::string_view name) {
    if (const auto* custom = project.chips().find(name)) return *custom;
    return dls::builtin_description(name);
}

dls::Vec2 audit_pin_offset(const dls::ChipDescription& type, dls::PinDirection direction,
                           std::size_t index, std::size_t count) {
    const float x = direction == dls::PinDirection::Input ? -type.size.x * 0.5F : type.size.x * 0.5F;
    if (count <= 1) return {x, 0.0F};
    const float usable = std::max(0.46F, type.size.y - 0.42F);
    return {x, usable * 0.5F - usable / static_cast<float>(count - 1) * static_cast<float>(index)};
}

std::optional<dls::Vec2> audit_wire_address(const dls::Project& project, const dls::ChipDescription& chip,
                                            dls::PinAddress address) {
    if (address.pin_id == 0) {
        for (const auto& pin : chip.input_pins) if (pin.id == address.pin_owner_id) return pin.position;
        for (const auto& pin : chip.output_pins) if (pin.id == address.pin_owner_id) return pin.position;
    }

    for (const auto& sub : chip.subchips) {
        if (sub.id != address.pin_owner_id) continue;
        const auto type = audit_type(project, sub.name);
        if (!type) return std::nullopt;
        auto find = [&](dls::PinDirection direction, const std::vector<dls::PinDescription>& pins)
            -> std::optional<dls::Vec2> {
            for (std::size_t i = 0; i < pins.size(); ++i) if (pins[i].id == address.pin_id) {
                const auto offset = audit_pin_offset(*type, direction, i, pins.size());
                return dls::Vec2{sub.position.x + offset.x, sub.position.y + offset.y};
            }
            return std::nullopt;
        };
        if (auto point = find(dls::PinDirection::Input, type->input_pins)) return point;
        return find(dls::PinDirection::Output, type->output_pins);
    }
    return std::nullopt;
}

std::vector<dls::Vec2> audit_wire_route(const dls::Project& project, const dls::ChipDescription& chip,
                                        const dls::WireDescription& wire) {
    const auto source = audit_wire_address(project, chip, wire.source);
    const auto target = audit_wire_address(project, chip, wire.target);
    require(source.has_value(), chip.name + ": cannot resolve wire source");
    require(target.has_value(), chip.name + ": cannot resolve wire target");

    if (wire.points.size() < 2) {
        if (std::abs(source->x - target->x) < 1e-5F || std::abs(source->y - target->y) < 1e-5F)
            return {*source, *target};
        const float middle = (source->x + target->x) * 0.5F;
        return {*source, {middle, source->y}, {middle, target->y}, *target};
    }

    std::vector<dls::Vec2> route;
    route.reserve(wire.points.size());
    route.push_back(*source);
    for (std::size_t i = 1; i + 1 < wire.points.size(); ++i) route.push_back(wire.points[i]);
    route.push_back(*target);
    return route;
}

bool audit_segment_hits_box(dls::Vec2 a, dls::Vec2 b, AuditBox box) {
    constexpr float epsilon = 1e-6F;
    const float dx = b.x - a.x, dy = b.y - a.y;
    float t0 = 0.0F, t1 = 1.0F;
    const std::array<std::pair<float, float>, 4> edges{{
        {-dx, a.x - box.left}, {dx, box.right - a.x},
        {-dy, a.y - box.bottom}, {dy, box.top - a.y},
    }};
    for (const auto [p, q] : edges) {
        if (std::abs(p) <= epsilon) {
            if (q < -epsilon) return false;
            continue;
        }
        const float t = q / p;
        if (p < 0.0F) t0 = std::max(t0, t);
        else t1 = std::min(t1, t);
        if (t0 - t1 > epsilon) return false;
    }
    return true;
}

void audit_no_wire_component_intersections(const std::filesystem::path& project_dir) {
    const auto project = dls::Project::load(project_dir);
    for (const auto& chip_name : project.chips().names()) {
        const auto* chip = project.chips().find(chip_name);
        require(chip != nullptr, "missing chip during wire audit: " + chip_name);

        for (std::size_t wire_index = 0; wire_index < chip->wires.size(); ++wire_index) {
            const auto& wire = chip->wires[wire_index];
            const auto route = audit_wire_route(project, *chip, wire);
            for (const auto& sub : chip->subchips) {
                if (sub.id == wire.source.pin_owner_id || sub.id == wire.target.pin_owner_id) continue;

                const auto type = audit_type(project, sub.name);
                require(type.has_value(), "missing subchip type during wire audit: " + sub.name);
                const AuditBox box{
                    sub.position.x - type->size.x * 0.5F,
                    sub.position.y - type->size.y * 0.5F,
                    sub.position.x + type->size.x * 0.5F,
                    sub.position.y + type->size.y * 0.5F,
                };

                for (std::size_t segment = 0; segment + 1 < route.size(); ++segment) {
                    if (!audit_segment_hits_box(route[segment], route[segment + 1], box)) continue;
                    const auto label = sub.label.value_or(sub.name);
                    throw std::runtime_error(
                        chip_name + ": wire " + std::to_string(wire_index) + " crosses " + label +
                        " at segment " + std::to_string(segment));
                }
            }
        }
    }
}

void audit_functional_cpu_layout(const std::filesystem::path& project_dir) {
    const auto project=dls::Project::load(project_dir);
    const std::array<std::string,7> order{{
        "FRONT END", "DECODE / CONTROL", "RENAME / DISPATCH", "ISSUE / READ",
        "EXECUTE / BYPASS", "MEMORY", "COMMIT / STATE"
    }};
    std::unordered_map<std::string,int> rank;
    for(std::size_t i=0;i<order.size();++i) rank[order[i]]=static_cast<int>(i);
    std::unordered_map<std::string,std::tuple<std::string,float,float>> semantic_locations;

    for(const auto& name:project.chips().names()) {
        if(!name.starts_with("CPU-")) continue;
        const auto* chip=project.chips().find(name);
        require(chip!=nullptr,"missing CPU during functional layout audit: "+name);
        std::unordered_map<std::string,float> group_x;
        for(const auto& sub:chip->subchips) {
            require(sub.group.has_value() && !sub.group->empty(),name+": component without functional group");
            require(rank.contains(*sub.group),name+": unknown functional group "+*sub.group);
            if(const auto it=group_x.find(*sub.group);it==group_x.end()) group_x[*sub.group]=sub.position.x;
            else require(std::abs(it->second-sub.position.x)<1e-4F,name+": group column is not vertically aligned: "+*sub.group);

            if(sub.semantic_id) {
                const auto& sid=*sub.semantic_id;
                if(const auto it=semantic_locations.find(sid);it==semantic_locations.end()) {
                    semantic_locations.emplace(sid,std::tuple{*sub.group,sub.position.x,sub.position.y});
                } else {
                    require(std::get<0>(it->second)==*sub.group,name+": semantic role moved between functional groups: "+sid);
                    require(std::abs(std::get<1>(it->second)-sub.position.x)<1e-4F,name+": semantic role moved horizontally across stages: "+sid);
                    require(std::abs(std::get<2>(it->second)-sub.position.y)<1e-4F,name+": semantic role moved vertically across stages: "+sid);
                }
            }
        }
        std::vector<std::pair<int,float>> active;
        for(const auto& [group,x]:group_x) active.push_back({rank.at(group),x});
        std::sort(active.begin(),active.end());
        std::optional<float> previous_x;
        for(const auto& [group_rank,x]:active) {
            (void)group_rank;
            if(previous_x) require(x>*previous_x,"functional columns are not left-to-right");
            previous_x=x;
        }
    }
}

void audit_nested_semantic_hit_testing(const std::filesystem::path& project_dir) {
    CountingRenderDevice device;
    auto project=dls::Project::load(project_dir);
    dls::app::Editor editor(nullptr,std::move(project),"FOUNDATION-13-ADD8",device);
    editor.render_snapshot_zoomed(1600,1000,50.0F);

    int deepest=-1;
    // Scan only the canvas; this deliberately goes through the same recursive
    // semantic-zoom picking path used by RMB in the interactive editor.
    for(int y=110;y<910;y+=8) {
        for(int x=250;x<1220;x+=8) {
            deepest=std::max(deepest,editor.test_hit_hierarchy_depth(static_cast<float>(x),static_cast<float>(y)));
        }
    }
    require(deepest>=2,"semantic zoom renders descendants but recursive RMB hit-testing did not reach depth 2");
}

void audit_visible_wire_tracks(const std::filesystem::path& project_dir) {
    dls::app::SoftwareRenderDevice device;
    auto project=dls::Project::load(project_dir);
    const auto names=project.chips().names();
    dls::app::Editor editor(nullptr,std::move(project),"FOUNDATION-00-NAND",device);
    for(const auto& name:names) {
        const auto counts=editor.test_visible_wire_overlap_counts(name);
        require(counts[0]==0,"independent wire tracks overlap in "+name);
    }
}

void audit_execution_badges() {
    dls::CpuExecution pipeline(dls::ArchitectureKind::Pipeline5,dls::default_demo_program());
    for(int i=0;i<12;++i) pipeline.cycle();
    require(!pipeline.probe_hex_text("PC").empty(),"PC hex badge must be available");
    require(!pipeline.probe_hex_text("A REG").empty(),"A register hex badge must be available");
    require(!pipeline.probe_hex_text("IF/ID").empty(),"pipeline register hex badge must be available once filled");
}

}

int main(int argc,char** argv) {
    try {
        const std::filesystem::path project_dir=DLS_TEST_PROJECT_DIR;
        const std::filesystem::path out_dir=argc>=2?argv[1]:std::filesystem::path{"render-artifacts"};
        std::filesystem::create_directories(out_dir);
        const std::string mode=argc>=3?argv[2]:"full";

        auto run_audits=[&] {
            audit_layouts();
            audit_unicode_text();
            audit_saved_geometry_and_hardwired_stage(project_dir);
            audit_saved_wire_route_is_render_route(project_dir);
            audit_project_save_fidelity(project_dir);
            audit_no_component_symbol_overlaps(project_dir);
            audit_no_wire_component_intersections(project_dir);
            audit_functional_cpu_layout(project_dir);
            audit_project_runtime(project_dir);
            audit_foundation_math(project_dir);
            audit_help_close(project_dir);
            audit_sidebar_scroll_bounds(project_dir);
            audit_semantic_transition_phases();
            audit_semantic_zoom_budget(project_dir);
            audit_comparison_semantic_zoom(project_dir);
            audit_independent_comparison_cameras(project_dir);
            audit_architecture_diff_semantics(project_dir);
            audit_persistent_board_skeleton(project_dir);
            audit_nested_semantic_hit_testing(project_dir);
            audit_visible_wire_tracks(project_dir);
            audit_execution_badges();
        };
        if(mode=="audit-only") {
            run_audits();
            std::cout << "render/layout audits passed\n";
            return 0;
        }
        if(mode=="reverse-only") {
            render_selected_comparison(project_dir,out_dir,"CPU-04-MICROCODED",16,4,"reverse",1920,1080);
            std::cout << "reverse comparison snapshot rendered\n";
            return 0;
        }
        if(mode=="tail-only") {
            render_selected_comparison(project_dir,out_dir,"BOARD-10-BRANCH-PREDICTION",9,10,"persistent-board",1920,1080,1.5F);
            render_selected_comparison(project_dir,out_dir,"CPU-16-ROB-RETIREMENT",4,16,"arbitrary",1920,1080);
            render_selected_comparison(project_dir,out_dir,"CPU-04-MICROCODED",16,4,"reverse",1920,1080);
            std::cout << "final three full-suite snapshots rendered\n";
            return 0;
        }
        if(mode=="ui-proof") {
            render_one(project_dir,out_dir,"BOARD-01-LITERAL-FDE",900,600);
            render_one(project_dir,out_dir,"BOARD-01-LITERAL-FDE",1024,768,true);
            render_one(project_dir,out_dir,"BOARD-16-ROB-RETIREMENT",1440,900);
            render_one(project_dir,out_dir,"BOARD-16-ROB-RETIREMENT",1920,1080);
            render_one(project_dir,out_dir,"E-CAP-DATA-RAM256X8",1920,1080);
            render_selected_comparison(project_dir,out_dir,"CPU-10-BRANCH-PREDICTION",9,10,"labels",1920,1080);
            std::cout << "responsive UI snapshots rendered\n";
            return 0;
        }
        if(mode=="multicpu-proof") {
            render_one(project_dir,out_dir,"MBOARD-01-DUAL-PRIVATE",1600,900);
            render_one(project_dir,out_dir,"MBOARD-02-SHARED-FIXED",1600,900);
            render_one(project_dir,out_dir,"MBOARD-03-SHARED-ROUND-ROBIN",1600,900);
            render_one(project_dir,out_dir,"MBOARD-04-TWO-BANK",1600,900);
            std::cout << "multicpu evolution snapshots rendered\n";
            return 0;
        }
        if(mode=="proof") {
            render_one(project_dir,out_dir,"E-CAPCELL1",1280,800);
            render_one(project_dir,out_dir,"E-CAPWORD4",1440,900);
            render_one(project_dir,out_dir,"E-RAM4X4",1600,1000);
            render_one(project_dir,out_dir,"E-CAP-DATA-RAM256X8",1920,1080);
            render_one(project_dir,out_dir,"BOARD-16-ROB-RETIREMENT",1920,1080);
            render_one(project_dir,out_dir,"CPU-01-LITERAL-FDE",1600,900);
            render_one(project_dir,out_dir,"CPU-03-HARDWIRED-CONTROL",1920,1080);
            render_one(project_dir,out_dir,"BOARD-03-HARDWIRED-CONTROL",1920,1080);
            render_one(project_dir,out_dir,"E-DEC16",1920,1080);
            render_one(project_dir,out_dir,"CPU-04-MICROCODED",1600,900);
            render_one(project_dir,out_dir,"CPU-07-PIPELINE5",1600,900);
            render_one(project_dir,out_dir,"CPU-11-SUPERSCALAR2",1600,900);
            render_one(project_dir,out_dir,"CPU-13-REGISTER-RENAMING",1600,900);
            render_one(project_dir,out_dir,"CPU-16-ROB-RETIREMENT",1920,1080);
            render_selected_comparison(project_dir,out_dir,"CPU-10-BRANCH-PREDICTION",9,10,"functional-groups",1920,1080);
            render_selected_comparison(project_dir,out_dir,"CPU-16-ROB-RETIREMENT",13,16,"functional-groups",1920,1080);
            render_selected_comparison(project_dir,out_dir,"BOARD-10-BRANCH-PREDICTION",9,10,"persistent-board",1920,1080);
            std::cout << "proof snapshots rendered\n";
            return 0;
        }

        std::cerr << "BEGIN audit_layouts\n";
        audit_layouts();
        std::cerr << "BEGIN audit_unicode_text\n";
        audit_unicode_text();
        std::cerr << "BEGIN audit_saved_geometry_and_hardwired_stage\n";
        audit_saved_geometry_and_hardwired_stage(project_dir);
        std::cerr << "BEGIN audit_saved_wire_route_is_render_route\n";
        audit_saved_wire_route_is_render_route(project_dir);
        std::cerr << "BEGIN audit_project_save_fidelity\n";
        audit_project_save_fidelity(project_dir);
        std::cerr << "BEGIN audit_no_component_symbol_overlaps\n";
        audit_no_component_symbol_overlaps(project_dir);
        std::cerr << "BEGIN audit_no_wire_component_intersections\n";
        audit_no_wire_component_intersections(project_dir);
        audit_functional_cpu_layout(project_dir);
        std::cerr << "BEGIN audit_project_runtime\n";
        audit_project_runtime(project_dir);
        std::cerr << "BEGIN audit_foundation_math\n";
        audit_foundation_math(project_dir);
        std::cerr << "BEGIN audit_semantic_zoom_budget\n";
        audit_help_close(project_dir);
        audit_sidebar_scroll_bounds(project_dir);
        audit_semantic_transition_phases();
        audit_semantic_zoom_budget(project_dir);
        std::cerr << "BEGIN audit_comparison_semantic_zoom\n";
        audit_comparison_semantic_zoom(project_dir);
        std::cerr << "BEGIN audit_independent_comparison_cameras\n";
        audit_independent_comparison_cameras(project_dir);
        std::cerr << "BEGIN audit_architecture_diff_semantics\n";
        audit_architecture_diff_semantics(project_dir);
        std::cerr << "BEGIN audit_persistent_board_skeleton\n";
        audit_persistent_board_skeleton(project_dir);
        std::cerr << "BEGIN audit_nested_semantic_hit_testing\n";
        audit_nested_semantic_hit_testing(project_dir);
        std::cerr << "BEGIN audit_visible_wire_tracks\n";
        audit_visible_wire_tracks(project_dir);
        std::cerr << "BEGIN audit_execution_badges\n";
        audit_execution_badges();
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"FOUNDATION-05-MUX",1280,800);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"E-MUX1",1440,900);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"FOUNDATION-13-ADD8",1280,800);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"E-ADD8",1600,1000);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"FOUNDATION-19-RAM4x4",1280,800);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"E-RAM4X4",1600,1000);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"FOUNDATION-20-ALU4",1280,800);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"E-ALU4",1600,1000);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"BOARD-01-LITERAL-FDE",900,600);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"BOARD-01-LITERAL-FDE",1024,640);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"BOARD-01-LITERAL-FDE",1024,768);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"BOARD-07-PIPELINE5",1280,720);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"BOARD-11-SUPERSCALAR2",1440,900);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"BOARD-16-ROB-RETIREMENT",1920,1080);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"MBOARD-01-DUAL-PRIVATE",1600,900);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"MBOARD-04-TWO-BANK",1600,900);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"CPU-16-ROB-RETIREMENT",1920,1080);
        std::cerr << "BEGIN render_one\n";
        render_one(project_dir,out_dir,"BOARD-01-LITERAL-FDE",1024,768,true);
        std::cerr << "BEGIN render_zoomed\n";
        render_zoomed(project_dir,out_dir,"FOUNDATION-05-MUX",1440,900,3.0F);
        std::cerr << "BEGIN render_zoomed\n";
        render_zoomed(project_dir,out_dir,"FOUNDATION-13-ADD8",1600,1000,12.0F);
        std::cerr << "BEGIN render_zoomed\n";
        render_zoomed(project_dir,out_dir,"CPU-07-PIPELINE5",1600,1000,3.0F);
        std::cerr << "BEGIN render_comparison\n";
        render_comparison(project_dir,out_dir,"CPU-07-PIPELINE5",1600,1000);
        std::cerr << "BEGIN render_comparison\n";
        render_comparison(project_dir,out_dir,"CPU-10-BRANCH-PREDICTION",1600,1000);
        std::cerr << "BEGIN render_comparison_zoomed\n";
        render_comparison_zoomed(project_dir,out_dir,"CPU-10-BRANCH-PREDICTION",1600,1000,5.0F);
        std::cerr << "BEGIN render_comparison\n";
        render_comparison(project_dir,out_dir,"CPU-16-ROB-RETIREMENT",1920,1080);
        std::cerr << "BEGIN render_comparison_independent\n";
        render_comparison_independent_cameras(project_dir,out_dir,"CPU-16-ROB-RETIREMENT",1920,1080);
        std::cerr << "BEGIN render_selected_comparison\n";
        render_selected_comparison(project_dir,out_dir,"CPU-10-BRANCH-PREDICTION",9,10,"cumulative",1920,1080,1.8F);
        std::cerr << "BEGIN render_selected_comparison\n";
        render_selected_comparison(project_dir,out_dir,"BOARD-10-BRANCH-PREDICTION",9,10,"persistent-board",1920,1080,1.5F);
        std::cerr << "BEGIN render_selected_comparison\n";
        render_selected_comparison(project_dir,out_dir,"CPU-16-ROB-RETIREMENT",4,16,"arbitrary",1920,1080);
        std::cerr << "BEGIN render_selected_comparison\n";
        render_selected_comparison(project_dir,out_dir,"CPU-04-MICROCODED",16,4,"reverse",1920,1080);

        std::ofstream manifest(out_dir/"manifest.txt");
        manifest << "Headless UI snapshots generated without a GLFW window or OpenGL context.\n"
                 << "Layout audit: PASS (including zero same-level component overlap, zero wire/component intersections, and separated independent wire tracks)\n"
                 << "Foundation algebra audit: PASS\n"
                 << "Snapshots: 27 (including semantic-depth zoom, arbitrary/reverse architecture comparison, persistent board skeleton, and independent split cameras)\n";
        std::cout << "render/layout tests passed; artifacts: " << out_dir << '\n';
        return 0;
    } catch(const std::exception& e) {
        std::cerr << "render/layout tests failed: " << e.what() << '\n';
        return 1;
    }
}
