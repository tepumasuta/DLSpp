#include "editor.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dls::app {
namespace {
constexpr UiColor rgb8(unsigned value, float alpha=1.0F) {
    return {
        static_cast<float>((value>>16U)&0xffU)/255.0F,
        static_cast<float>((value>>8U)&0xffU)/255.0F,
        static_cast<float>(value&0xffU)/255.0F,
        alpha,
    };
}

constexpr UiColor background=rgb8(0x282828);
constexpr UiColor panel=rgb8(0x303030,0.98F);
constexpr UiColor panel_border=rgb8(0x505050);
constexpr UiColor text_primary=rgb8(0xf2f2f2);
constexpr UiColor text_dim=rgb8(0xc0c0c0);
constexpr UiColor accent=rgb8(0xffff55);
constexpr UiColor wire_low=rgb8(0xb8b8b8);
constexpr UiColor wire_shadow=rgb8(0x181818);
constexpr UiColor chip_base=rgb8(0x333333);

UiColor to_ui(Color c, float alpha = 1.0F) {
    constexpr float authored_weight=0.42F;
    return {
        chip_base.r+(std::clamp(c.r,0.0F,1.0F)-chip_base.r)*authored_weight,
        chip_base.g+(std::clamp(c.g,0.0F,1.0F)-chip_base.g)*authored_weight,
        chip_base.b+(std::clamp(c.b,0.0F,1.0F)-chip_base.b)*authored_weight,
        std::clamp(c.a*alpha,0.0F,1.0F),
    };
}

void draw_wire_segment(Renderer2D& renderer, Vec2 a, Vec2 b, float width, UiColor colour) {
    renderer.line(a.x,a.y,b.x,b.y,width+2.2F,wire_shadow);
    renderer.line(a.x,a.y,b.x,b.y,width,colour);
}
float fitted_scale(Renderer2D& r, std::string_view text, float max_width, float preferred) {
    const float w=r.text_width(text,preferred);
    if(w<=max_width || w<=0.0F) return preferred;
    return std::max(0.65F,preferred*max_width/w);
}
}

Editor::Editor(GLFWwindow* window, Project project, std::string initial_chip, RenderDevice& render_device)
    : window_(window), project_(std::move(project)), renderer_(render_device) {
    if(initial_chip.empty()) {
        if(const auto& names=project_.description().custom_chip_names; !names.empty()) initial_chip=names.front();
    }
    current_chip_name_=std::move(initial_chip);
    chip_=project_.chips().find(current_chip_name_);
    if(!chip_) throw std::runtime_error("chip not found: "+current_chip_name_);
}

void Editor::on_scroll(double yoffset) { scroll_delta_+=yoffset; }

const ChipDescription* Editor::type_description(std::string_view name) const {
    if(const auto* custom=project_.chips().find(name)) return custom;
    static thread_local std::optional<ChipDescription> builtin;
    builtin=builtin_description(name);
    return builtin ? &*builtin : nullptr;
}

Vec2 Editor::world_to_screen(Vec2 world) const {
    int w=1,h=1; glfwGetFramebufferSize(window_,&w,&h);
    return {w*0.5F+(world.x-camera_.x)*camera_.zoom,
            h*0.5F-(world.y-camera_.y)*camera_.zoom};
}

Vec2 Editor::pin_world(PinAddress address) const {
    for(const auto& p:chip_->input_pins) if(p.id==address.pin_owner_id) return p.position;
    for(const auto& p:chip_->output_pins) if(p.id==address.pin_owner_id) return p.position;
    const auto it=std::find_if(chip_->subchips.begin(),chip_->subchips.end(),[&](const auto& s){return s.id==address.pin_owner_id;});
    if(it==chip_->subchips.end()) return {};
    const auto* type=type_description(it->name);
    if(!type) return it->position;
    auto find_pin=[&](const auto& pins)->const PinDescription* {
        const auto p=std::find_if(pins.begin(),pins.end(),[&](const auto& x){return x.id==address.pin_id;});
        if(p!=pins.end()) return &*p;
        if(address.pin_id>=0 && static_cast<std::size_t>(address.pin_id)<pins.size()) return &pins[static_cast<std::size_t>(address.pin_id)];
        return nullptr;
    };
    if(const auto* p=find_pin(type->input_pins)) return {it->position.x+p->position.x,it->position.y+p->position.y};
    if(const auto* p=find_pin(type->output_pins)) return {it->position.x+p->position.x,it->position.y+p->position.y};
    return it->position;
}

void Editor::draw_grid(int width,int height) {
    const float spacing=std::max(16.0F,camera_.zoom);
    const float ox=std::fmod(width*0.5F-camera_.x*camera_.zoom,spacing);
    const float oy=std::fmod(height*0.5F+camera_.y*camera_.zoom,spacing);
    for(float x=ox;x<width;x+=spacing) renderer_.line(x,0,x,static_cast<float>(height),1,rgb8(0x333333));
    for(float y=oy;y<height;y+=spacing) renderer_.line(0,y,static_cast<float>(width),y,1,rgb8(0x333333));
}

void Editor::draw_wire(const WireDescription& wire) {
    std::vector<Vec2> points;
    points.push_back(pin_world(wire.source));
    for(auto p:wire.points) points.push_back(p);
    points.push_back(pin_world(wire.target));
    for(std::size_t i=1;i<points.size();++i) {
        const auto a=world_to_screen(points[i-1]); const auto b=world_to_screen(points[i]);
        draw_wire_segment(renderer_,a,b,2.2F,wire_low);
    }
}

void Editor::draw_subchip(const SubChipDescription& sub) {
    const auto* type=type_description(sub.name);
    const Vec2 size=type?type->size:Vec2{2,1.4F};
    const auto center=world_to_screen(sub.position);
    const float w=std::max(48.0F,size.x*camera_.zoom);
    const float h=std::max(34.0F,size.y*camera_.zoom);
    const Color c=sub.colour_override.value_or(type?type->colour:Color{0.18F,0.22F,0.28F,1});
    renderer_.rounded_rect(center.x-w*0.5F,center.y-h*0.5F,w,h,8,to_ui(c));
    renderer_.rounded_rect_outline(center.x-w*0.5F,center.y-h*0.5F,w,h,8,1.5F,panel_border);
    const std::string label=sub.label.value_or(type && !type->short_name.empty()?type->short_name:sub.name);
    const float scale=fitted_scale(renderer_,label,w-12,1.0F);
    const float tw=renderer_.text_width(label,scale);
    const float th=renderer_.text_height(scale);
    renderer_.text(center.x-tw*0.5F,center.y-th*0.5F,label,scale,text_primary);
}

void Editor::draw_root_pin(const PinDescription& pin) {
    const auto p=world_to_screen(pin.position);
    renderer_.circle(p.x,p.y,5,accent);
    const float s=0.85F;
    const float tw=renderer_.text_width(pin.name,s);
    const float x=pin.direction==PinDirection::Input ? p.x+9 : p.x-9-tw;
    renderer_.text(x,p.y-renderer_.text_height(s)*0.5F,pin.name,s,text_dim);
}

void Editor::draw() {
    int width=1,height=1; glfwGetFramebufferSize(window_,&width,&height);
    renderer_.begin(width,height);
    draw_grid(width,height);
    for(const auto& wire:chip_->wires) draw_wire(wire);
    for(const auto& sub:chip_->subchips) draw_subchip(sub);
    for(const auto& pin:chip_->input_pins) draw_root_pin(pin);
    for(const auto& pin:chip_->output_pins) draw_root_pin(pin);

    renderer_.rect(0,0,static_cast<float>(width),52,panel);
    renderer_.text(18,17,"DLS++",1.15F,text_primary);
    const std::string title=chip_->short_name.empty()?chip_->name:chip_->short_name;
    renderer_.text(112,18,title,1.0F,accent);
    renderer_.flush();
}

void Editor::frame(double) {
    glfwGetCursorPos(window_,&cursor_x_,&cursor_y_);
    const bool mmb=glfwGetMouseButton(window_,GLFW_MOUSE_BUTTON_MIDDLE)==GLFW_PRESS;
    if(mmb && previous_mmb_) {
        camera_.x-=static_cast<float>(cursor_x_-previous_cursor_x_)/camera_.zoom;
        camera_.y+=static_cast<float>(cursor_y_-previous_cursor_y_)/camera_.zoom;
    }
    if(scroll_delta_!=0) {
        camera_.zoom=std::clamp(camera_.zoom*std::pow(1.12F,static_cast<float>(scroll_delta_)),18.0F,220.0F);
        scroll_delta_=0;
    }
    previous_mmb_=mmb;
    previous_cursor_x_=cursor_x_; previous_cursor_y_=cursor_y_;
    draw();
}

} // namespace dls::app
