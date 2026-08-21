#pragma once

#include "dls/project.hpp"
#include "dls/execution.hpp"
#include "dls/multicpu_execution.hpp"
#include "dls/simulator.hpp"
#include "renderer.hpp"
#include "render_device.hpp"
#include "editor_layout.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <utility>
#include <array>

struct GLFWwindow;

namespace dls::app {

class Editor {
public:
    Editor(GLFWwindow* window, Project project, std::string initial_chip, RenderDevice& render_device);

    // Renders the real editor view through any RenderDevice without creating a window.
    // Used by snapshot tests with SoftwareRenderDevice.
    void render_snapshot(int width, int height, bool show_help = false);
    void render_snapshot_zoomed(int width, int height, float zoom_multiplier);
    void render_snapshot_comparison(int width, int height);
    void render_snapshot_comparison_zoomed(int width, int height, float zoom_multiplier);
#ifdef DLS_HEADLESS_EDITOR
    [[nodiscard]] int test_hit_hierarchy_depth(float x, float y) const;
    void test_scale_comparison_camera(bool current_side, float multiplier);
    void test_pan_comparison_camera(bool current_side, float dx, float dy);
    [[nodiscard]] std::pair<float,float> test_comparison_camera_zooms() const;
    [[nodiscard]] std::array<float,4> test_comparison_camera_centers() const;
    void test_set_comparison_architectures(int left, int right);
    [[nodiscard]] std::pair<int,int> test_comparison_architectures() const;
    [[nodiscard]] std::array<int,4> test_comparison_diff_counts() const;
    [[nodiscard]] std::array<int,3> test_comparison_wire_diff_counts() const;
    [[nodiscard]] int test_comparison_max_depth_drawn() const;
    void test_redraw_without_overlays();
    [[nodiscard]] std::vector<Vec2> test_saved_wire_route(std::size_t index) const;
    [[nodiscard]] std::array<int,2> test_visible_wire_overlap_counts(std::string_view chip_name) const;
    void test_set_help_visible(bool visible);
    [[nodiscard]] bool test_help_visible() const;
    void test_click_ui(float x, float y);
    void test_set_sidebar_scroll(float value);
    [[nodiscard]] float test_sidebar_scroll() const;
    [[nodiscard]] float test_sidebar_scroll_limit() const;
    [[nodiscard]] static std::array<float,3> test_semantic_transition(float screen_extent, int depth=0, float viewport_extent=756.0F);
#endif

    void frame(double dt);
    void on_char(unsigned int codepoint);
    void on_scroll(double yoffset);

private:
    enum class Mode { Explore, Move, Wire };

    struct Camera { float x{}, y{}, zoom{55.0F}; };
    struct HierarchySelection {
        std::vector<int> parent_path;
        int subchip_id{};
        friend bool operator==(const HierarchySelection&, const HierarchySelection&) = default;
    };
    enum class DiffKind { Retained, Added, Removed, Changed };
    struct PinHit {
        PinAddress address{};
        Vec2 world{};
        int bit_count{1};
        int colour{};
        bool source{};
        bool root{};
        std::string label;
    };

    GLFWwindow* window_{};
    Project project_;
    std::string current_chip_name_;
    ChipDescription* chip_{};
    std::unique_ptr<Simulator> simulator_;
    ProgramImage program_{default_demo_program()};
    std::array<ProgramImage,MulticpuExecution::core_count> multicpu_programs_{
        default_demo_program(),default_demo_program()};
    std::optional<CpuExecution> execution_;
    std::optional<MulticpuExecution> multicpu_execution_;
    bool comparison_mode_{};
    std::optional<CpuExecution> comparison_previous_;
    std::optional<CpuExecution> comparison_current_;
    Camera comparison_previous_camera_{};
    Camera comparison_current_camera_{};
    bool comparison_cameras_linked_{false};
    int comparison_max_depth_drawn_{};
    double clock_accumulator_{};
    double auto_clock_hz_{2.0};
    Renderer2D renderer_;
    mutable std::unordered_map<std::string, ChipDescription> builtin_type_cache_;
    Camera camera_;

    int width_{1440};
    int height_{900};
    int windowed_x_{100};
    int windowed_y_{100};
    int windowed_width_{1440};
    int windowed_height_{900};
    bool running_{true};
    bool show_grid_{true};
    bool semantic_zoom_{true};
    int semantic_max_depth_{};
    bool palette_open_{};
    bool show_help_{true};
    bool foundations_expanded_{true};
    bool cpu_views_expanded_{};
    bool building_blocks_expanded_{};
    Mode mode_{Mode::Explore};

    std::string palette_query_;
    int palette_index_{};
    std::vector<std::string> palette_items_;
    std::optional<Vec2> palette_place_world_;

    std::vector<std::string> navigation_stack_;
    std::optional<int> selected_subchip_;
    std::optional<HierarchySelection> selected_hierarchy_;
    std::optional<PinHit> selected_pin_;
    std::optional<PinHit> hovered_pin_;
    std::optional<int> dragging_subchip_;
    Vec2 drag_offset_{};
    std::optional<PinHit> pending_pin_;

    double scroll_delta_{};
    float sidebar_scroll_{};
    double accumulator_{};
    double cursor_x_{};
    double cursor_y_{};
    double previous_cursor_x_{};
    double previous_cursor_y_{};
    bool previous_lmb_{};
    bool previous_rmb_{};
    bool previous_mmb_{};
    bool previous_space_{};
    bool previous_period_{};
    bool previous_comma_{};
    bool previous_slash_{};
    bool previous_r_{};
    bool previous_p_{};
    bool previous_a_{};
    bool previous_f_{};
    bool previous_home_{};
    bool previous_g_{};
    bool previous_h_{};
    bool previous_e_{};
    bool previous_m_{};
    bool previous_w_{};
    bool previous_delete_{};
    bool previous_backspace_{};
    bool previous_enter_{};
    bool previous_up_{};
    bool previous_down_{};
    bool previous_escape_{};
    bool previous_s_{};
    bool previous_z_{};
    bool previous_c_{};
    double last_click_time_{-1.0};
    std::optional<int> last_clicked_subchip_;
    std::optional<HierarchySelection> last_clicked_hierarchy_;
    std::string status_;
    double status_until_{};
    double now_{};

    void switch_chip(std::string name, bool push_current);
    void rebuild_simulator();
    void rebuild_execution();
    void half_clock();
    void cycle_clock();
    void instruction_clock();
    void reset_execution();
    [[nodiscard]] std::optional<int> root_clock_pin() const;
    void update_input(double dt);
    void update_simulation(double dt);
    void draw();
    void draw_grid();
    void draw_wires();
    void draw_subchips();
    void draw_removed_architecture_badges();
    void draw_hierarchy(const ChipDescription& circuit, Vec2 origin, float scale,
                        std::vector<int>& instance_path, float alpha, int depth);
    void draw_comparison();
    void draw_comparison_chip(const ChipDescription& circuit, const CpuExecution& execution,
                              const ChipDescription* comparison_peer,
                              UiRect viewport, bool current_side, const Camera& camera);
    void draw_comparison_hierarchy(const ChipDescription& circuit, const CpuExecution& execution,
                                   const ChipDescription* comparison_peer, bool current_side,
                                   UiRect canvas, const Camera& camera, Vec2 origin, float scale,
                                   float alpha, int depth, int maximum_depth, bool compare_level);
    [[nodiscard]] Vec2 hierarchy_address_world(const ChipDescription& circuit, PinAddress address, Vec2 origin, float scale) const;
    [[nodiscard]] std::vector<Vec2> wire_route_world(const ChipDescription& circuit, const WireDescription& wire, Vec2 origin, float scale) const;
    void draw_root_pins();
    void draw_topbar();
    void draw_sidebar();
    void draw_inspector();
    void draw_statusbar();
    void draw_palette();
    void draw_help();
    void draw_hover_tooltip();

    [[nodiscard]] Vec2 world_to_screen(Vec2 world) const;
    [[nodiscard]] Vec2 screen_to_world(Vec2 screen) const;
    [[nodiscard]] bool in_workspace(Vec2 screen) const;
    [[nodiscard]] const ChipDescription* type_description(std::string_view name) const;
    [[nodiscard]] std::array<float,4> circuit_bounds(const ChipDescription& chip) const;
    [[nodiscard]] std::vector<PinHit> collect_pins() const;
    [[nodiscard]] std::optional<PinHit> hit_pin(Vec2 screen, float radius_px = 10.0F) const;
    [[nodiscard]] std::optional<int> hit_subchip(Vec2 screen) const;
    [[nodiscard]] std::optional<HierarchySelection> hit_hierarchy_subchip(Vec2 screen) const;
    [[nodiscard]] std::optional<HierarchySelection> hit_hierarchy_subchip(
        const ChipDescription& circuit, Vec2 origin, float scale, std::vector<int>& instance_path,
        float alpha, int depth, Vec2 screen) const;
    [[nodiscard]] Vec2 address_world(PinAddress address) const;
    [[nodiscard]] UiColor signal_color(const SignalValue& signal) const;
    [[nodiscard]] std::optional<SignalValue> model_signal_for_name(std::string_view name, int width) const;
    [[nodiscard]] std::optional<SignalValue> model_signal_for_address(PinAddress address) const;
    [[nodiscard]] std::string format_signal(const SignalValue& signal) const;
    [[nodiscard]] std::string format_pin_signal(const PinHit& pin) const;
    [[nodiscard]] std::string register_value_text(const ChipDescription& circuit,
                                                  const SubChipDescription& sub,
                                                  const ChipDescription& type,
                                                  const std::vector<int>& instance_path) const;
    [[nodiscard]] const SubChipDescription* resolve_selection(const HierarchySelection& selection,
                                                              const ChipDescription** parent = nullptr) const;
    [[nodiscard]] const ChipDescription* architecture_chip(ArchitectureKind kind) const;
    [[nodiscard]] const ChipDescription* architecture_board(ArchitectureKind kind) const;
    [[nodiscard]] const ChipDescription* architecture_view(ArchitectureKind kind, bool board_view) const;
    [[nodiscard]] const ChipDescription* architecture_peer(ArchitectureKind kind, std::string_view current_name) const;
    [[nodiscard]] DiffKind difference_kind(const SubChipDescription& sub,
                                           const ChipDescription& other,
                                           bool current_side) const;
    [[nodiscard]] std::string semantic_endpoint(const ChipDescription& circuit, PinAddress address) const;
    [[nodiscard]] std::string semantic_wire_identity(const ChipDescription& circuit, const WireDescription& wire) const;
    [[nodiscard]] bool has_semantic_wire(const ChipDescription& circuit, std::string_view identity) const;

    bool handle_ui_click(Vec2 screen);
    bool handle_palette_click(Vec2 screen);
    bool handle_comparison_click(Vec2 screen);
    void enter_mode(Mode mode);
    void open_palette();
    void open_selected_custom_chip();
    void toggle_comparison();
    void comparison_half(bool previous, bool current);
    void comparison_cycle(bool previous, bool current);
    void comparison_reset();
    void comparison_fit();
    void comparison_shift(bool left_side, int delta);
    void comparison_swap();
    void fit_comparison_camera(const ChipDescription& circuit, UiRect viewport, Camera& camera) const;
    void begin_or_finish_wire(const PinHit& hit);
    void delete_selected();
    void place_palette_item();
    void update_palette_items();
    [[nodiscard]] float sidebar_max_scroll() const;
    void frame_all();
    void toggle_fullscreen();
    void save_current();
    void set_status(std::string text, double seconds = 2.0);
};

} // namespace dls::app
