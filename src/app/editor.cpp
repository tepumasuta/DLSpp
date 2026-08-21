#include "editor.hpp"
#include "editor_layout.hpp"

#ifndef DLS_HEADLESS_EDITOR
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#ifndef GLFW_KEY_COMMA
#define GLFW_KEY_COMMA 44
#endif
#ifndef GLFW_KEY_SLASH
#define GLFW_KEY_SLASH 47
#endif
#ifndef GLFW_KEY_R
#define GLFW_KEY_R 82
#endif
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <limits>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace dls::app {
namespace {

constexpr float panel_pad = 14.0F;

constexpr UiColor rgb8(unsigned value, float alpha=1.0F) {
    return {
        static_cast<float>((value>>16U)&0xffU)/255.0F,
        static_cast<float>((value>>8U)&0xffU)/255.0F,
        static_cast<float>(value&0xffU)/255.0F,
        alpha,
    };
}

constexpr UiColor background=rgb8(0x282828);
constexpr UiColor panel=rgb8(0x303030,0.99F);
constexpr UiColor panel_alt=rgb8(0x383838);
constexpr UiColor panel_border=rgb8(0x505050);
constexpr UiColor text_primary=rgb8(0xf2f2f2);
constexpr UiColor text_dim=rgb8(0xc0c0c0);
constexpr UiColor text_faint=rgb8(0x8a8a8a);
constexpr UiColor accent=rgb8(0xffff55);
constexpr UiColor accent_soft=rgb8(0x454527);
constexpr UiColor good=rgb8(0x55ff55);
constexpr UiColor danger=rgb8(0xff5555);
constexpr UiColor retained_diff=rgb8(0x55aaff);
constexpr UiColor chip_fill=rgb8(0x333333);
constexpr UiColor chip_border=rgb8(0x666666);
constexpr UiColor selected_border=rgb8(0xffff55);
constexpr UiColor wire_low=rgb8(0xb8b8b8);
constexpr UiColor wire_high=rgb8(0xffff55);
constexpr UiColor wire_disconnected=rgb8(0x666666);
constexpr UiColor wire_contention=rgb8(0xff5555);
constexpr UiColor wire_shadow=rgb8(0x181818);

void draw_wire_segment(Renderer2D& renderer, Vec2 a, Vec2 b, float width, UiColor colour) {
    auto shadow=wire_shadow;
    shadow.a=std::clamp(colour.a*0.82F,0.0F,0.92F);
    renderer.line(a.x,a.y,b.x,b.y,width+2.4F,shadow);
    renderer.line(a.x,a.y,b.x,b.y,width,colour);
}


enum class WireAxis : unsigned char { Horizontal, Vertical, Other };

WireAxis wire_axis(Vec2 a, Vec2 b) {
    if(std::abs(a.y-b.y)<0.01F) return WireAxis::Horizontal;
    if(std::abs(a.x-b.x)<0.01F) return WireAxis::Vertical;
    return WireAxis::Other;
}

struct WireSegmentRef {
    std::size_t wire{};
    std::size_t segment{};
    std::size_t net{};
    WireAxis axis{WireAxis::Other};
    float coordinate{};
    float lo{};
    float hi{};
};

std::vector<std::size_t> wire_net_ids(const ChipDescription& circuit) {
    // A compact disjoint set indexed by every endpoint occurring in the chip.
    std::unordered_map<PinAddress,std::size_t,PinAddressHash> index;
    std::vector<std::size_t> dsu;
    auto intern=[&](PinAddress address) {
        if(const auto it=index.find(address);it!=index.end()) return it->second;
        const auto i=dsu.size();
        index.emplace(address,i);
        dsu.push_back(i);
        return i;
    };
    auto root=[&](std::size_t i) {
        while(dsu[i]!=i) {
            dsu[i]=dsu[dsu[i]];
            i=dsu[i];
        }
        return i;
    };
    auto unite=[&](std::size_t a,std::size_t b) {
        a=root(a); b=root(b);
        if(a!=b) dsu[b]=a;
    };
    for(const auto& wire:circuit.wires) unite(intern(wire.source),intern(wire.target));
    for(std::size_t i=0;i<circuit.wires.size();++i) {
        const auto parent_wire=circuit.wires[i].connected_wire_index;
        if(parent_wire<0 || parent_wire>=static_cast<int>(circuit.wires.size())) continue;
        unite(intern(circuit.wires[i].source),intern(circuit.wires[static_cast<std::size_t>(parent_wire)].source));
    }
    std::unordered_map<std::size_t,std::size_t> compact;
    std::vector<std::size_t> result;
    result.reserve(circuit.wires.size());
    for(const auto& wire:circuit.wires) {
        const auto r=root(intern(wire.source));
        const auto [it,_]=compact.emplace(r,compact.size());
        result.push_back(it->second);
    }
    return result;
}

std::vector<std::vector<float>> wire_track_offsets(
    const std::vector<std::vector<Vec2>>& routes,
    const std::vector<std::size_t>& nets,
    float spacing=3.8F) {
    std::vector<std::vector<float>> offsets;
    offsets.reserve(routes.size());
    std::vector<WireSegmentRef> segments;
    for(std::size_t wire=0;wire<routes.size();++wire) {
        offsets.emplace_back(routes[wire].size()>1?routes[wire].size()-1:0,0.0F);
        for(std::size_t segment=0;segment+1<routes[wire].size();++segment) {
            const auto a=routes[wire][segment], b=routes[wire][segment+1];
            const auto axis=wire_axis(a,b);
            if(axis==WireAxis::Other) continue;
            const bool horizontal=axis==WireAxis::Horizontal;
            const float coordinate=horizontal?(a.y+b.y)*0.5F:(a.x+b.x)*0.5F;
            const float av=horizontal?a.x:a.y, bv=horizontal?b.x:b.y;
            const float lo=std::min(av,bv), hi=std::max(av,bv);
            if(hi-lo<0.05F) continue;
            segments.push_back({wire,segment,wire<nets.size()?nets[wire]:wire,axis,coordinate,lo,hi});
        }
    }

    // Long trunks keep their authored route. Shorter overlapping segments move
    // into the nearest free parallel lane. This is deliberately global rather
    // than grouping exact coordinates: two thick lines a fraction of a pixel
    // apart are still visually the same track.
    std::sort(segments.begin(),segments.end(),[](const auto& a,const auto& b) {
        const float al=a.hi-a.lo, bl=b.hi-b.lo;
        if(al!=bl) return al>bl;
        if(a.axis!=b.axis) return a.axis<b.axis;
        if(a.coordinate!=b.coordinate) return a.coordinate<b.coordinate;
        if(a.lo!=b.lo) return a.lo<b.lo;
        if(a.net!=b.net) return a.net<b.net;
        if(a.wire!=b.wire) return a.wire<b.wire;
        return a.segment<b.segment;
    });

    struct AssignedSegment {
        WireAxis axis{WireAxis::Other};
        std::size_t net{};
        float coordinate{};
        float lo{},hi{};
    };
    std::vector<AssignedSegment> assigned;
    assigned.reserve(segments.size());
    constexpr float longitudinal_epsilon=0.75F;
    constexpr float track_epsilon=0.05F;
    auto overlaps_longitudinally=[&](const WireSegmentRef& segment,const AssignedSegment& other) {
        return std::min(segment.hi,other.hi)-std::max(segment.lo,other.lo)>longitudinal_epsilon;
    };
    auto free_track=[&](const WireSegmentRef& segment,float coordinate) {
        return std::none_of(assigned.begin(),assigned.end(),[&](const AssignedSegment& other) {
            return other.axis==segment.axis && other.net!=segment.net && overlaps_longitudinally(segment,other) &&
                   std::abs(other.coordinate-coordinate)<spacing-track_epsilon;
        });
    };

    for(const auto& segment:segments) {
        std::vector<float> candidates;
        candidates.reserve(72);
        // Reuse a nearby trunk of the same electrical net when it remains safe
        // for this segment's full longitudinal extent.
        for(const auto& other:assigned) {
            if(other.axis!=segment.axis || other.net!=segment.net || !overlaps_longitudinally(segment,other)) continue;
            if(std::abs(other.coordinate-segment.coordinate)<=spacing*1.5F) candidates.push_back(other.coordinate);
        }
        candidates.push_back(segment.coordinate);
        for(int lane=1;lane<=32;++lane) {
            candidates.push_back(segment.coordinate+spacing*static_cast<float>(lane));
            candidates.push_back(segment.coordinate-spacing*static_cast<float>(lane));
        }
        std::sort(candidates.begin(),candidates.end(),[&](float a,float b) {
            const float da=std::abs(a-segment.coordinate), db=std::abs(b-segment.coordinate);
            if(da!=db) return da<db;
            return a<b;
        });
        candidates.erase(std::unique(candidates.begin(),candidates.end(),[](float a,float b){return std::abs(a-b)<0.02F;}),candidates.end());

        float coordinate=segment.coordinate;
        for(const float candidate:candidates) if(free_track(segment,candidate)) { coordinate=candidate; break; }
        offsets[segment.wire][segment.segment]=coordinate-segment.coordinate;
        assigned.push_back({segment.axis,segment.net,coordinate,segment.lo,segment.hi});
    }
    return offsets;
}

void append_wire_point(std::vector<Vec2>& points, Vec2 point) {
    if(!points.empty() && std::abs(points.back().x-point.x)<0.05F && std::abs(points.back().y-point.y)<0.05F) return;
    points.push_back(point);
}

std::vector<Vec2> tracked_wire_route(const std::vector<Vec2>& route, const std::vector<float>& offsets) {
    if(route.size()<2 || offsets.size()+1!=route.size()) return route;
    if(std::all_of(offsets.begin(),offsets.end(),[](float offset){return std::abs(offset)<0.05F;})) return route;

    auto shifted=[&](Vec2 point,std::size_t segment) {
        const auto axis=wire_axis(route[segment],route[segment+1]);
        if(axis==WireAxis::Horizontal) point.y+=offsets[segment];
        else if(axis==WireAxis::Vertical) point.x+=offsets[segment];
        return point;
    };
    auto lead_point=[&](std::size_t segment,bool from_start) {
        const auto a=route[segment], b=route[segment+1];
        const auto axis=wire_axis(a,b);
        const float length=axis==WireAxis::Horizontal?std::abs(b.x-a.x):std::abs(b.y-a.y);
        const float lead=std::min(2.0F,length*0.18F);
        if(axis==WireAxis::Horizontal) {
            const float direction=b.x>=a.x?1.0F:-1.0F;
            return from_start?Vec2{a.x+direction*lead,a.y}:Vec2{b.x-direction*lead,b.y};
        }
        if(axis==WireAxis::Vertical) {
            const float direction=b.y>=a.y?1.0F:-1.0F;
            return from_start?Vec2{a.x,a.y+direction*lead}:Vec2{b.x,b.y-direction*lead};
        }
        return from_start?a:b;
    };

    std::vector<Vec2> out;
    out.reserve(route.size()+4);
    append_wire_point(out,route.front());
    const auto first_lead=lead_point(0,true);
    append_wire_point(out,first_lead);
    append_wire_point(out,shifted(first_lead,0));
    for(std::size_t i=1;i+1<route.size();++i) {
        const auto before=wire_axis(route[i-1],route[i]);
        const auto after=wire_axis(route[i],route[i+1]);
        Vec2 corner=route[i];
        if(before==WireAxis::Horizontal) corner.y+=offsets[i-1];
        else if(before==WireAxis::Vertical) corner.x+=offsets[i-1];
        if(after==WireAxis::Horizontal) corner.y=route[i].y+offsets[i];
        else if(after==WireAxis::Vertical) corner.x=route[i].x+offsets[i];
        append_wire_point(out,corner);
    }
    const auto last_segment=route.size()-2;
    const auto last_lead=lead_point(last_segment,false);
    append_wire_point(out,shifted(last_lead,last_segment));
    append_wire_point(out,last_lead);
    append_wire_point(out,route.back());
    return out;
}

std::vector<std::vector<Vec2>> tracked_wire_routes(
    std::vector<std::vector<Vec2>> routes,
    const std::vector<std::size_t>& nets) {
    for(int pass=0;pass<3;++pass) {
        const auto offsets=wire_track_offsets(routes,nets);
        bool changed=false;
        for(const auto& wire:offsets)
            changed=changed || std::any_of(wire.begin(),wire.end(),[](float offset){return std::abs(offset)>=0.05F;});
        if(!changed) break;
        for(std::size_t i=0;i<routes.size();++i) routes[i]=tracked_wire_route(routes[i],offsets[i]);
    }
    return routes;
}

bool collinear_wire_overlap(Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    const auto aa=wire_axis(a,b), bb=wire_axis(c,d);
    if(aa==WireAxis::Other || aa!=bb) return false;
    if(aa==WireAxis::Horizontal) {
        if(std::abs(a.y-c.y)>0.75F) return false;
        const float overlap=std::min(std::max(a.x,b.x),std::max(c.x,d.x))-
                            std::max(std::min(a.x,b.x),std::min(c.x,d.x));
        // The first/last 2 px portal of a fan-out may lie on a trunk while it
        // leaves the shared endpoint. Longer collinear runs are actual track overlap.
        return overlap>5.0F;
    }
    if(std::abs(a.x-c.x)>0.75F) return false;
    const float overlap=std::min(std::max(a.y,b.y),std::max(c.y,d.y))-
                        std::max(std::min(a.y,b.y),std::min(c.y,d.y));
    return overlap>5.0F;
}

constexpr std::array<UiColor,8> pin_colours = {{
    rgb8(0xff5555), // red
    rgb8(0xffaa55), // orange
    rgb8(0xffff55), // yellow
    rgb8(0x55ff55), // green
    rgb8(0x55ffff), // cyan
    rgb8(0x5555ff), // blue
    rgb8(0xff55ff), // magenta
    rgb8(0xf2f2f2), // white
}};

constexpr std::array<UiColor,8> chip_colour_presets = {{
    rgb8(0x663333),
    rgb8(0x664422),
    rgb8(0x666633),
    rgb8(0x336644),
    rgb8(0x334d66),
    rgb8(0x443366),
    rgb8(0x663355),
    rgb8(0x4a4a4a),
}};

using Rect = UiRect;

Rect palette_bounds(int width, int height) {
    const float w=560.0F;
    const float h=std::min(610.0F,static_cast<float>(height)-120.0F);
    return {(static_cast<float>(width)-w)*0.5F,(static_cast<float>(height)-h)*0.5F,w,h};
}

Rect palette_close_bounds(Rect bounds) {
    return {bounds.x+bounds.w-84.0F,bounds.y+14.0F,68.0F,28.0F};
}

Rect help_bounds(int width, int height) {
    const float w=std::min(660.0F,std::max(420.0F,static_cast<float>(width)-80.0F));
    const float h=std::min(540.0F,std::max(420.0F,static_cast<float>(height)-80.0F));
    return {(static_cast<float>(width)-w)*0.5F,(static_cast<float>(height)-h)*0.5F,w,h};
}

Rect help_close_bounds(Rect bounds) {
    return {bounds.x+bounds.w-112.0F,bounds.y+18.0F,84.0F,30.0F};
}

#ifndef DLS_HEADLESS_EDITOR
bool pressed(GLFWwindow* w, int key) { return glfwGetKey(w,key) == GLFW_PRESS; }
bool mouse_pressed(GLFWwindow* w, int button) { return glfwGetMouseButton(w,button) == GLFW_PRESS; }
#endif

std::string upper(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (const char c : value) {
        result.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    }
    return result;
}

std::string lower(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (const char c : value) {
        result.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return result;
}

bool starts_with_icase(std::string_view value, std::string_view prefix) {
    if (value.size() < prefix.size()) return false;
    for (std::size_t i=0; i<prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(value[i])) != std::tolower(static_cast<unsigned char>(prefix[i]))) return false;
    }
    return true;
}

float distance_sq(Vec2 a, Vec2 b) {
    const float dx=a.x-b.x, dy=a.y-b.y;
    return dx*dx+dy*dy;
}

float smoothstep(float lo, float hi, float x) {
    if (hi <= lo) return x >= hi ? 1.0F : 0.0F;
    const float t=std::clamp((x-lo)/(hi-lo),0.0F,1.0F);
    return t*t*(3.0F-2.0F*t);
}

struct SemanticTransition {
    float shell_fade{};
    float label_fade{};
    float reveal{};
};

SemanticTransition semantic_transition(float screen_extent, int depth, float viewport_extent) {
    const float viewport=std::clamp(viewport_extent,240.0F,1200.0F);
    // Semantic zoom is a cross-fade, not two independent transitions.  The
    // package must remain fully opaque for as long as its internals are fully
    // hidden; once the internals start appearing, the package starts fading by
    // exactly the same amount.  This prevents a translucent-but-empty phase.
    const float progress=depth==0
        ? smoothstep(viewport*0.90F,viewport*1.18F,screen_extent)
        : smoothstep(viewport*0.22F,viewport*0.38F,screen_extent);
    return {
        .shell_fade=progress,
        .label_fade=progress,
        .reveal=progress,
    };
}

constexpr float semantic_alpha_cutoff=0.025F;

SemanticTransition visible_semantic_transition(float screen_extent, int depth, float viewport_extent, float alpha) {
    const auto transition=semantic_transition(screen_extent,depth,viewport_extent);
    if(alpha*transition.reveal<semantic_alpha_cutoff) return {};
    return transition;
}

float editor_workspace_extent(int width, int height) {
    const float workspace_w=std::max(100.0F,static_cast<float>(width)-sidebar_width-inspector_width);
    const float workspace_h=std::max(100.0F,static_cast<float>(height)-topbar_height-statusbar_height);
    return std::min(workspace_w,workspace_h);
}

UiColor with_alpha(UiColor c, float a) { c.a*=std::clamp(a,0.0F,1.0F); return c; }

void draw_button(Renderer2D& r, Rect rect, std::string_view label, bool active=false, bool enabled=true) {
    UiColor fill = active ? accent_soft : panel_alt;
    UiColor border = active ? accent : panel_border;
    UiColor text = enabled ? (active ? accent : text_primary) : text_faint;
    r.rect(rect.x,rect.y,rect.w,rect.h,fill);
    r.rect_outline(rect.x,rect.y,rect.w,rect.h,1.0F,border);
    float scale=0.94F;
    const float natural=std::max(r.text_width(label,scale),1.0F);
    if(natural>rect.w-8.0F) scale=std::max(0.60F,scale*(rect.w-8.0F)/natural);
    const float tw=r.text_width(label,scale);
    const float th=r.text_height(scale);
    r.text(rect.x+(rect.w-tw)*0.5F,rect.y+(rect.h-th)*0.5F,label,scale,text);
}


std::vector<std::string> wrapped_lines(Renderer2D& renderer,
                                       std::string_view text,
                                       float scale,
                                       float max_width,
                                       FontFace face,
                                       std::size_t max_lines=2) {
    std::istringstream words{std::string{text}};
    std::vector<std::string> tokens;
    for (std::string word; words >> word;) tokens.push_back(std::move(word));

    std::vector<std::string> lines;
    std::string current;
    for (std::size_t i=0; i<tokens.size(); ++i) {
        const std::string candidate=current.empty()?tokens[i]:(current+" "+tokens[i]);
        if (current.empty() || renderer.text_width(candidate,scale,face)<=max_width) {
            current=candidate;
            continue;
        }
        if (lines.size()+1<max_lines) {
            lines.push_back(current);
            current=tokens[i];
            continue;
        }

        std::string tail=current;
        for (; i<tokens.size(); ++i) tail+=(tail.empty()?"":" ")+tokens[i];
        while (!tail.empty() && renderer.text_width(tail+"...",scale,face)>max_width) tail.pop_back();
        lines.push_back(tail+"...");
        return lines;
    }
    if (!current.empty()) lines.push_back(current);
    if (lines.empty()) lines.emplace_back(text);
    return lines;
}

std::string fit_text(Renderer2D& renderer, std::string text, float scale, float max_width,
                     FontFace face = FontFace::Ui) {
    if (max_width <= 0.0F) return {};
    if (renderer.text_width(text,scale,face) <= max_width) return text;
    constexpr std::string_view ellipsis="...";
    const float ellipsis_width=renderer.text_width(ellipsis,scale,face);
    if (ellipsis_width>=max_width) return {};
    while(!text.empty() && renderer.text_width(text,scale,face)+ellipsis_width>max_width) text.pop_back();
    while(!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
    return text+std::string(ellipsis);
}

std::string browser_label(const ChipDescription* chip, std::string_view fallback) {
    if(const auto stage=multicpu_stage_from_chip_name(fallback)) {
        switch(*stage) {
            case MulticpuStage::DualPrivateMemory: return "MC-01 Dual private RAM";
            case MulticpuStage::SharedFixedPriority: return "MC-02 Shared / fixed priority";
            case MulticpuStage::SharedRoundRobin: return "MC-03 Shared / round robin";
            case MulticpuStage::SharedBanked: return "MC-04 Two-bank shared RAM";
        }
    }
    if(const auto architecture=architecture_from_chip_name(fallback)) {
        switch(*architecture) {
            case ArchitectureKind::LiteralFde: return "01 Literal F/D/E";
            case ArchitectureKind::Multicycle: return "02 Multicycle";
            case ArchitectureKind::HardwiredControl: return "03 Hardwired control";
            case ArchitectureKind::Microcoded: return "04 Microcoded";
            case ArchitectureKind::InstructionCache: return "05 SRAM I-cache";
            case ArchitectureKind::Pipeline3: return "06 3-stage pipeline";
            case ArchitectureKind::Pipeline5: return "07 5-stage pipeline";
            case ArchitectureKind::HazardDetection: return "08 Interlocks";
            case ArchitectureKind::Forwarding: return "09 Forwarding";
            case ArchitectureKind::BranchPrediction: return "10 Branch prediction";
            case ArchitectureKind::Superscalar2: return "11 2-wide superscalar";
            case ArchitectureKind::MicroOps: return "12 Micro-ops";
            case ArchitectureKind::RegisterRenaming: return "13 Register renaming";
            case ArchitectureKind::OutOfOrder: return "14 Out-of-order issue";
            case ArchitectureKind::MultipleExecutionUnits: return "15 Multiple units + LSQ";
            case ArchitectureKind::ReorderBuffer: return "16 ROB retirement";
        }
    }
    if(chip && !chip->short_name.empty()) return chip->short_name;
    std::string name{fallback};
    for(const std::string_view prefix:{"FOUNDATION-","MBOARD-","BOARD-","CPU-"}) {
        if(starts_with_icase(name,prefix)) {
            name.erase(0,prefix.size());
            std::replace(name.begin(),name.end(),'-',' ');
            return name;
        }
    }
    if(starts_with_icase(name,"E-")) name.erase(0,2);
    std::replace(name.begin(),name.end(),'-',' ');
    return name;
}

std::string compact_role_label(std::string_view role) {
    const auto normalized=upper(role);
    struct Alias { std::string_view full; std::string_view short_name; };
    static constexpr Alias aliases[] = {
        {"DECODE","DEC"},{"EXECUTE","EX"},{"MEMORY","MEM"},{"COMMIT","CMT"},
        {"ROW SELECT","RSEL"},{"ROW BITS","RB"},{"ADDR 7:4 / 3:0","AS"},
        {"REG FILE","RF"},{"NEXT PC","NPC"},{"RAW CMP","RAW"},{"RAW EQ","EQ"},
        {"ISSUEQ","IQ"},{"ISSUE QUEUE","IQ"},{"REGISTER MAP","RMAP"},{"RENAME MAP","RMAP"},
        {"BRANCH PREDICTOR","PRED"},{"PREDICTOR","PRED"},{"TARGET","BTGT"},
        {"MICRO-OP DECODE","UDEC"},{"MICRO-OP BUFFER","UBUF"},{"MICRO-OP SEQUENCER","USEQ"},
    };
    for(const auto& alias:aliases) if(normalized==alias.full) return std::string(alias.short_name);
    if(normalized.size()==6 && normalized.starts_with("ROW L")) return normalized.substr(4);
    if(normalized.size()<=8) return std::string(role);
    std::string initials;
    bool start=true;
    for(const char character:normalized) {
        const auto c=static_cast<unsigned char>(character);
        if(std::isalnum(c)) {
            if(start) initials.push_back(static_cast<char>(c));
            start=false;
        } else start=true;
    }
    return initials.size()>=2 && initials.size()<=6 ? initials : std::string(role);
}

std::string compact_component_name(std::string_view name) {
    // Common names are intentionally short enough to remain readable inside
    // small gate-sized boxes.  Unknown/custom names still get a sensible
    // generic treatment below instead of becoming anonymous.
    struct Alias { std::string_view full; std::string_view compact; };
    static constexpr Alias aliases[] = {
        {"3-STATE BUFFER", "3STATE"},
        {"TRI-STATE BUFFER", "3STATE"},
        {"BUS TERMINUS-1", "BUS1 END"},
        {"BUS TERMINUS-4", "BUS4 END"},
        {"BUS TERMINUS-8", "BUS8 END"},
        {"ROM 256X16", "ROM"},
        {"ROM 256×16", "ROM"},
        {"E-HALFADD", "HADD"},
        {"E-FULLADD", "FADD"},
        {"E-MUX1", "MUX"},
        {"E-MUX4", "MUX4"},
        {"E-MUX8", "MUX8"},
        {"E-ADD4", "ADD4"},
        {"E-ADD8", "ADD8"},
        {"E-EQ1", "EQ"},
        {"E-EQ4", "EQ4"},
        {"E-DEC2", "DEC2"},
        {"E-ALU4", "ALU4"},
        {"E-REG1", "REG"},
        {"E-REG4", "REG4"},
        {"E-REG8", "REG8"},
        {"E-INC4", "INC4"},
        {"E-INSTR-SPLIT", "ISPLIT"},
        {"E-MICROCODE-ROM", "UROM"},
        {"E-OPDECODE", "OPDEC"},
        {"E-DEMO-ROM", "PROGROM"},
        {"E-DLATCH", "DLATCH"},
        {"E-PHASE3", "PHASE3"},
    };

    const auto folded = lower(name);
    for (const auto& alias : aliases) {
        if (folded == lower(alias.full)) return std::string(alias.compact);
    }

    std::string result(name);
    if (starts_with_icase(result, "E-")) result.erase(0, 2);

    // The simulator's native split/merge components use names such as
    // 4-1BIT and 1-4BIT.  An arrow is substantially easier to distinguish
    // at a glance and occupies less horizontal space.
    if (result == "4-1BIT") return "4>1";
    if (result == "8-1BIT") return "8>1";
    if (result == "8-4BIT") return "8>4";
    if (result == "1-4BIT") return "1>4";
    if (result == "1-8BIT") return "1>8";
    if (result == "4-8BIT") return "4>8";

    return result;
}

UiColor ui_colour(Color c) {
    const UiColor raw{std::clamp(c.r,0.0F,1.0F),std::clamp(c.g,0.0F,1.0F),std::clamp(c.b,0.0F,1.0F),std::clamp(c.a,0.0F,1.0F)};
    constexpr float authored_weight=0.42F;
    return {
        chip_fill.r+(raw.r-chip_fill.r)*authored_weight,
        chip_fill.g+(raw.g-chip_fill.g)*authored_weight,
        chip_fill.b+(raw.b-chip_fill.b)*authored_weight,
        raw.a,
    };
}

UiColor pin_colour(int colour) {
    if (colour < 0 || colour >= static_cast<int>(pin_colours.size())) return pin_colours[7];
    return pin_colours[static_cast<std::size_t>(colour)];
}

UiColor body_text_colour(UiColor fill) {
    const float luminance=0.2126F*fill.r+0.7152F*fill.g+0.0722F*fill.b;
    return luminance>0.52F ? rgb8(0x222222) : text_primary;
}

UiColor body_border_colour(UiColor fill) {
    return {std::min(fill.r+0.17F,1.0F),std::min(fill.g+0.17F,1.0F),std::min(fill.b+0.17F,1.0F),1.0F};
}

Vec2 symbol_size(const ChipDescription& type) {
    // The authored Size is part of the circuit layout contract. Pin captions
    // must adapt to that symbol instead of silently enlarging components and
    // causing neighbouring gates to overlap.
    return type.size;
}

std::string functional_group_caption(std::string_view name) {
    if(name=="DECODE / CONTROL") return "DECODE";
    if(name=="RENAME / DISPATCH") return "RENAME";
    if(name=="ISSUE / READ") return "ISSUE / READ";
    if(name=="EXECUTE / BYPASS") return "EXEC / BYPASS";
    if(name=="COMMIT / STATE") return "COMMIT";
    return std::string(name);
}

Vec2 symbol_pin_offset(const ChipDescription& type, PinDirection direction, std::size_t index, std::size_t count) {
    const auto size=symbol_size(type);
    const float x = direction==PinDirection::Input ? -size.x*0.5F : size.x*0.5F;
    if (count<=1) return {x,0.0F};
    const float usable=std::max(0.46F,size.y-0.42F);
    const float top=usable*0.5F;
    const float step=usable/static_cast<float>(count-1);
    return {x,top-step*static_cast<float>(index)};
}

std::string pin_caption(const PinDescription& pin) {
    if (pin.bit_count<=1) return pin.name;
    return pin.name+"["+std::to_string(pin.bit_count)+"]";
}

bool generic_pin_name(std::string_view name) {
    const auto n=lower(name);
    return n=="a" || n=="b" || n=="in" || n=="out" || n=="y";
}

struct FittedLabel {
    std::string text;
    float scale{};
};

FittedLabel fit_component_label(Renderer2D& renderer, std::string label, float available_width,
                                float preferred_scale, float minimum_scale = 0.85F) {
    if (label.empty()) label = "?";
    available_width = std::max(available_width, 4.0F);

    const float natural_width = renderer.text_width(label, preferred_scale);
    if (natural_width <= available_width) return {std::move(label), preferred_scale};

    const float exact_scale = available_width / std::max(renderer.text_width(label, 1.0F), 1.0F);
    if (exact_scale >= minimum_scale) return {std::move(label), exact_scale};

    auto compact=compact_role_label(label);
    if(compact!=label) {
        const float compact_scale=std::min(preferred_scale,std::max(minimum_scale,
            available_width/std::max(renderer.text_width(compact,1.0F),1.0F)));
        if(renderer.text_width(compact,compact_scale)<=available_width) return {std::move(compact),compact_scale};
    }

    return {fit_text(renderer,std::move(label),minimum_scale,available_width),minimum_scale};
}


bool is_register_component(std::string_view name) {
    return starts_with_icase(name,"E-REG") || starts_with_icase(name,"E-DFF") || starts_with_icase(name,"E-DLATCH");
}

std::string normalized_role(const SubChipDescription& sub) {
    std::string role=upper(sub.label.value_or(compact_component_name(sub.name)));
    for(const std::string_view prefix : {"IF ","ID ","EX ","MEM ","WB "}) {
        if(role.starts_with(prefix)) {
            role.erase(0,prefix.size());
            break;
        }
    }
    std::string out;
    out.reserve(role.size());
    bool previous_space=false;
    for(const char character:role) {
        const auto c=static_cast<unsigned char>(character);
        const bool space=std::isspace(c)!=0 || c=='/' || c=='-' || c=='_';
        if(space) {
            if(!previous_space) out.push_back(' ');
            previous_space=true;
        } else {
            out.push_back(static_cast<char>(c));
            previous_space=false;
        }
    }
    while(!out.empty() && out.back()==' ') out.pop_back();
    return out;
}

std::string semantic_identity(const SubChipDescription& sub) {
    if (sub.semantic_id && !sub.semantic_id->empty()) return upper(*sub.semantic_id);
    return normalized_role(sub);
}

std::string implementation_identity(const SubChipDescription& sub) {
    if (sub.implementation_id && !sub.implementation_id->empty()) return upper(*sub.implementation_id);
    return upper(sub.name);
}

struct ArchitectureNarrative {
    const char* problem;
    const char* improvement;
    const char* cost;
};

ArchitectureNarrative architecture_narrative(ArchitectureKind kind) {
    switch(kind) {
        case ArchitectureKind::LiteralFde: return {"SERIAL FETCH / DECODE / EXECUTE","SIMPLE REFERENCE EXECUTION","ONE INSTRUCTION OCCUPIES THE MACHINE AT A TIME"};
        case ArchitectureKind::Multicycle: return {"SOME INSTRUCTIONS HAVE LONG DATAPATH PATHS","SPLIT INSTRUCTIONS INTO SMALLER MICRO-STEPS","MORE CONTROL STATES AND MORE CYCLES PER INSTRUCTION"};
        case ArchitectureKind::HardwiredControl: return {"MICRO-STEPS NEED EXPLICIT CONTROL","DECODE OPCODE AND STATE DIRECTLY INTO CONTROL SIGNALS","CONTROL LOGIC IS FAST BUT RIGID"};
        case ArchitectureKind::Microcoded: return {"HARDWIRED CONTROL GROWS WITH THE STATE GRAPH","READ CONTROL WORDS FROM A MICROPROGRAM STORE","CONTROL IS EASIER TO CHANGE BUT MICRO-STEPS ADD OVERHEAD"};
        case ArchitectureKind::InstructionCache: return {"SEQUENTIAL FETCH REPEATS SLOW CAPACITOR-ROM READS","KEEP RECENT INSTRUCTION LINES IN SRAM I$","COLD AND CONFLICT MISSES STILL REFILL FROM CAPACITOR ROM"};
        case ArchitectureKind::Pipeline3: return {"THE CACHED FRONT END STILL EXECUTES ONE INSTRUCTION AT A TIME","OVERLAP FETCH / DECODE / EXECUTE","IN-FLIGHT DEPENDENCIES BECOME VISIBLE"};
        case ArchitectureKind::Pipeline5: return {"THE THREE-STAGE EXECUTE REGION CONTAINS TOO MUCH WORK","SEPARATE IF / ID / EX / MEM / WB","NO INTERLOCKS YET; DEPENDENT CODE CAN READ STALE VALUES"};
        case ArchitectureKind::HazardDetection: return {"DEPENDENT INSTRUCTIONS CAN READ A VALUE TOO EARLY","STALL UNTIL THE PRODUCER MAKES THE VALUE SAFE TO READ","CORRECT BUT BUBBLES CONSUME CYCLES"};
        case ArchitectureKind::Forwarding: return {"SOME STALLS ONLY WAIT FOR REGISTER WRITEBACK","BYPASS READY RESULTS DIRECTLY TO CONSUMERS","LOAD LATENCY AND OTHER NOT-YET-READY VALUES STILL STALL"};
        case ArchitectureKind::BranchPrediction: return {"FETCH DOES NOT KNOW THE NEXT PC UNTIL A BRANCH RESOLVES","PREDICT THE NEXT PC AND FLUSH ON A MISS","BAD PREDICTIONS WASTE SPECULATIVE WORK"};
        case ArchitectureKind::Superscalar2: return {"SCALAR ISSUE ACCEPTS AT MOST ONE OPERATION PER CYCLE","ISSUE TWO INDEPENDENT OPERATIONS WHEN RESOURCES ALLOW","DEPENDENCIES AND SHARED RESOURCES LIMIT REAL WIDTH"};
        case ArchitectureKind::MicroOps: return {"ISA INSTRUCTIONS ARE UNEVEN BACK-END UNITS","LOWER COMPLEX OPERATIONS INTO REGULAR MICRO-OPS","MORE INTERNAL OPERATIONS MUST BE QUEUED AND SCHEDULED"};
        case ArchitectureKind::RegisterRenaming: return {"WAR AND WAW DEPENDENCIES COME FROM REUSED REGISTER NAMES","ASSIGN FRESH PHYSICAL DESTINATIONS","RENAMING NEEDS A MAP TABLE AND EXTRA PHYSICAL REGISTERS"};
        case ArchitectureKind::OutOfOrder: return {"A BLOCKED OLD OPERATION HOLDS READY YOUNGER WORK","ISSUE ANY READY OPERATION WITH SAFE DEPENDENCIES","WAKEUP AND SELECTION LOGIC TRACK DYNAMIC READINESS"};
        case ArchitectureKind::MultipleExecutionUnits: return {"READY OPERATIONS STILL COMPETE FOR EXECUTION RESOURCES","ADD PARALLEL ALU, BRANCH, AND LOAD/STORE RESOURCES","RESOURCE ARBITRATION AND MEMORY ORDERING BECOME LIMITS"};
        case ArchitectureKind::ReorderBuffer: return {"OUT-OF-ORDER COMPLETION MUST NOT REORDER ARCHITECTURAL STATE","RETIRE COMPLETED WORK FROM THE ROB HEAD IN PROGRAM ORDER","ROB SIZE AND RETIREMENT WIDTH LIMIT IN-FLIGHT WORK"};
    }
    return {"","",""};
}

const SubChipDescription* find_semantic(const ChipDescription& chip, std::string_view identity) {
    const auto wanted=upper(identity);
    for(const auto& sub:chip.subchips) if(semantic_identity(sub)==wanted) return &sub;
    return nullptr;
}

std::vector<Vec2> orthogonal_wire_points(Vec2 source, Vec2 target) {
    if(std::abs(source.x-target.x)<1e-5F || std::abs(source.y-target.y)<1e-5F)
        return {source,target};
    const float mid_x=(source.x+target.x)*0.5F;
    return {source,{mid_x,source.y},{mid_x,target.y},target};
}

bool rect_intersects(Rect a, Rect b) {
    return a.x+a.w>b.x && b.x+b.w>a.x && a.y+a.h>b.y && b.y+b.h>a.y;
}

Rect rect_intersection(Rect a, Rect b) {
    const float x0=std::max(a.x,b.x), y0=std::max(a.y,b.y);
    const float x1=std::min(a.x+a.w,b.x+b.w), y1=std::min(a.y+a.h,b.y+b.h);
    return {x0,y0,std::max(0.0F,x1-x0),std::max(0.0F,y1-y0)};
}

bool clip_line(Rect r, Vec2& a, Vec2& b) {
    // Liang-Barsky clipping keeps comparison geometry inside its own pane even
    // when the user zooms far in or pans across the split boundary.
    const float dx=b.x-a.x, dy=b.y-a.y;
    float t0=0.0F, t1=1.0F;
    auto test=[&](float p,float q){
        if(std::abs(p)<1e-6F) return q>=0.0F;
        const float t=q/p;
        if(p<0.0F){ if(t>t1) return false; if(t>t0)t0=t; }
        else { if(t<t0) return false; if(t<t1)t1=t; }
        return true;
    };
    if(!test(-dx,a.x-r.x) || !test(dx,r.x+r.w-a.x) ||
       !test(-dy,a.y-r.y) || !test(dy,r.y+r.h-a.y)) return false;
    const Vec2 start=a;
    a={start.x+t0*dx,start.y+t0*dy};
    b={start.x+t1*dx,start.y+t1*dy};
    return true;
}

UiColor mix(UiColor a, UiColor b, float t) {
    t=std::clamp(t,0.0F,1.0F);
    return {
        a.r+(b.r-a.r)*t,
        a.g+(b.g-a.g)*t,
        a.b+(b.b-a.b)*t,
        a.a+(b.a-a.a)*t,
    };
}

struct ComparisonButtons {
    Rect previous_half, both_half, current_half;
    Rect previous_cycle, both_cycle, current_cycle, reset;
    Rect fit, link;
    Rect left_previous, left_next, swap, right_previous, right_next;
};

struct ComparisonViewports {
    Rect previous;
    Rect current;
};

ComparisonButtons comparison_buttons(const EditorLayout& layout) {
    const float x=layout.workspace.x+12.0F;
    const float y=layout.workspace.y+10.0F;
    const float w=std::max(64.0F,(layout.workspace.w-32.0F)/3.0F);
    const float gap=4.0F;
    const float total=std::min(layout.workspace.w-24.0F,w*3.0F+gap*2.0F);
    const float cell=(total-gap*2.0F)/3.0F;
    const float x0=x;
    const float x1=x0+cell+gap;
    const float x2=x1+cell+gap;
    const float second_y=y+32.0F;
    const float third_y=y+64.0F;
    const float fourth_y=y+96.0F;
    const float reset_w=std::min(86.0F,cell*0.82F);
    const float small_w=std::min(132.0F,cell);
    const float selector_gap=4.0F;
    const float selector_total=std::max(120.0F,layout.workspace.w-24.0F);
    const float selector_cell=(selector_total-selector_gap*4.0F)/5.0F;
    return {
        {x0,y,cell,27.0F},{x1,y,cell,27.0F},{x2,y,cell,27.0F},
        {x0,second_y,cell,27.0F},{x1,second_y,cell-reset_w-gap,27.0F},{x2,second_y,cell,27.0F},
        {x1+cell-reset_w,second_y,reset_w,27.0F},
        {x0,third_y,small_w,24.0F},{x0+small_w+gap,third_y,std::min(150.0F,cell),24.0F},
        {x,fourth_y,selector_cell,24.0F},
        {x+selector_cell+selector_gap,fourth_y,selector_cell,24.0F},
        {x+(selector_cell+selector_gap)*2.0F,fourth_y,selector_cell,24.0F},
        {x+(selector_cell+selector_gap)*3.0F,fourth_y,selector_cell,24.0F},
        {x+(selector_cell+selector_gap)*4.0F,fourth_y,selector_cell,24.0F},
    };
}

ComparisonViewports comparison_viewports(const EditorLayout& layout) {
    const float top=layout.workspace.y+158.0F;
    const float gap=8.0F;
    const float w=(layout.workspace.w-gap)/2.0F;
    const float h=std::max(80.0F,layout.workspace.y+layout.workspace.h-top);
    return {
        {layout.workspace.x,top,w,h},
        {layout.workspace.x+w+gap,top,w,h},
    };
}

Rect comparison_canvas(Rect viewport) {
    return {viewport.x+5.0F,viewport.y+74.0F,std::max(1.0F,viewport.w-10.0F),std::max(1.0F,viewport.h-79.0F)};
}

} // namespace

Editor::Editor(GLFWwindow* window, Project project, std::string initial_chip, RenderDevice& render_device)
    : window_(window), project_(std::move(project)), renderer_(render_device) {
    running_ = !project_.description().sim_paused;
    const auto program_path = project_.directory() / "program.asm";
    if (std::ifstream input{program_path}) {
        std::ostringstream source;
        source << input.rdbuf();
        program_ = assemble_program(source.str());
    }
    const std::array multicpu_paths{
        project_.directory() / "multicpu/03_different_banks_core0.asm",
        project_.directory() / "multicpu/03_different_banks_core1.asm",
    };
    for(std::size_t core=0;core<multicpu_paths.size();++core) {
        if(std::ifstream input{multicpu_paths[core]}) {
            std::ostringstream source;
            source << input.rdbuf();
            multicpu_programs_[core]=assemble_program(source.str());
        }
    }
    if (initial_chip.empty()) {
        auto names=project_.chips().names();
        if (names.empty()) throw std::runtime_error("project has no custom chips");
        std::sort(names.begin(),names.end());
        auto choose_prefix=[&](std::string_view prefix)->std::optional<std::string>{
            for (const auto& name:names) if (starts_with_icase(name,prefix)) return name;
            return std::nullopt;
        };
        if (auto foundation=project_.chips().find("FOUNDATION-00-NAND")) initial_chip=foundation->name;
        else if (auto literal_fde=project_.chips().find("BOARD-01-LITERAL-FDE")) initial_chip=literal_fde->name;
        else if (auto board=choose_prefix("BOARD")) initial_chip=*board;
        else if (auto cpu=choose_prefix("CPU")) initial_chip=*cpu;
        else initial_chip=names.front();
    }
    switch_chip(std::move(initial_chip), false);
    update_palette_items();
    frame_all();
    set_status("START IN EXPLORE MODE - H OPENS HELP",4.0);
}

void Editor::switch_chip(std::string name, bool push_current) {
    auto* next=project_.chips().find_mutable(name);
    if (!next) throw std::runtime_error("unknown chip: "+name);
    if (push_current && !current_chip_name_.empty() && current_chip_name_ != next->name) navigation_stack_.push_back(current_chip_name_);
    current_chip_name_=next->name;
    chip_=next;
    semantic_max_depth_=project_.hierarchy_depth(current_chip_name_);
    selected_subchip_.reset();
    selected_hierarchy_.reset();
    selected_pin_.reset();
    comparison_mode_=false;
    comparison_previous_.reset();
    comparison_current_.reset();
    dragging_subchip_.reset();
    pending_pin_.reset();
    enter_mode(Mode::Explore);
    rebuild_simulator();
    rebuild_execution();
#ifndef DLS_HEADLESS_EDITOR
    if (window_) glfwSetWindowTitle(window_, ("DLS++ - "+project_.description().project_name+" / "+current_chip_name_).c_str());
#endif
}

void Editor::rebuild_simulator() { simulator_=std::make_unique<Simulator>(project_.chips(), *chip_); }

std::optional<int> Editor::root_clock_pin() const {
    for (const auto& pin : chip_->input_pins) {
        if (starts_with_icase(pin.name, "CLOCK") || starts_with_icase(pin.name, "CLK")) return pin.id;
    }
    return std::nullopt;
}

void Editor::rebuild_execution() {
    const auto multicpu_stage = multicpu_stage_from_chip_name(current_chip_name_);
    if (multicpu_stage) {
        execution_.reset();
        if (!multicpu_execution_ || multicpu_execution_->stage() != *multicpu_stage)
            multicpu_execution_.emplace(*multicpu_stage,multicpu_programs_);
        if (const auto clock = root_clock_pin()) simulator_->set_root_input(*clock,SignalValue::low(1));
        clock_accumulator_ = 0.0;
        return;
    }
    multicpu_execution_.reset();
    const auto architecture = architecture_from_chip_name(current_chip_name_);
    if (!architecture) {
        execution_.reset();
        clock_accumulator_ = 0.0;
        return;
    }
    if (!execution_ || execution_->architecture() != *architecture) {
        execution_.emplace(*architecture, program_);
    }
    if (const auto clock = root_clock_pin()) {
        simulator_->set_root_input(*clock, SignalValue::low(1));
    }
    clock_accumulator_ = 0.0;
}

void Editor::comparison_half(bool previous, bool current) {
    if (previous && comparison_previous_) comparison_previous_->half_step();
    if (current && comparison_current_) comparison_current_->half_step();
}

void Editor::comparison_cycle(bool previous, bool current) {
    if (previous && comparison_previous_) comparison_previous_->cycle();
    if (current && comparison_current_) comparison_current_->cycle();
}

void Editor::comparison_reset() {
    if (comparison_previous_) comparison_previous_->reset();
    if (comparison_current_) comparison_current_->reset();
    clock_accumulator_=0.0;
}

void Editor::fit_comparison_camera(const ChipDescription& circuit, UiRect viewport, Camera& camera) const {
    float minx=std::numeric_limits<float>::max(), miny=minx, maxx=-minx, maxy=-minx;
    auto include=[&](float x,float y,float hw=0.0F,float hh=0.0F){
        minx=std::min(minx,x-hw); maxx=std::max(maxx,x+hw);
        miny=std::min(miny,y-hh); maxy=std::max(maxy,y+hh);
    };
    for(const auto& pin:circuit.input_pins) include(pin.position.x,pin.position.y,0.20F,0.20F);
    for(const auto& pin:circuit.output_pins) include(pin.position.x,pin.position.y,0.20F,0.20F);
    for(const auto& sub:circuit.subchips) {
        if(const auto* type=type_description(sub.name)) {
            const auto size=symbol_size(*type);
            include(sub.position.x,sub.position.y,size.x*0.55F,size.y*0.55F);
        } else include(sub.position.x,sub.position.y,0.5F,0.4F);
    }
    if(minx>maxx){minx=miny=-1.0F;maxx=maxy=1.0F;}
    const auto canvas=comparison_canvas(viewport);
    const float spanx=std::max(1.0F,maxx-minx), spany=std::max(1.0F,maxy-miny);
    camera.x=(minx+maxx)*0.5F;
    camera.y=(miny+maxy)*0.5F;
    camera.zoom=std::clamp(std::min(canvas.w/spanx,canvas.h/spany)*0.86F,6.0F,5000.0F);
}

void Editor::comparison_fit() {
    if(!comparison_mode_ || !comparison_previous_ || !comparison_current_) return;
    const auto views=comparison_viewports(make_editor_layout(width_,height_));
    if(const auto* previous=architecture_peer(comparison_previous_->architecture(),current_chip_name_))
        fit_comparison_camera(*previous,views.previous,comparison_previous_camera_);
    if(const auto* current=architecture_peer(comparison_current_->architecture(),current_chip_name_))
        fit_comparison_camera(*current,views.current,comparison_current_camera_);
}

void Editor::comparison_shift(bool left_side, int delta) {
    auto& execution=left_side?comparison_previous_:comparison_current_;
    auto& camera=left_side?comparison_previous_camera_:comparison_current_camera_;
    if(!execution || delta==0) return;
    const int old_value=static_cast<int>(execution->architecture());
    const int next_value=std::clamp(old_value+delta,
                                    static_cast<int>(ArchitectureKind::LiteralFde),
                                    static_cast<int>(ArchitectureKind::ReorderBuffer));
    if(next_value==old_value) return;
    const auto kind=static_cast<ArchitectureKind>(next_value);
    execution.emplace(kind,program_);
    const auto views=comparison_viewports(make_editor_layout(width_,height_));
    const auto viewport=left_side?views.previous:views.current;
    if(const auto* circuit=architecture_peer(kind,current_chip_name_))
        fit_comparison_camera(*circuit,viewport,camera);
    set_status(std::string(left_side?"LEFT: ":"RIGHT: ")+std::string(architecture_name(kind)),2.5);
}

void Editor::comparison_swap() {
    if(!comparison_previous_ || !comparison_current_) return;
    std::swap(comparison_previous_,comparison_current_);
    std::swap(comparison_previous_camera_,comparison_current_camera_);
    set_status("COMPARISON DIRECTION SWAPPED",2.5);
}

void Editor::toggle_comparison() {
    const auto architecture=architecture_from_chip_name(current_chip_name_);
    if (!architecture) {
        comparison_mode_=false;
        comparison_previous_.reset();
        comparison_current_.reset();
        set_status("COMPARISON NEEDS A CPU OR BOARD ARCHITECTURE");
        return;
    }
    comparison_mode_=!comparison_mode_;
    running_=false;
    if (!comparison_mode_) {
        comparison_previous_.reset();
        comparison_current_.reset();
        set_status("ARCHITECTURE COMPARISON OFF");
        return;
    }
    const auto left=*architecture==ArchitectureKind::LiteralFde
        ? ArchitectureKind::LiteralFde
        : static_cast<ArchitectureKind>(static_cast<int>(*architecture)-1);
    const auto right=*architecture==ArchitectureKind::LiteralFde
        ? ArchitectureKind::Multicycle
        : *architecture;
    comparison_previous_.emplace(left,program_);
    comparison_current_.emplace(right,program_);
    comparison_reset();
    comparison_cameras_linked_=false;
    comparison_fit();
    set_status("COMPARE: CHOOSE LEFT/RIGHT STAGES; EACH PANE HAS ITS OWN CAMERA",4.0);
}

void Editor::half_clock() {
    if (comparison_mode_) {
        comparison_half(true,true);
        return;
    }
    if (multicpu_execution_) {
        multicpu_execution_->half_step();
        if (const auto clock = root_clock_pin()) {
            simulator_->set_root_input(*clock,SignalValue::from_unsigned(multicpu_execution_->clock_high()?1U:0U,1));
        }
        return;
    }
    if (!execution_) {
        simulator_->step();
        return;
    }
    execution_->half_step();
    if (const auto clock = root_clock_pin()) {
        simulator_->set_root_input(*clock, SignalValue::from_unsigned(execution_->clock_high() ? 1U : 0U, 1));
    }
}

void Editor::cycle_clock() {
    if (comparison_mode_) {
        comparison_cycle(true,true);
        return;
    }
    if (!execution_ && !multicpu_execution_) {
        simulator_->step();
        return;
    }
    const bool clock_high=execution_?execution_->clock_high():multicpu_execution_->clock_high();
    if (clock_high) half_clock();
    half_clock();
    half_clock();
}

void Editor::instruction_clock() {
    if (comparison_mode_) {
        if (comparison_previous_) comparison_previous_->instruction();
        if (comparison_current_) comparison_current_->instruction();
        return;
    }
    if (!execution_ && !multicpu_execution_) {
        simulator_->step();
        return;
    }
    if(multicpu_execution_) {
        const auto before=multicpu_execution_->core_metrics(0).retired+multicpu_execution_->core_metrics(1).retired;
        int guard=0;
        while(!multicpu_execution_->halted() &&
              multicpu_execution_->core_metrics(0).retired+multicpu_execution_->core_metrics(1).retired==before &&
              guard++<1024) cycle_clock();
        return;
    }
    const auto before = execution_->retired();
    int guard = 0;
    while (execution_->retired() == before && guard++ < 1024) cycle_clock();
}

void Editor::reset_execution() {
    if (comparison_mode_) {
        comparison_reset();
        set_status("COMPARISON RESET");
        return;
    }
    simulator_->reset();
    if (execution_) execution_->reset();
    if (multicpu_execution_) multicpu_execution_->reset();
    if (const auto clock = root_clock_pin()) simulator_->set_root_input(*clock, SignalValue::low(1));
    clock_accumulator_ = 0.0;
    set_status(multicpu_execution_?"MULTICPU RESET":"CPU RESET");
}

void Editor::on_char(unsigned int codepoint) {
    if (!palette_open_) return;
    if (codepoint >= 32 && codepoint <= 126) {
        palette_query_.push_back(static_cast<char>(codepoint));
        update_palette_items();
    }
}

void Editor::on_scroll(double yoffset) { scroll_delta_ += yoffset; }

float Editor::sidebar_max_scroll() const {
    std::size_t foundations=0,boards=0,cpus=0,blocks=0;
    for(const auto& name:project_.chips().names()) {
        if(starts_with_icase(name,"FOUNDATION-")) ++foundations;
        else if(starts_with_icase(name,"BOARD") || starts_with_icase(name,"MBOARD")) ++boards;
        else if(starts_with_icase(name,"CPU")) ++cpus;
        else ++blocks;
    }
    const float content_height=(30.0F+8.0F)+(foundations_expanded_?28.0F*static_cast<float>(foundations):0.0F)
                              +(30.0F+8.0F)+28.0F*static_cast<float>(boards)
                              +(30.0F+8.0F)+(cpu_views_expanded_?28.0F*static_cast<float>(cpus):0.0F)
                              +(30.0F+8.0F)+(building_blocks_expanded_?28.0F*static_cast<float>(blocks):0.0F);
    const float view_top=topbar_height+66.0F;
    const float view_bottom=static_cast<float>(height_)-statusbar_height;
    const float viewport_height=std::max(0.0F,view_bottom-view_top);
    // Content starts ten pixels below view_top; include that inset in the
    // scroll extent so the last row can reach the same bottom inset.
    return std::max(0.0F,content_height+10.0F-viewport_height);
}

Vec2 Editor::world_to_screen(Vec2 w) const {
    const float left=sidebar_width;
    const float right=static_cast<float>(width_)-inspector_width;
    const float top=topbar_height;
    const float bottom=static_cast<float>(height_)-statusbar_height;
    const float cx=(left+right)*0.5F;
    const float cy=(top+bottom)*0.5F;
    return {cx+(w.x-camera_.x)*camera_.zoom, cy-(w.y-camera_.y)*camera_.zoom};
}

Vec2 Editor::screen_to_world(Vec2 s) const {
    const float left=sidebar_width;
    const float right=static_cast<float>(width_)-inspector_width;
    const float top=topbar_height;
    const float bottom=static_cast<float>(height_)-statusbar_height;
    const float cx=(left+right)*0.5F;
    const float cy=(top+bottom)*0.5F;
    return {(s.x-cx)/camera_.zoom+camera_.x, -(s.y-cy)/camera_.zoom+camera_.y};
}

bool Editor::in_workspace(Vec2 s) const {
    return s.x>=sidebar_width && s.x<=static_cast<float>(width_)-inspector_width &&
           s.y>=topbar_height && s.y<=static_cast<float>(height_)-statusbar_height;
}

const ChipDescription* Editor::type_description(std::string_view name) const {
    if (const auto* custom=project_.chips().find(name)) return custom;
    const std::string key(name);
    if (const auto it=builtin_type_cache_.find(key); it!=builtin_type_cache_.end()) return &it->second;
    auto builtin=builtin_description(name);
    if (!builtin) return nullptr;
    return &builtin_type_cache_.emplace(key,std::move(*builtin)).first->second;
}

Vec2 Editor::address_world(PinAddress address) const {
    if (address.pin_id==0) {
        for (const auto& p:chip_->input_pins) if (p.id==address.pin_owner_id) return p.position;
        for (const auto& p:chip_->output_pins) if (p.id==address.pin_owner_id) return p.position;
    }
    for (const auto& sub:chip_->subchips) {
        if (sub.id!=address.pin_owner_id) continue;
        auto type=type_description(sub.name);
        if (!type) break;
        for (std::size_t i=0;i<type->input_pins.size();++i) if (type->input_pins[i].id==address.pin_id) {
            const auto o=symbol_pin_offset(*type,PinDirection::Input,i,type->input_pins.size());
            return {sub.position.x+o.x,sub.position.y+o.y};
        }
        for (std::size_t i=0;i<type->output_pins.size();++i) if (type->output_pins[i].id==address.pin_id) {
            const auto o=symbol_pin_offset(*type,PinDirection::Output,i,type->output_pins.size());
            return {sub.position.x+o.x,sub.position.y+o.y};
        }
    }
    return {};
}

std::array<float,4> Editor::circuit_bounds(const ChipDescription& chip) const {
    float minx=std::numeric_limits<float>::max();
    float miny=minx;
    float maxx=-minx;
    float maxy=-minx;
    auto include=[&](Vec2 p){
        minx=std::min(minx,p.x);
        miny=std::min(miny,p.y);
        maxx=std::max(maxx,p.x);
        maxy=std::max(maxy,p.y);
    };
    for(const auto& pin:chip.input_pins) include(pin.position);
    for(const auto& pin:chip.output_pins) include(pin.position);
    for(const auto& sub:chip.subchips) {
        if(const auto* type=type_description(sub.name)) {
            const auto size=symbol_size(*type);
            include({sub.position.x-size.x*0.5F, sub.position.y-size.y*0.5F});
            include({sub.position.x+size.x*0.5F, sub.position.y+size.y*0.5F});
        } else {
            include(sub.position);
        }
    }
    if(minx>maxx) return {-1.0F,-1.0F,1.0F,1.0F};
    return {minx,miny,maxx,maxy};
}

std::vector<Editor::PinHit> Editor::collect_pins() const {
    std::vector<PinHit> pins;
    for (const auto& p:chip_->input_pins) pins.push_back({{0,p.id},p.position,p.bit_count,p.colour,true,true,p.name});
    for (const auto& p:chip_->output_pins) pins.push_back({{0,p.id},p.position,p.bit_count,p.colour,false,true,p.name});
    for (const auto& sub:chip_->subchips) {
        auto type=type_description(sub.name);
        if (!type) continue;
        for (std::size_t i=0;i<type->input_pins.size();++i) {
            const auto& p=type->input_pins[i];
            const auto o=symbol_pin_offset(*type,PinDirection::Input,i,type->input_pins.size());
            pins.push_back({{p.id,sub.id},{sub.position.x+o.x,sub.position.y+o.y},p.bit_count,p.colour,false,false,p.name});
        }
        for (std::size_t i=0;i<type->output_pins.size();++i) {
            const auto& p=type->output_pins[i];
            int colour=p.colour;
            for (const auto& override_colour:sub.output_pin_colours) {
                if (override_colour.pin_id==p.id) {colour=override_colour.pin_colour;break;}
            }
            const auto o=symbol_pin_offset(*type,PinDirection::Output,i,type->output_pins.size());
            pins.push_back({{p.id,sub.id},{sub.position.x+o.x,sub.position.y+o.y},p.bit_count,colour,true,false,p.name});
        }
    }
    return pins;
}

std::optional<Editor::PinHit> Editor::hit_pin(Vec2 screen,float radius_px) const {
    if (!in_workspace(screen)) return std::nullopt;
    const float rr=radius_px*radius_px;
    std::optional<PinHit> best;
    float best_d=rr;
    for (const auto& p:collect_pins()) {
        const auto s=world_to_screen(p.world);
        const float d=distance_sq(s,screen);
        if (d<=best_d) { best=p; best_d=d; }
    }
    return best;
}

std::optional<int> Editor::hit_subchip(Vec2 screen) const {
    if (!in_workspace(screen)) return std::nullopt;
    const auto w=screen_to_world(screen);
    for (auto it=chip_->subchips.rbegin(); it!=chip_->subchips.rend(); ++it) {
        auto type=type_description(it->name);
        if (!type) continue;
        const auto ss=symbol_size(*type);
        const float hw=ss.x*0.5F, hh=ss.y*0.5F;
        if (w.x>=it->position.x-hw && w.x<=it->position.x+hw && w.y>=it->position.y-hh && w.y<=it->position.y+hh) return it->id;
    }
    return std::nullopt;
}


const SubChipDescription* Editor::resolve_selection(const HierarchySelection& selection,
                                                     const ChipDescription** parent_out) const {
    const ChipDescription* parent=chip_;
    for(const int instance_id:selection.parent_path) {
        const auto it=std::find_if(parent->subchips.begin(),parent->subchips.end(),
                                   [=](const SubChipDescription& sub){return sub.id==instance_id;});
        if(it==parent->subchips.end()) return nullptr;
        parent=type_description(it->name);
        if(!parent) return nullptr;
    }
    if(parent_out) *parent_out=parent;
    const auto it=std::find_if(parent->subchips.begin(),parent->subchips.end(),
                               [&](const SubChipDescription& sub){return sub.id==selection.subchip_id;});
    return it==parent->subchips.end()?nullptr:&*it;
}

const ChipDescription* Editor::architecture_chip(ArchitectureKind kind) const {
    const int number=static_cast<int>(kind);
    char prefix[16]{};
    std::snprintf(prefix,sizeof(prefix),"CPU-%02d-",number);
    for(const auto& name:project_.chips().names()) {
        if(starts_with_icase(name,prefix)) return project_.chips().find(name);
    }
    return nullptr;
}

const ChipDescription* Editor::architecture_board(ArchitectureKind kind) const {
    const int number=static_cast<int>(kind);
    char prefix[16]{};
    std::snprintf(prefix,sizeof(prefix),"BOARD-%02d-",number);
    for(const auto& name:project_.chips().names()) {
        if(starts_with_icase(name,prefix)) return project_.chips().find(name);
    }
    return nullptr;
}

const ChipDescription* Editor::architecture_view(ArchitectureKind kind, bool board_view) const {
    return board_view?architecture_board(kind):architecture_chip(kind);
}

const ChipDescription* Editor::architecture_peer(ArchitectureKind kind, std::string_view current_name) const {
    return architecture_view(kind,starts_with_icase(current_name,"BOARD-"));
}

Editor::DiffKind Editor::difference_kind(const SubChipDescription& sub,
                                         const ChipDescription& other,
                                         bool current_side) const {
    const auto role=semantic_identity(sub);
    const auto it=std::find_if(other.subchips.begin(),other.subchips.end(),[&](const SubChipDescription& candidate){
        return semantic_identity(candidate)==role;
    });
    if(it==other.subchips.end()) return current_side?DiffKind::Added:DiffKind::Removed;
    return implementation_identity(*it)==implementation_identity(sub)?DiffKind::Retained:DiffKind::Changed;
}

std::string Editor::semantic_endpoint(const ChipDescription& circuit, PinAddress address) const {
    if(address.pin_id==0) {
        for(const auto& pin:circuit.input_pins) if(pin.id==address.pin_owner_id)
            return "root.in."+lower(pin.name);
        for(const auto& pin:circuit.output_pins) if(pin.id==address.pin_owner_id)
            return "root.out."+lower(pin.name);
    }
    for(const auto& sub:circuit.subchips) {
        if(sub.id!=address.pin_owner_id) continue;
        const auto* type=type_description(sub.name);
        if(!type) break;
        for(const auto& pin:type->input_pins) if(pin.id==address.pin_id)
            return semantic_identity(sub)+".in."+lower(pin.name);
        for(const auto& pin:type->output_pins) if(pin.id==address.pin_id)
            return semantic_identity(sub)+".out."+lower(pin.name);
        break;
    }
    return "unresolved."+std::to_string(address.pin_owner_id)+"."+std::to_string(address.pin_id);
}

std::string Editor::semantic_wire_identity(const ChipDescription& circuit, const WireDescription& wire) const {
    return semantic_endpoint(circuit,wire.source)+" -> "+semantic_endpoint(circuit,wire.target);
}

bool Editor::has_semantic_wire(const ChipDescription& circuit, std::string_view identity) const {
    return std::any_of(circuit.wires.begin(),circuit.wires.end(),[&](const WireDescription& wire){
        return semantic_wire_identity(circuit,wire)==identity;
    });
}

std::string Editor::register_value_text(const ChipDescription& circuit,
                                        const SubChipDescription& sub,
                                        const ChipDescription& type,
                                        const std::vector<int>& instance_path) const {
    if(!is_register_component(sub.name)) return {};
    if(execution_ && architecture_from_chip_name(circuit.name) && sub.label) {
        if(auto value=execution_->probe_hex_text(semantic_identity(sub));!value.empty()) return value;
        // Model-backed CPU blocks are not electrically connected to the gate
        // simulator. An empty pipeline/ROB slot is an architectural bubble,
        // not a disconnected register full of D bits.
        return "EMPTY";
    }
    const auto q=std::find_if(type.output_pins.begin(),type.output_pins.end(),[](const PinDescription& pin){
        return lower(pin.name)=="q";
    });
    if(q==type.output_pins.end()) return {};
    const PinAddress address{q->id,sub.id};
    const auto signal=instance_path.empty()?simulator_->observed_signal(address):simulator_->observed_signal(instance_path,address);
    const auto value=signal.as_unsigned();
    if(!value) return signal.bit_string();
    const int digits=std::clamp((q->bit_count+3)/4,1,4);
    char buffer[24]{};
    std::snprintf(buffer,sizeof(buffer),"0x%0*X",digits,static_cast<unsigned>(*value));
    return buffer;
}

std::optional<Editor::HierarchySelection> Editor::hit_hierarchy_subchip(Vec2 screen) const {
    if(!semantic_zoom_) {
        if(auto root=hit_subchip(screen)) return HierarchySelection{{},*root};
        return std::nullopt;
    }
    if(!in_workspace(screen)) return std::nullopt;
    std::vector<int> path;
    path.reserve(static_cast<std::size_t>(semantic_max_depth_+1));
    return hit_hierarchy_subchip(*chip_,{0.0F,0.0F},1.0F,path,1.0F,0,screen);
}

std::optional<Editor::HierarchySelection> Editor::hit_hierarchy_subchip(
    const ChipDescription& circuit, Vec2 origin, float scale, std::vector<int>& instance_path,
    float alpha, int depth, Vec2 screen) const {
    if(depth>semantic_max_depth_ || alpha<0.025F || scale*camera_.zoom<1.0F) return std::nullopt;

    for(auto it=circuit.subchips.rbegin();it!=circuit.subchips.rend();++it) {
        const auto type=type_description(it->name);
        if(!type) continue;
        const Vec2 center_world{origin.x+it->position.x*scale,origin.y+it->position.y*scale};
        const auto center=world_to_screen(center_world);
        const auto symbol=symbol_size(*type);
        const float w=symbol.x*scale*camera_.zoom;
        const float h=symbol.y*scale*camera_.zoom;
        const UiRect bounds{center.x-w*0.5F,center.y-h*0.5F,w,h};
        if(!bounds.contains(screen)) continue;

        const bool custom=project_.chips().find(it->name)!=nullptr;
        const auto transition=semantic_zoom_&&custom?visible_semantic_transition(std::min(w,h),depth,editor_workspace_extent(width_,height_),alpha):SemanticTransition{};
        const float reveal=transition.reveal;
        if(custom && reveal>0.01F) {
            const auto b=circuit_bounds(*type);
            const float spanx=std::max(0.5F,b[2]-b[0]);
            const float spany=std::max(0.5F,b[3]-b[1]);
            const float fit=std::min(symbol.x*0.82F/spanx,symbol.y*0.72F/spany);
            const float child_scale=scale*fit;
            const Vec2 bc{(b[0]+b[2])*0.5F,(b[1]+b[3])*0.5F};
            const Vec2 child_origin{center_world.x-bc.x*child_scale,center_world.y-bc.y*child_scale};
            instance_path.push_back(it->id);
            auto nested=hit_hierarchy_subchip(*type,child_origin,child_scale,instance_path,alpha*reveal,depth+1,screen);
            instance_path.pop_back();
            if(nested) return nested;
        }
        return HierarchySelection{instance_path,it->id};
    }
    return std::nullopt;
}

UiColor Editor::signal_color(const SignalValue& signal) const {
    if (signal.any(LogicLevel::Contention)) {
        // Match the original simulator's useful visual cue: a contended net
        // visibly alternates instead of being confused with ordinary unknown.
        const bool bright = std::fmod(now_, 0.34) < 0.17;
        return bright ? wire_contention : wire_low;
    }
    if (signal.all(LogicLevel::Disconnected)) return wire_disconnected;
    if (signal.any(LogicLevel::Disconnected)) return wire_disconnected;
    if (signal.any(LogicLevel::High)) return wire_high;
    return wire_low;
}


std::optional<SignalValue> Editor::model_signal_for_name(std::string_view name, int width) const {
    const auto n=lower(name);
    auto value=[&](std::uint16_t v){return SignalValue::from_unsigned(v,std::clamp(width,1,16));};
    if(multicpu_execution_) {
        if(n=="clock" || n=="clk") return value(multicpu_execution_->clock_high()?1U:0U);
        if(n.empty() || (n.back()!='0' && n.back()!='1')) return std::nullopt;
        const auto core=static_cast<std::size_t>(n.back()-'0');
        const auto signal=n.substr(0,n.size()-1);
        const auto& st=multicpu_execution_->state(core);
        if(signal=="pc" || signal=="rom_addr") return value(st.pc);
        if(signal=="a" || signal=="acc" || signal=="arch_a" || signal=="arch acc") return value(st.a);
        if(signal=="b") return value(st.b);
        if(signal=="mar" || signal=="ram_address") return value(st.ram_address);
        if(signal=="ram_addr") return value(multicpu_execution_->memory_request_address(core));
        if(signal=="ram_rdata" || signal=="ram_data" || signal=="ram_dout")
            return value(multicpu_execution_->data_memory_byte(core,multicpu_execution_->memory_request_address(core)));
        if(signal=="ram_wdata" || signal=="ram_din") return value(multicpu_execution_->memory_request_write_data(core));
        if(signal=="ram_we") return value(multicpu_execution_->memory_request_write_enable(core)?1U:0U);
        if(signal=="request" || signal=="req" || signal=="wait")
            return value(multicpu_execution_->memory_request_active(core)?1U:0U);
        if(signal=="ir" || signal=="instr") return value(signal=="instr"
            ? multicpu_execution_->program(core).code[st.pc] : st.ir);
        if(signal=="halt" || signal=="halted") return value(st.halted?1U:0U);
        if(signal=="zero" || signal=="z") return value(st.zero?1U:0U);
        const auto phase=multicpu_execution_->core_phase(core);
        if(signal=="fetch") return value(phase=="CAP-ROM WAIT"?1U:0U);
        if(signal=="decode") return value(phase=="DECODE"?1U:0U);
        if(signal=="execute") return value((phase=="EXECUTE" || phase=="CAP-RAM REQUEST")?1U:0U);
        return std::nullopt;
    }
    if (!execution_) return std::nullopt;
    const auto& st=execution_->state();
    if(n=="pc") return value(st.pc);
    if(n=="a" || n=="acc" || n=="arch_a" || n=="arch acc") return value(st.a);
    if(n=="b") return value(st.b);
    if(n=="mar" || n=="ram_address" || n=="ram_addr") return value(n=="ram_addr" ? execution_->data_memory_bus_address() : st.ram_address);
    if(n=="ram_rdata" || n=="ram_data" || n=="ram_dout") return value(execution_->data_memory_bus_read_data());
    if(n=="ram_wdata" || n=="ram_din") return value(execution_->data_memory_bus_write_data());
    if(n=="ram_we") return value(execution_->data_memory_bus_write_enable()?1U:0U);
    if(n=="ir") return value(st.ir);
    if(n=="halt" || n=="halted") return value(st.halted?1U:0U);
    if(n=="zero" || n=="z") return value(st.zero?1U:0U);
    if(n=="clock" || n=="clk") return value(execution_->clock_high()?1U:0U);
    return std::nullopt;
}

std::optional<SignalValue> Editor::model_signal_for_address(PinAddress address) const {
    if(!execution_ && !multicpu_execution_) return std::nullopt;
    if(address.pin_id==0){
        for(const auto& p:chip_->input_pins) if(p.id==address.pin_owner_id) if(auto v=model_signal_for_name(p.name,p.bit_count)) return v;
        for(const auto& p:chip_->output_pins) if(p.id==address.pin_owner_id) if(auto v=model_signal_for_name(p.name,p.bit_count)) return v;
    }
    for(const auto& sub:chip_->subchips) if(sub.id==address.pin_owner_id){
        const auto type=type_description(sub.name); if(!type) return std::nullopt;
        std::string suffix;
        if(multicpu_execution_) {
            const auto semantic=lower(semantic_identity(sub));
            if(semantic.starts_with("cpu0")) suffix="0";
            else if(semantic.starts_with("cpu1")) suffix="1";
        }
        for(const auto& p:type->output_pins) if(p.id==address.pin_id)
            if(auto v=model_signal_for_name(p.name+suffix,p.bit_count)) return v;
        for(const auto& p:type->input_pins) if(p.id==address.pin_id)
            if(auto v=model_signal_for_name(p.name+suffix,p.bit_count)) return v;
    }
    return std::nullopt;
}

std::string Editor::format_signal(const SignalValue& signal) const {
    if (signal.width() == 1) {
        switch (signal[0]) {
            case LogicLevel::Low: return "0 / LOW";
            case LogicLevel::High: return "1 / HIGH";
            case LogicLevel::Disconnected: return "D / DISCONNECTED";
            case LogicLevel::Contention: return "! / CONTENTION";
        }
    }

    if (const auto value = signal.as_unsigned()) {
        char buffer[96]{};
        std::snprintf(buffer, sizeof(buffer), "%u / 0X%X / %s",
                      static_cast<unsigned>(*value), static_cast<unsigned>(*value), signal.bit_string().c_str());
        return buffer;
    }
    return signal.bit_string() + " / SIGNAL";
}

std::string Editor::format_pin_signal(const PinHit& pin) const {
    return format_signal(model_signal_for_address(pin.address).value_or(simulator_->observed_signal(pin.address)));
}

void Editor::enter_mode(Mode mode) {
    mode_=mode;
    dragging_subchip_.reset();
    if (mode_!=Mode::Wire) pending_pin_.reset();
}

void Editor::begin_or_finish_wire(const PinHit& hit) {
    if (!pending_pin_) {
        pending_pin_=hit;
        set_status("WIRE: SELECT A PIN OF THE OPPOSITE DIRECTION",2.5);
        return;
    }
    if (pending_pin_->source == hit.source) {
        pending_pin_=hit;
        set_status("WIRE START MOVED TO THIS PIN",1.5);
        return;
    }
    const PinHit& source=pending_pin_->source ? *pending_pin_ : hit;
    const PinHit& target=pending_pin_->source ? hit : *pending_pin_;
    if (source.bit_count!=target.bit_count) {
        set_status("PIN WIDTH MISMATCH",2.5);
        pending_pin_.reset();
        return;
    }
    WireDescription wire;
    wire.source=source.address;
    wire.target=target.address;
    wire.points=orthogonal_wire_points(source.world,target.world);
    chip_->wires.push_back(std::move(wire));
    pending_pin_.reset();
    rebuild_simulator();
    set_status("WIRE ADDED - SELECT ANOTHER PIN OR PRESS E TO EXPLORE",3.0);
}

void Editor::delete_selected() {
    if (!selected_subchip_ || (selected_hierarchy_ && !selected_hierarchy_->parent_path.empty())) return;
    const int id=*selected_subchip_;
    std::erase_if(chip_->subchips,[&](const auto& s){return s.id==id;});

    // ConnectedWireIndex is an index into the serialized wire array. Removing
    // wires must therefore remap every surviving branch reference rather than
    // leaving it pointing at a different wire after vector compaction.
    std::vector<int> old_to_new(chip_->wires.size(),-1);
    std::vector<WireDescription> kept;
    kept.reserve(chip_->wires.size());
    for(std::size_t i=0;i<chip_->wires.size();++i) {
        const auto& w=chip_->wires[i];
        if(w.source.pin_owner_id==id || w.target.pin_owner_id==id) continue;
        old_to_new[i]=static_cast<int>(kept.size());
        kept.push_back(w);
    }
    for(auto& w:kept) {
        if(w.connected_wire_index<0) continue;
        if(w.connected_wire_index>=static_cast<int>(old_to_new.size()) || old_to_new[static_cast<std::size_t>(w.connected_wire_index)]<0) {
            w.connected_wire_index=-1;
            w.connected_wire_segment_index=-1;
        } else {
            w.connected_wire_index=old_to_new[static_cast<std::size_t>(w.connected_wire_index)];
        }
    }
    chip_->wires=std::move(kept);
    selected_subchip_.reset();
    selected_hierarchy_.reset();
    selected_pin_.reset();
    rebuild_simulator();
    set_status("COMPONENT DELETED");
}

void Editor::update_palette_items() {
    palette_items_.clear();
    static constexpr std::string_view builtin_names[]={
        "NAND","3-STATE BUFFER","CLOCK","PULSE","KEY","4-1BIT","8-1BIT","8-4BIT","1-4BIT","1-8BIT","4-8BIT",
        "IN-1","IN-4","IN-8","OUT-1","OUT-4","OUT-8","BUS-1","BUS-4","BUS-8","ROM 256x16","RAM-8","LED","RGB DISPLAY","DOT DISPLAY","7-SEGMENT","BUZZER"
    };
    std::vector<std::string> all=project_.chips().names();
    for (auto n:builtin_names) all.emplace_back(n);
    const auto q=lower(palette_query_);
    for (auto& name:all) if (q.empty() || lower(name).find(q)!=std::string::npos) palette_items_.push_back(std::move(name));
    std::sort(palette_items_.begin(),palette_items_.end());
    palette_items_.erase(std::unique(palette_items_.begin(),palette_items_.end()),palette_items_.end());
    palette_index_=std::clamp(palette_index_,0,std::max(0,static_cast<int>(palette_items_.size())-1));
}

void Editor::open_palette() {
    palette_open_=true;
    palette_query_.clear();
    palette_index_=0;
    update_palette_items();
    const Vec2 mouse{static_cast<float>(cursor_x_),static_cast<float>(cursor_y_)};
    palette_place_world_=in_workspace(mouse) ? std::optional<Vec2>{screen_to_world(mouse)} : std::optional<Vec2>{Vec2{camera_.x,camera_.y}};
}

void Editor::place_palette_item() {
    if (palette_items_.empty()) return;
    const auto& name=palette_items_[static_cast<std::size_t>(palette_index_)];
    std::unordered_set<int> occupied_ids;
    for(const auto& p:chip_->input_pins) occupied_ids.insert(p.id);
    for(const auto& p:chip_->output_pins) occupied_ids.insert(p.id);
    for(const auto& s:chip_->subchips) occupied_ids.insert(s.id);
    int next_id=1;
    while(occupied_ids.contains(next_id)) ++next_id;
    SubChipDescription sub;
    sub.name=name;
    sub.id=next_id;
    sub.position=palette_place_world_.value_or(Vec2{camera_.x,camera_.y});
    if (auto type=type_description(name)) for (const auto& p:type->output_pins) sub.output_pin_colours.push_back({0,p.id});
    chip_->subchips.push_back(std::move(sub));
    selected_subchip_=next_id;
    selected_hierarchy_=HierarchySelection{{},next_id};
    selected_pin_.reset();
    palette_open_=false;
    palette_query_.clear();
    rebuild_simulator();
    enter_mode(Mode::Move);
    set_status("PLACED "+name+" - MOVE MODE IS ACTIVE",3.0);
}

void Editor::toggle_fullscreen() {
#ifdef DLS_HEADLESS_EDITOR
    return;
#else
    if (!window_) return;

    if (glfwGetWindowMonitor(window_)) {
        glfwSetWindowMonitor(window_, nullptr, windowed_x_, windowed_y_, windowed_width_, windowed_height_, GLFW_DONT_CARE);
        set_status("WINDOWED  |  F FULLSCREEN", 1.5);
        return;
    }

    glfwGetWindowPos(window_, &windowed_x_, &windowed_y_);
    glfwGetWindowSize(window_, &windowed_width_, &windowed_height_);

    const int wx = windowed_x_;
    const int wy = windowed_y_;
    const int ww = windowed_width_;
    const int wh = windowed_height_;

    int monitor_count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&monitor_count);
    GLFWmonitor* best = glfwGetPrimaryMonitor();
    long long best_overlap = -1;

    for (int i = 0; i < monitor_count; ++i) {
        int mx = 0;
        int my = 0;
        glfwGetMonitorPos(monitors[i], &mx, &my);
        const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
        if (!mode) continue;

        const int left = std::max(wx, mx);
        const int top = std::max(wy, my);
        const int right = std::min(wx + ww, mx + mode->width);
        const int bottom = std::min(wy + wh, my + mode->height);
        const long long overlap = static_cast<long long>(std::max(0, right - left)) * std::max(0, bottom - top);
        if (overlap > best_overlap) {
            best_overlap = overlap;
            best = monitors[i];
        }
    }

    if (!best) return;
    const GLFWvidmode* mode = glfwGetVideoMode(best);
    if (!mode) return;
    glfwSetWindowMonitor(window_, best, 0, 0, mode->width, mode->height, mode->refreshRate);
    set_status("FULLSCREEN  |  F WINDOWED", 1.5);
#endif
}

void Editor::frame_all() {
    if(comparison_mode_) { comparison_fit(); return; }
    float minx=std::numeric_limits<float>::max(), miny=minx;
    float maxx=-minx, maxy=-minx;
    auto include=[&](Vec2 p){minx=std::min(minx,p.x);maxx=std::max(maxx,p.x);miny=std::min(miny,p.y);maxy=std::max(maxy,p.y);};
    for (const auto& p:chip_->input_pins) include(p.position);
    for (const auto& p:chip_->output_pins) include(p.position);
    for (const auto& s:chip_->subchips) {
        auto type=type_description(s.name);
        if (!type) continue;
        const auto ss=symbol_size(*type);
        include({s.position.x-ss.x*0.5F,s.position.y-ss.y*0.5F});
        include({s.position.x+ss.x*0.5F,s.position.y+ss.y*0.5F});
    }
    if (minx>maxx) {camera_={};camera_.zoom=55;return;}
    camera_.x=(minx+maxx)*0.5F;
    camera_.y=(miny+maxy)*0.5F;
    const float spanx=std::max(2.0F,maxx-minx+3.0F), spany=std::max(2.0F,maxy-miny+3.0F);
    const float workspace_w=std::max(100.0F,static_cast<float>(width_)-sidebar_width-inspector_width);
    const float workspace_h=std::max(100.0F,static_cast<float>(height_)-topbar_height-statusbar_height);
    camera_.zoom=std::clamp(std::min(workspace_w/spanx,workspace_h/spany),15.0F,110.0F);
}

void Editor::save_current() {
    project_.description().sim_paused=!running_;
    project_.save_chip(current_chip_name_);
    project_.save_project_description();
    set_status("SAVED "+current_chip_name_);
}

void Editor::set_status(std::string text,double seconds) {
    status_=std::move(text);
    status_until_=now_+seconds;
}

void Editor::open_selected_custom_chip() {
    if (!selected_hierarchy_) return;
    const auto* sub=resolve_selection(*selected_hierarchy_);
    if (!sub || !project_.chips().find(sub->name)) return;
    switch_chip(sub->name,true);
    frame_all();
    set_status("ENTERED "+sub->name+" - BACK RETURNS TO PARENT",3.0);
}

bool Editor::handle_palette_click(Vec2 screen) {
    const auto bounds=palette_bounds(width_,height_);
    if (!bounds.contains(screen)) { palette_open_=false; return true; }
    const int visible=static_cast<int>((bounds.h-124.0F)/32.0F);
    const int start=std::max(0,palette_index_-visible/2);
    for (int i=0;i<visible && start+i<static_cast<int>(palette_items_.size());++i) {
        Rect row{bounds.x+16.0F,bounds.y+122.0F+static_cast<float>(i)*32.0F,bounds.w-32.0F,30.0F};
        if (row.contains(screen)) { palette_index_=start+i; place_palette_item(); return true; }
    }
    if (palette_close_bounds(bounds).contains(screen)) {palette_open_=false;return true;}
    return true;
}

bool Editor::handle_comparison_click(Vec2 screen) {
    if(!comparison_mode_) return false;
    const auto layout=make_editor_layout(width_,height_);
    if(!layout.workspace.contains(screen)) return false;
    const auto b=comparison_buttons(layout);
    running_=false;
    if(b.previous_half.contains(screen)){comparison_half(true,false);set_status("LEFT: HALF STEP");return true;}
    if(b.both_half.contains(screen)){comparison_half(true,true);set_status("BOTH: HALF STEP");return true;}
    if(b.current_half.contains(screen)){comparison_half(false,true);set_status("RIGHT: HALF STEP");return true;}
    if(b.previous_cycle.contains(screen)){comparison_cycle(true,false);set_status("LEFT: CYCLE");return true;}
    if(b.both_cycle.contains(screen)){comparison_cycle(true,true);set_status("BOTH: CYCLE");return true;}
    if(b.current_cycle.contains(screen)){comparison_cycle(false,true);set_status("RIGHT: CYCLE");return true;}
    if(b.reset.contains(screen)){comparison_reset();set_status("COMPARISON RESET");return true;}
    if(b.fit.contains(screen)){comparison_fit();set_status("COMPARISON CAMERAS FIT");return true;}
    if(b.link.contains(screen)){comparison_cameras_linked_=!comparison_cameras_linked_;set_status(comparison_cameras_linked_?"COMPARISON CAMERAS LINKED":"COMPARISON CAMERAS INDEPENDENT");return true;}
    if(b.left_previous.contains(screen)){comparison_shift(true,-1);return true;}
    if(b.left_next.contains(screen)){comparison_shift(true,1);return true;}
    if(b.swap.contains(screen)){comparison_swap();return true;}
    if(b.right_previous.contains(screen)){comparison_shift(false,-1);return true;}
    if(b.right_next.contains(screen)){comparison_shift(false,1);return true;}
    return true;
}

bool Editor::handle_ui_click(Vec2 screen) {
    if (show_help_) {
        const auto bounds=help_bounds(width_,height_);
        if (help_close_bounds(bounds).contains(screen) || !bounds.contains(screen)) show_help_=false;
        return true;
    }
    if (palette_open_) return handle_palette_click(screen);
    if (comparison_mode_ && handle_comparison_click(screen)) return true;

    // Left project explorer.
    if (screen.x < sidebar_width && screen.y >= topbar_height && screen.y < static_cast<float>(height_)-statusbar_height) {
        auto names=project_.chips().names();
        std::sort(names.begin(),names.end());
        std::vector<std::string> foundations,boards,cpus,blocks;
        for (const auto& name:names) {
            if (starts_with_icase(name,"FOUNDATION-")) foundations.push_back(name);
            else if (starts_with_icase(name,"BOARD") || starts_with_icase(name,"MBOARD")) boards.push_back(name);
            else if (starts_with_icase(name,"CPU")) cpus.push_back(name);
            else blocks.push_back(name);
        }
        float y=topbar_height+76.0F-sidebar_scroll_;
        const float view_top=topbar_height+66.0F;
        const float view_bottom=static_cast<float>(height_)-statusbar_height;
        auto group=[&](std::string_view, const std::vector<std::string>& items, bool* expanded=nullptr) -> bool {
            Rect heading{12.0F,y,sidebar_width-24.0F,26.0F};
            if (expanded && heading.y+heading.h>=view_top && heading.y<=view_bottom && heading.contains(screen)) {*expanded=!*expanded;return true;}
            y+=30.0F;
            if (expanded && !*expanded) {y+=8.0F; return false;}
            for (const auto& name:items) {
                Rect row{12.0F,y,sidebar_width-24.0F,26.0F};
                if (row.y+row.h>=view_top && row.y<=view_bottom && row.contains(screen)) {switch_chip(name,true);frame_all();set_status("OPENED "+name,2.0);return true;}
                y+=28.0F;
            }
            y+=8.0F;
            return false;
        };
        if (group("FOUNDATIONS",foundations,&foundations_expanded_)) return true;
        if (group("CPU BOARDS",boards)) return true;
        if (group("ARCHITECTURES",cpus,&cpu_views_expanded_)) return true;
        if (group("BUILDING BLOCKS",blocks,&building_blocks_expanded_)) return true;
        return true;
    }

    // Top toolbar.
    if (screen.y < topbar_height && screen.x >= sidebar_width && screen.x <= static_cast<float>(width_)-inspector_width) {
        const auto t = make_editor_layout(width_, height_).toolbar;
        if (t.back.contains(screen)) {
            if(!navigation_stack_.empty()){auto n=navigation_stack_.back();navigation_stack_.pop_back();switch_chip(n,false);frame_all();}
            return true;
        }
        if (t.fit.contains(screen)) {frame_all();return true;}
        if (t.add.contains(screen)) {open_palette();return true;}
        if (t.explore.contains(screen)) {enter_mode(Mode::Explore);set_status("EXPLORE: LMB TOGGLE INPUTS, RMB INSPECT, MMB PAN");return true;}
        if (t.move.contains(screen)) {enter_mode(Mode::Move);set_status("MOVE: DRAG COMPONENTS");return true;}
        if (t.wire.contains(screen)) {enter_mode(Mode::Wire);set_status("WIRE: CLICK A SOURCE AND TARGET PIN");return true;}
        if (t.compare.contains(screen)) {toggle_comparison();return true;}
        if (t.run.contains(screen)) {running_=!running_;return true;}
        if (t.half.contains(screen)) {running_=false;half_clock();set_status("HALF CLOCK");return true;}
        if (t.cycle.contains(screen)) {running_=false;cycle_clock();set_status("ONE CPU CYCLE");return true;}
        if (t.inst.contains(screen)) {running_=false;instruction_clock();set_status("ONE ISA INSTRUCTION RETIRED");return true;}
        if (t.reset.contains(screen)) {running_=false;reset_execution();return true;}
        if (t.help.contains(screen)) {show_help_=true;return true;}
        if (t.save.contains(screen)) {save_current();return true;}
        return true;
    }

    // Inspector action buttons.
    const float inspector_x=static_cast<float>(width_)-inspector_width;
    if (screen.x >= inspector_x && screen.y >= topbar_height && screen.y < static_cast<float>(height_)-statusbar_height) {
        if (!selected_hierarchy_ && !selected_pin_ && starts_with_icase(current_chip_name_,"FOUNDATION-")) {
            auto names=project_.chips().names();
            std::vector<std::string> foundations;
            for(const auto& name:names) if(starts_with_icase(name,"FOUNDATION-")) foundations.push_back(name);
            std::sort(foundations.begin(),foundations.end());
            auto it=std::find(foundations.begin(),foundations.end(),current_chip_name_);
            if(it!=foundations.end()){
                const std::size_t index=static_cast<std::size_t>(std::distance(foundations.begin(),it));
                Rect prev{inspector_x+14.0F,topbar_height+132.0F,145.0F,32.0F};
                Rect next{inspector_x+169.0F,topbar_height+132.0F,161.0F,32.0F};
                if(prev.contains(screen) && index>0){switch_chip(foundations[index-1],true);frame_all();return true;}
                if(next.contains(screen) && index+1<foundations.size()){switch_chip(foundations[index+1],true);frame_all();return true;}
            }
        }
        if (selected_hierarchy_) {
            const ChipDescription* parent_circuit=nullptr;
            const auto* selected=resolve_selection(*selected_hierarchy_,&parent_circuit);
            if(!selected) return true;
            const bool custom=project_.chips().find(selected->name)!=nullptr;
            const bool root_edit=selected_hierarchy_->parent_path.empty();
            float y=topbar_height+164.0F;
            if (custom) {
                Rect open{inspector_x+14.0F,y,inspector_width-28.0F,34.0F};
                if (open.contains(screen)) {open_selected_custom_chip();return true;}
                y+=44.0F;
            }
            if(root_edit) {
                constexpr float swatch=26.0F;
                constexpr float gap=6.0F;
                const float swatches_y=y+23.0F;
                for(std::size_t i=0;i<chip_colour_presets.size();++i){
                    Rect colour_rect{inspector_x+14.0F+static_cast<float>(i)*(swatch+gap),swatches_y,swatch,swatch};
                    if(colour_rect.contains(screen)){
                        for(auto& instance:chip_->subchips) if(instance.id==selected->id){
                            const auto c=chip_colour_presets[i];
                            instance.colour_override=Color{c.r,c.g,c.b,c.a};
                            project_.save_chip(current_chip_name_);
                            set_status("RECOLOURED INSTANCE "+instance.name);
                            break;
                        }
                        return true;
                    }
                }
                y+=59.0F;
                Rect del{inspector_x+14.0F,y,inspector_width-28.0F,34.0F};
                if (del.contains(screen)) {delete_selected();return true;}
            }
        }
        return true;
    }
    return false;
}

void Editor::update_input(double) {
#ifdef DLS_HEADLESS_EDITOR
    return;
#else
    now_=glfwGetTime();
    int window_width=1, window_height=1;
    glfwGetWindowSize(window_,&window_width,&window_height);
    glfwGetFramebufferSize(window_,&width_,&height_);
    double window_cursor_x=0.0, window_cursor_y=0.0;
    glfwGetCursorPos(window_,&window_cursor_x,&window_cursor_y);
    // GLFW cursor positions are in window coordinates while rendering is in
    // framebuffer pixels. Convert once here so high-DPI displays do not make
    // hit boxes, panels and tooltips drift away from what is actually drawn.
    cursor_x_=window_cursor_x*static_cast<double>(width_)/std::max(window_width,1);
    cursor_y_=window_cursor_y*static_cast<double>(height_)/std::max(window_height,1);
    const Vec2 mouse{static_cast<float>(cursor_x_),static_cast<float>(cursor_y_)};
    const bool lmb=mouse_pressed(window_,GLFW_MOUSE_BUTTON_LEFT);
    const bool rmb=mouse_pressed(window_,GLFW_MOUSE_BUTTON_RIGHT);
    const bool mmb=mouse_pressed(window_,GLFW_MOUSE_BUTTON_MIDDLE);
    const bool lmb_down=lmb&&!previous_lmb_;
    const bool lmb_up=!lmb&&previous_lmb_;
    const bool rmb_down=rmb&&!previous_rmb_;

    if (scroll_delta_!=0.0) {
        if (palette_open_) {
            if (!palette_items_.empty()) palette_index_=std::clamp(palette_index_-static_cast<int>(scroll_delta_*2.0),0,static_cast<int>(palette_items_.size())-1);
        } else if (mouse.x < sidebar_width && mouse.y >= topbar_height && mouse.y < static_cast<float>(height_)-statusbar_height && !show_help_) {
            sidebar_scroll_=std::clamp(sidebar_scroll_-static_cast<float>(scroll_delta_)*42.0F,
                                       0.0F,sidebar_max_scroll());
        } else if (comparison_mode_ && !show_help_) {
            const auto views=comparison_viewports(make_editor_layout(width_,height_));
            const float factor=std::pow(1.12F,static_cast<float>(scroll_delta_));
            auto zoom_side=[&](Camera& camera, Camera& other, Rect viewport)->bool {
                const auto canvas=comparison_canvas(viewport);
                if(!canvas.contains(mouse)) return false;
                const Vec2 center{canvas.x+canvas.w*0.5F,canvas.y+canvas.h*0.5F};
                auto to_world=[&](const Camera& c){
                    return Vec2{c.x+(mouse.x-center.x)/c.zoom, c.y-(mouse.y-center.y)/c.zoom};
                };
                const Vec2 before=to_world(camera);
                const float old_zoom=camera.zoom;
                const Vec2 old_center{camera.x,camera.y};
                camera.zoom=std::clamp(camera.zoom*factor,6.0F,5000.0F);
                const Vec2 after=to_world(camera);
                camera.x += before.x-after.x;
                camera.y += before.y-after.y;
                if(comparison_cameras_linked_) {
                    const float applied=camera.zoom/old_zoom;
                    other.zoom=std::clamp(other.zoom*applied,6.0F,5000.0F);
                    other.x += camera.x-old_center.x;
                    other.y += camera.y-old_center.y;
                }
                return true;
            };
            if(!zoom_side(comparison_previous_camera_,comparison_current_camera_,views.previous))
                zoom_side(comparison_current_camera_,comparison_previous_camera_,views.current);
        } else if (in_workspace(mouse) && !show_help_) {
            const Vec2 before=screen_to_world(mouse);
            camera_.zoom=std::clamp(camera_.zoom*std::pow(1.12F,static_cast<float>(scroll_delta_)),6.0F,5000.0F);
            const Vec2 after=screen_to_world(mouse);
            camera_.x += before.x-after.x;
            camera_.y += before.y-after.y;
        }
        scroll_delta_=0;
    }

    // Camera navigation is deliberately independent from inspection/editing:
    // hold the middle mouse button anywhere in the workspace and drag. In
    // comparison mode each pane has its own camera; LINK CAMS mirrors the same
    // world-space pan/zoom delta to the other pane.
    if (!show_help_ && !palette_open_ && mmb) {
        if(comparison_mode_) {
            const auto views=comparison_viewports(make_editor_layout(width_,height_));
            auto pan_side=[&](Camera& camera, Camera& other, Rect viewport)->bool {
                const auto canvas=comparison_canvas(viewport);
                if(!canvas.contains(mouse)) return false;
                const float dx=-static_cast<float>(cursor_x_-previous_cursor_x_)/camera.zoom;
                const float dy= static_cast<float>(cursor_y_-previous_cursor_y_)/camera.zoom;
                camera.x += dx; camera.y += dy;
                if(comparison_cameras_linked_) { other.x += dx; other.y += dy; }
                return true;
            };
            if(!pan_side(comparison_previous_camera_,comparison_current_camera_,views.previous))
                pan_side(comparison_current_camera_,comparison_previous_camera_,views.current);
        } else if(in_workspace(mouse)) {
            camera_.x -= static_cast<float>(cursor_x_-previous_cursor_x_)/camera_.zoom;
            camera_.y += static_cast<float>(cursor_y_-previous_cursor_y_)/camera_.zoom;
        }
    }

    const bool space=pressed(window_,GLFW_KEY_SPACE);
    if (space&&!previous_space_&&!palette_open_) running_=!running_;
    previous_space_=space;
    const bool period=pressed(window_,GLFW_KEY_PERIOD);
    if (period&&!previous_period_&&!palette_open_) {running_=false;cycle_clock();set_status("ONE CPU CYCLE");}
    previous_period_=period;
    const bool comma=pressed(window_,GLFW_KEY_COMMA);
    if (comma&&!previous_comma_&&!palette_open_) {running_=false;half_clock();set_status("HALF CLOCK");}
    previous_comma_=comma;
    const bool slash=pressed(window_,GLFW_KEY_SLASH);
    if (slash&&!previous_slash_&&!palette_open_) {running_=false;instruction_clock();set_status("ONE ISA INSTRUCTION RETIRED");}
    previous_slash_=slash;
    const bool rkey=pressed(window_,GLFW_KEY_R);
    if (rkey&&!previous_r_&&!palette_open_&&!show_help_) {running_=false;reset_execution();}
    previous_r_=rkey;

    const bool pkey=pressed(window_,GLFW_KEY_P);
    if (pkey&&!previous_p_&&!show_help_) { if(palette_open_) palette_open_=false; else open_palette(); }
    previous_p_=pkey;
    const bool akey=pressed(window_,GLFW_KEY_A);
    if (akey&&!previous_a_&&!palette_open_&&!show_help_) open_palette();
    previous_a_=akey;
    const bool fkey=pressed(window_,GLFW_KEY_F);
    if(fkey&&!previous_f_&&!palette_open_) toggle_fullscreen();
    previous_f_=fkey;
    const bool home=pressed(window_,GLFW_KEY_HOME);
    if(home&&!previous_home_&&!palette_open_&&!show_help_) frame_all();
    previous_home_=home;
    const bool gkey=pressed(window_,GLFW_KEY_G); if(gkey&&!previous_g_&&!palette_open_&&!show_help_)show_grid_=!show_grid_; previous_g_=gkey;
    const bool zkey=pressed(window_,GLFW_KEY_Z);
    if(zkey&&!previous_z_&&!palette_open_&&!show_help_){semantic_zoom_=!semantic_zoom_;set_status(semantic_zoom_?"SEMANTIC ZOOM ON":"SEMANTIC ZOOM OFF");}
    previous_z_=zkey;
    const bool ckey=pressed(window_,GLFW_KEY_C);
    if(ckey&&!previous_c_&&!palette_open_&&!show_help_) toggle_comparison();
    previous_c_=ckey;
    const bool hkey=pressed(window_,GLFW_KEY_H); if(hkey&&!previous_h_&&!palette_open_)show_help_=!show_help_; previous_h_=hkey;
    const bool ekey=pressed(window_,GLFW_KEY_E); if(ekey&&!previous_e_&&!palette_open_&&!show_help_)enter_mode(Mode::Explore); previous_e_=ekey;
    const bool mkey=pressed(window_,GLFW_KEY_M); if(mkey&&!previous_m_&&!palette_open_&&!show_help_)enter_mode(Mode::Move); previous_m_=mkey;
    const bool wkey=pressed(window_,GLFW_KEY_W); if(wkey&&!previous_w_&&!palette_open_&&!show_help_)enter_mode(Mode::Wire); previous_w_=wkey;

    const bool del=pressed(window_,GLFW_KEY_DELETE); if(del&&!previous_delete_&&!palette_open_&&!show_help_)delete_selected(); previous_delete_=del;
    const bool back=pressed(window_,GLFW_KEY_BACKSPACE);
    if(back&&!previous_backspace_) {
        if (palette_open_ && !palette_query_.empty()) {palette_query_.pop_back();update_palette_items();}
        else if(!palette_open_&&!show_help_&&!navigation_stack_.empty()) {auto n=navigation_stack_.back();navigation_stack_.pop_back();switch_chip(n,false);frame_all();}
    }
    previous_backspace_=back;
    const bool esc=pressed(window_,GLFW_KEY_ESCAPE);
    if(esc&&!previous_escape_) {
        if (show_help_) show_help_=false;
        else if (palette_open_) palette_open_=false;
        else if (pending_pin_) pending_pin_.reset();
        else enter_mode(Mode::Explore);
    }
    previous_escape_=esc;
    const bool up=pressed(window_,GLFW_KEY_UP); if(up&&!previous_up_&&palette_open_&&!palette_items_.empty())palette_index_=std::max(0,palette_index_-1); previous_up_=up;
    const bool down=pressed(window_,GLFW_KEY_DOWN); if(down&&!previous_down_&&palette_open_&&!palette_items_.empty())palette_index_=std::min(static_cast<int>(palette_items_.size())-1,palette_index_+1); previous_down_=down;
    const bool enter=pressed(window_,GLFW_KEY_ENTER); if(enter&&!previous_enter_&&palette_open_)place_palette_item(); previous_enter_=enter;
    const bool skey=pressed(window_,GLFW_KEY_S);
    const bool ctrl=pressed(window_,GLFW_KEY_LEFT_CONTROL)||pressed(window_,GLFW_KEY_RIGHT_CONTROL);
    if(skey&&!previous_s_&&ctrl&&!show_help_)save_current(); previous_s_=skey;

    if (lmb_down && handle_ui_click(mouse)) {
        previous_lmb_=lmb; previous_rmb_=rmb; previous_mmb_=mmb;
        previous_cursor_x_=cursor_x_; previous_cursor_y_=cursor_y_;
        return;
    }

    // RMB is inspection. It never pans and never mutates the circuit. A second
    // right click on the same custom component enters it, preserving the old
    // single-click/double-click exploration flow without stealing LMB.
    if (!palette_open_ && !show_help_ && !comparison_mode_ && rmb_down && in_workspace(mouse)) {
        if (auto hit=hit_hierarchy_subchip(mouse)) {
            selected_hierarchy_=*hit;
            selected_subchip_=hit->parent_path.empty()?std::optional<int>{hit->subchip_id}:std::nullopt;
            selected_pin_.reset();
            const double now=glfwGetTime();
            if(last_clicked_hierarchy_==hit && now-last_click_time_<0.40) open_selected_custom_chip();
            last_clicked_hierarchy_=*hit;
            last_clicked_subchip_=selected_subchip_;
            last_click_time_=now;
            set_status(hit->parent_path.empty()
                ? "INSPECTING COMPONENT - RIGHT CLICK AGAIN TO ENTER CUSTOM CHIP"
                : "INSPECTING NESTED COMPONENT - RIGHT CLICK AGAIN TO OPEN ITS TYPE",2.5);
        } else {
            selected_subchip_.reset();
            selected_hierarchy_.reset();
            selected_pin_.reset();
        }
    }

    if (!palette_open_ && !show_help_ && lmb_down && in_workspace(mouse)) {
        if (mode_==Mode::Wire) {
            if (auto ph=hit_pin(mouse)) begin_or_finish_wire(*ph);
            else {pending_pin_.reset();set_status("WIRE CANCELLED");}
        } else if (mode_==Mode::Explore) {
            // Explore-mode LMB has exactly one purpose: change an exposed
            // one-bit input signal. It does not select/focus chips or pins.
            if (auto ph=hit_pin(mouse); ph && ph->root && ph->source && ph->bit_count==1) {
                simulator_->toggle_root_input(ph->address.pin_owner_id);
                set_status("INPUT TOGGLED - LEFT CLICK AGAIN TO TOGGLE BACK",2.5);
            }
        } else if (mode_==Mode::Move) {
            if (auto sub=hit_subchip(mouse)) {
                selected_subchip_=sub;
                selected_hierarchy_=HierarchySelection{{},*sub};
                selected_pin_.reset();
                const Vec2 w=screen_to_world(mouse);
                for (auto& s:chip_->subchips) if(s.id==*sub){drag_offset_={s.position.x-w.x,s.position.y-w.y};break;}
                dragging_subchip_=sub;
            } else {
                selected_subchip_.reset();
                selected_hierarchy_.reset();
                selected_pin_.reset();
            }
        }
    }

    if (!show_help_ && !palette_open_ && mode_==Mode::Move && lmb && dragging_subchip_) {
        const Vec2 w=screen_to_world(mouse);
        for(auto& s:chip_->subchips) if(s.id==*dragging_subchip_){s.position={w.x+drag_offset_.x,w.y+drag_offset_.y};break;}
    }
    if(lmb_up&&dragging_subchip_) {
        const int moved=*dragging_subchip_;
        for(auto& wire:chip_->wires) {
            if(wire.source.pin_owner_id!=moved && wire.target.pin_owner_id!=moved) continue;
            const auto source=address_world(wire.source);
            const auto target=address_world(wire.target);
            wire.points=orthogonal_wire_points(source,target);
            // A direct endpoint route has no meaningful branch-segment anchor.
            if(wire.connected_wire_index<0) wire.connected_wire_segment_index=-1;
        }
        dragging_subchip_.reset();rebuild_simulator();set_status("COMPONENT MOVED");
    }

    hovered_pin_=(!palette_open_&&!show_help_&&in_workspace(mouse)) ? hit_pin(mouse,9.0F) : std::nullopt;

    previous_lmb_=lmb;
    previous_rmb_=rmb;
    previous_mmb_=mmb;
    previous_cursor_x_=cursor_x_;
    previous_cursor_y_=cursor_y_;

#endif
}
void Editor::update_simulation(double dt) {
    if(!running_ || show_help_ || palette_open_) return;
    if (execution_ || multicpu_execution_) {
        // Two half-edges make one architectural clock. Keeping the half edges
        // explicit means the gate circuit and the architecture trace advance
        // together and the user can stop on either level.
        clock_accumulator_ += dt * auto_clock_hz_ * 2.0;
        int guard = 0;
        while (clock_accumulator_ >= 1.0 && guard++ < 32) {
            half_clock();
            clock_accumulator_ -= 1.0;
        }
        return;
    }
    accumulator_ += dt * static_cast<double>(std::max(1,project_.description().sim_target_steps_per_second));
    int count=0;
    constexpr int max_steps=64;
    while(accumulator_>=1.0&&count<max_steps){simulator_->step();accumulator_-=1.0;++count;}
}

void Editor::draw_grid() {
    if(!show_grid_) return;
    const float px=camera_.zoom;
    float spacing=1.0F;
    while(px*spacing<18.0F) spacing*=2.0F;
    const Vec2 a=screen_to_world({sidebar_width,topbar_height});
    const Vec2 b=screen_to_world({static_cast<float>(width_)-inspector_width,static_cast<float>(height_)-statusbar_height});
    const float minx=std::min(a.x,b.x),maxx=std::max(a.x,b.x),miny=std::min(a.y,b.y),maxy=std::max(a.y,b.y);
    const UiColor grid=rgb8(0x333333);
    const UiColor axis=rgb8(0x555555);
    for(float x=std::floor(minx/spacing)*spacing;x<=maxx;x+=spacing) {
        const auto s0=world_to_screen({x,miny});
        const auto s1=world_to_screen({x,maxy});
        renderer_.line(s0.x,s0.y,s1.x,s1.y,1,x==0.0F?axis:grid);
    }
    for(float y=std::floor(miny/spacing)*spacing;y<=maxy;y+=spacing) {
        const auto s0=world_to_screen({minx,y});
        const auto s1=world_to_screen({maxx,y});
        renderer_.line(s0.x,s0.y,s1.x,s1.y,1,y==0.0F?axis:grid);
    }
}


Vec2 Editor::hierarchy_address_world(const ChipDescription& circuit, PinAddress address, Vec2 origin, float scale) const {
    if (address.pin_id == 0) {
        for (const auto& pin : circuit.input_pins) if (pin.id == address.pin_owner_id)
            return {origin.x + pin.position.x*scale, origin.y + pin.position.y*scale};
        for (const auto& pin : circuit.output_pins) if (pin.id == address.pin_owner_id)
            return {origin.x + pin.position.x*scale, origin.y + pin.position.y*scale};
    }
    for (const auto& sub : circuit.subchips) {
        if (sub.id != address.pin_owner_id) continue;
        const auto type=type_description(sub.name);
        if (!type) break;
        auto pin_pos=[&](PinDirection direction, const std::vector<PinDescription>& pins)->std::optional<Vec2>{
            for(std::size_t i=0;i<pins.size();++i) if(pins[i].id==address.pin_id) {
                const auto o=symbol_pin_offset(*type,direction,i,pins.size());
                return Vec2{origin.x+(sub.position.x+o.x)*scale, origin.y+(sub.position.y+o.y)*scale};
            }
            return std::nullopt;
        };
        if(auto v=pin_pos(PinDirection::Input,type->input_pins)) return *v;
        if(auto v=pin_pos(PinDirection::Output,type->output_pins)) return *v;
    }
    return origin;
}

std::vector<Vec2> Editor::wire_route_world(const ChipDescription& circuit, const WireDescription& wire, Vec2 origin, float scale) const {
    const Vec2 source=hierarchy_address_world(circuit,wire.source,origin,scale);
    const Vec2 target=hierarchy_address_world(circuit,wire.target,origin,scale);
    if(wire.points.size()<2) {
        auto fallback=orthogonal_wire_points(source,target);
        return fallback;
    }
    std::vector<Vec2> route;
    route.reserve(wire.points.size());
    route.push_back(source);
    for(std::size_t i=1;i+1<wire.points.size();++i)
        route.push_back({origin.x+wire.points[i].x*scale,origin.y+wire.points[i].y*scale});
    route.push_back(target);
    route.erase(std::unique(route.begin(),route.end(),[](Vec2 a,Vec2 b){
        return std::abs(a.x-b.x)<1e-5F && std::abs(a.y-b.y)<1e-5F;
    }),route.end());
    return route;
}

void Editor::draw_hierarchy(const ChipDescription& circuit, Vec2 origin, float scale,
                            std::vector<int>& instance_path, float alpha, int depth) {
    if (depth > semantic_max_depth_ || alpha < 0.025F || scale*camera_.zoom < 1.0F) return;

    // Semantic zoom may expose thousands of descendants. Cull in screen space
    // *before* resolving signals or generating vertices; an off-screen custom
    // chip contains only geometry fitted inside its own symbol rectangle.
    constexpr float cull_margin=24.0F;
    const float view_left=sidebar_width-cull_margin;
    const float view_right=static_cast<float>(width_)-inspector_width+cull_margin;
    const float view_top=topbar_height-cull_margin;
    const float view_bottom=static_cast<float>(height_)-statusbar_height+cull_margin;
    auto rect_visible=[&](float x,float y,float w,float h){
        return x+w>=view_left && x<=view_right && y+h>=view_top && y<=view_bottom;
    };
    auto segment_visible=[&](Vec2 a,Vec2 b){
        const float x=std::min(a.x,b.x), y=std::min(a.y,b.y);
        return rect_visible(x,y,std::max(std::abs(a.x-b.x),1.0F),std::max(std::abs(a.y-b.y),1.0F));
    };

    // Functional-region overlays are project metadata, not electrical objects.
    // CPU stages keep these groups at stable X positions across the entire
    // evolution so arbitrary A->B comparisons preserve spatial meaning.
    struct FunctionalGroupBox { std::string name; Rect bounds; bool initialized{}; };
    std::vector<FunctionalGroupBox> functional_groups;
    for(const auto& sub:circuit.subchips) {
        if(!sub.group || sub.group->empty()) continue;
        const auto* type=type_description(sub.name); if(!type) continue;
        const auto center_world=Vec2{origin.x+sub.position.x*scale,origin.y+sub.position.y*scale};
        const auto center=world_to_screen(center_world);
        const auto symbol=symbol_size(*type);
        const Rect body{center.x-symbol.x*scale*camera_.zoom*0.5F,
                        center.y-symbol.y*scale*camera_.zoom*0.5F,
                        symbol.x*scale*camera_.zoom, symbol.y*scale*camera_.zoom};
        auto it=std::find_if(functional_groups.begin(),functional_groups.end(),[&](const FunctionalGroupBox& g){return g.name==*sub.group;});
        if(it==functional_groups.end()) { functional_groups.push_back({*sub.group,body,true}); continue; }
        const float x0=std::min(it->bounds.x,body.x), y0=std::min(it->bounds.y,body.y);
        const float x1=std::max(it->bounds.x+it->bounds.w,body.x+body.w);
        const float y1=std::max(it->bounds.y+it->bounds.h,body.y+body.h);
        it->bounds={x0,y0,x1-x0,y1-y0};
    }
    for(const auto& group:functional_groups) {
        Rect box{group.bounds.x-9.0F,group.bounds.y-23.0F,group.bounds.w+18.0F,group.bounds.h+32.0F};
        if(!rect_visible(box.x,box.y,box.w,box.h)) continue;
        renderer_.rect(box.x,box.y,box.w,box.h,with_alpha(panel_alt,alpha*0.16F));
        renderer_.rect_outline(box.x,box.y,box.w,box.h,1.0F,with_alpha(panel_border,alpha*0.86F));
        if(box.w>42.0F && box.h>24.0F) {
            renderer_.rect(box.x+1.0F,box.y+1.0F,std::max(0.0F,box.w-2.0F),18.0F,with_alpha(panel,alpha*0.34F));
            auto label=fit_component_label(renderer_,functional_group_caption(group.name),std::max(24.0F,box.w-10.0F),0.70F,0.54F);
            renderer_.text(box.x+5.0F,box.y+4.0F,label.text,label.scale,with_alpha(text_dim,alpha*0.98F));
        }
    }

    // Draw this circuit's local nets first, so child symbols and their internals sit above them.
    // Saved routes may legitimately reuse a trunk for one electrical net, but
    // independent nets must not occupy the same visible track. Assign parallel
    // screen-space lanes before drawing so dense generated circuits stay readable.
    std::vector<std::vector<Vec2>> screen_routes;
    screen_routes.reserve(circuit.wires.size());
    for(const auto& wire:circuit.wires) {
        auto route=wire_route_world(circuit,wire,origin,scale);
        for(auto& point:route) point=world_to_screen(point);
        screen_routes.push_back(std::move(route));
    }
    screen_routes=tracked_wire_routes(std::move(screen_routes),wire_net_ids(circuit));
    for(std::size_t wire_index=0;wire_index<circuit.wires.size();++wire_index) {
        const auto& wire=circuit.wires[wire_index];
        const auto& route=screen_routes[wire_index];
        bool visible=false;
        for(std::size_t i=1;i<route.size();++i) visible=visible || segment_visible(route[i-1],route[i]);
        if(!visible) continue;
        // Resolve a live signal only after the route survives culling. Deep
        // zoom otherwise spends more time walking simulator instance paths
        // for invisible wires than drawing visible circuitry.
        SignalValue signal = instance_path.empty()
            ? model_signal_for_address(wire.source).value_or(simulator_->observed_signal(wire.source))
            : simulator_->observed_signal(instance_path,wire.source);
        auto c=with_alpha(signal_color(signal),alpha);
        const float width=std::clamp(2.25F*std::sqrt(std::max(scale,0.15F)),1.0F,2.6F);
        for(std::size_t i=1;i<route.size();++i)
            if(segment_visible(route[i-1],route[i])) draw_wire_segment(renderer_,route[i-1],route[i],width,c);
    }

    for(const auto& sub:circuit.subchips) {
        const auto type=type_description(sub.name); if(!type) continue;
        const auto center_world=Vec2{origin.x+sub.position.x*scale,origin.y+sub.position.y*scale};
        const auto center=world_to_screen(center_world);
        const auto symbol=symbol_size(*type);
        const float w=symbol.x*scale*camera_.zoom, h=symbol.y*scale*camera_.zoom;
        if(!rect_visible(center.x-w*0.5F,center.y-h*0.5F,w,h)) continue;
        const bool custom=project_.chips().find(sub.name)!=nullptr;
        const float extent=std::min(w,h);
        const auto transition=semantic_zoom_ && custom ? visible_semantic_transition(extent,depth,editor_workspace_extent(width_,height_),alpha) : SemanticTransition{};
        const float reveal=transition.reveal;
        const float shell_fade=transition.shell_fade;
        const float label_fade=transition.label_fade;
        const float shell_alpha=alpha*(1.0F-shell_fade);
        auto fill=with_alpha(ui_colour(sub.colour_override.value_or(type->colour)),shell_alpha);
        const bool selected_here = selected_hierarchy_ &&
            selected_hierarchy_->parent_path == instance_path &&
            selected_hierarchy_->subchip_id == sub.id;

        DiffKind diff=DiffKind::Retained;
        bool has_diff=false;
        if(const auto kind=architecture_from_chip_name(circuit.name); kind && *kind!=ArchitectureKind::LiteralFde) {
            if(const auto* previous=architecture_peer(static_cast<ArchitectureKind>(static_cast<int>(*kind)-1),circuit.name)) {
                diff=difference_kind(sub,*previous,true);
                has_diff=true;
                if(diff==DiffKind::Added) fill=mix(fill,with_alpha(good,shell_alpha),0.11F);
                else if(diff==DiffKind::Changed) fill=mix(fill,with_alpha(accent,shell_alpha),0.10F);
                else fill=mix(fill,with_alpha(retained_diff,shell_alpha),0.05F);
            }
        }

        UiColor base_border=body_border_colour(fill);
        if(has_diff) base_border=diff==DiffKind::Added?good:(diff==DiffKind::Changed?accent:retained_diff);
        auto border=with_alpha(selected_here?selected_border:base_border,
                               alpha*(0.72F+0.28F*(1.0F-shell_fade)));
        renderer_.rect(center.x-w/2,center.y-h/2,w,h,fill);
        renderer_.rect_outline(center.x-w/2,center.y-h/2,w,h,selected_here?2.8F:(has_diff?2.1F:1.15F),border);
        if(has_diff && w>34.0F && h>20.0F) {
            const char* mark=diff==DiffKind::Added?"+":(diff==DiffKind::Changed?"~":"=");
            const auto mc=diff==DiffKind::Added?good:(diff==DiffKind::Changed?accent:retained_diff);
            renderer_.rect(center.x+w*0.5F-15.0F,center.y-h*0.5F+2.0F,13.0F,13.0F,mix(panel,mc,0.30F));
            renderer_.text(center.x+w*0.5F-12.0F,center.y-h*0.5F+1.0F,mark,0.60F,mc);
        }

        const std::string type_label=!type->short_name.empty()?type->short_name:compact_component_name(sub.name);
        if(shell_alpha>0.08F && w>24.0F && h>18.0F) {
            const float label_alpha=alpha*(1.0F-label_fade);
            const float available=std::max(12.0F,w-10.0F);
            auto fitted=fit_component_label(renderer_,sub.label.value_or(type_label),available,
                std::clamp(scale*camera_.zoom/54.0F,0.78F,1.22F),0.75F);
            auto tc=body_text_colour(fill); tc.a*=label_alpha;
            renderer_.text(center.x-renderer_.text_width(fitted.text,fitted.scale)*0.5F,
                           center.y-renderer_.text_height(fitted.scale)*0.5F,
                           fitted.text,fitted.scale,tc);
        }

        // Storage should remain inspectable as the schematic gets denser. Once
        // a register is large enough on screen, attach a small hexadecimal
        // state badge next to it. For CPU architecture views this comes from
        // the live architectural model; for gate-built storage it comes from Q.
        if(is_register_component(sub.name) && alpha>0.08F && std::min(w,h)>34.0F) {
            if(const auto value=register_value_text(circuit,sub,*type,instance_path); !value.empty()) {
                const float badge_scale=std::clamp(std::min(w,h)/78.0F,0.72F,0.96F);
                const float tw=renderer_.text_width(value,badge_scale,FontFace::Mono);
                const float th=renderer_.text_height(badge_scale,FontFace::Mono);
                const float bw=tw+12.0F, bh=th+7.0F;
                float bx=center.x+w*0.5F+5.0F;
                float by=center.y-h*0.5F-2.0F;
                const float right=static_cast<float>(width_)-inspector_width-5.0F;
                if(bx+bw>right) bx=center.x-w*0.5F-bw-5.0F;
                if(by<topbar_height+4.0F) by=center.y+h*0.5F+4.0F;
                renderer_.rect(bx,by,bw,bh,with_alpha(panel,alpha*0.92F));
                renderer_.rect_outline(bx,by,bw,bh,1.0F,with_alpha(accent,alpha*0.72F));
                renderer_.text_mono(bx+6.0F,by+3.0F,value,badge_scale,with_alpha(text_primary,alpha));
            }
        }

        // Explicit external pins remain visible while the package fades.
        auto draw_pin=[&](PinDirection direction,const std::vector<PinDescription>& pins){
            for(std::size_t i=0;i<pins.size();++i){
                const auto o=symbol_pin_offset(*type,direction,i,pins.size());
                const auto wp=Vec2{center_world.x+o.x*scale,center_world.y+o.y*scale};
                const auto sp=world_to_screen(wp);
                const PinAddress address{pins[i].id,sub.id};
                const auto sig=instance_path.empty()
                    ? model_signal_for_address(address).value_or(simulator_->observed_signal(address))
                    : simulator_->observed_signal(instance_path,address);
                renderer_.circle(sp.x,sp.y,std::clamp(3.5F*std::sqrt(std::max(scale,0.2F)),1.4F,4.0F),with_alpha(signal_color(sig),alpha));
            }
        };
        draw_pin(PinDirection::Input,type->input_pins);
        draw_pin(PinDirection::Output,type->output_pins);

        if(reveal>0.01F && custom) {
            const auto b=circuit_bounds(*type);
            const float spanx=std::max(0.5F,b[2]-b[0]), spany=std::max(0.5F,b[3]-b[1]);
            const float fit=std::min(symbol.x*0.82F/spanx,symbol.y*0.72F/spany);
            const float child_scale=scale*fit;
            const Vec2 bc{(b[0]+b[2])*0.5F,(b[1]+b[3])*0.5F};
            const Vec2 child_origin{center_world.x-bc.x*child_scale,center_world.y-bc.y*child_scale};
            // Bridge the public symbol pins to the authored internal root-pin
            // positions. The external wire terminates at the symbol edge, while
            // the child circuit's own wire begins at its saved root pin. These
            // are intentionally different coordinate systems, so the reveal
            // needs an explicit electrical/visual portal between them.
            auto portal=[&](PinDirection direction,const std::vector<PinDescription>& pins){
                for(std::size_t i=0;i<pins.size();++i){
                    const auto edge_o=symbol_pin_offset(*type,direction,i,pins.size());
                    const Vec2 edge_world{center_world.x+edge_o.x*scale,center_world.y+edge_o.y*scale};
                    const Vec2 inner_world{child_origin.x+pins[i].position.x*child_scale,
                                           child_origin.y+pins[i].position.y*child_scale};
                    const PinAddress parent_address{pins[i].id,sub.id};
                    const auto signal=instance_path.empty()
                        ? model_signal_for_address(parent_address).value_or(simulator_->observed_signal(parent_address))
                        : simulator_->observed_signal(instance_path,parent_address);
                    const auto ea=world_to_screen(edge_world), ia=world_to_screen(inner_world);
                    const auto pc=with_alpha(signal_color(signal),alpha*reveal);
                    const float mid=(ea.x+ia.x)*0.5F;
                    const Vec2 m0{mid,ea.y}, m1{mid,ia.y};
                    if(segment_visible(ea,m0)) draw_wire_segment(renderer_,ea,m0,1.7F,pc);
                    if(segment_visible(m0,m1)) draw_wire_segment(renderer_,m0,m1,1.7F,pc);
                    if(segment_visible(m1,ia)) draw_wire_segment(renderer_,m1,ia,1.7F,pc);
                }
            };
            portal(PinDirection::Input,type->input_pins);
            portal(PinDirection::Output,type->output_pins);

            instance_path.push_back(sub.id);
            draw_hierarchy(*type,child_origin,child_scale,instance_path,alpha*reveal,depth+1);
            instance_path.pop_back();
        }
    }
}

void Editor::draw_wires() {
    if (semantic_zoom_) {
        std::vector<int> instance_path;
        instance_path.reserve(static_cast<std::size_t>(semantic_max_depth_ + 1));
        draw_hierarchy(*chip_,{0.0F,0.0F},1.0F,instance_path,1.0F,0);
        if(pending_pin_){
            auto a=world_to_screen(pending_pin_->world);Vec2 b{static_cast<float>(cursor_x_),static_cast<float>(cursor_y_)};
            const float mid=(a.x+b.x)*0.5F;
            draw_wire_segment(renderer_,a,{mid,a.y},2.2F,accent);
            draw_wire_segment(renderer_,{mid,a.y},{mid,b.y},2.2F,accent);
            draw_wire_segment(renderer_,{mid,b.y},b,2.2F,accent);
        }
        return;
    }
    const auto pins=collect_pins();

    // Keep functional CPU regions visible in MOVE/WIRE modes too.  These are
    // presentation lanes only; drawing them here before the nets preserves the
    // same visual grammar as semantic EXPLORE mode without affecting topology.
    struct FlatFunctionalGroupBox { std::string name; Rect bounds; };
    std::vector<FlatFunctionalGroupBox> flat_groups;
    for(const auto& sub:chip_->subchips) {
        if(!sub.group || sub.group->empty()) continue;
        const auto* type=type_description(sub.name); if(!type) continue;
        const auto center=world_to_screen(sub.position);
        const auto symbol=symbol_size(*type);
        const Rect body{center.x-symbol.x*camera_.zoom*0.5F,
                        center.y-symbol.y*camera_.zoom*0.5F,
                        symbol.x*camera_.zoom,symbol.y*camera_.zoom};
        auto it=std::find_if(flat_groups.begin(),flat_groups.end(),[&](const auto& g){return g.name==*sub.group;});
        if(it==flat_groups.end()) { flat_groups.push_back({*sub.group,body}); continue; }
        const float x0=std::min(it->bounds.x,body.x), y0=std::min(it->bounds.y,body.y);
        const float x1=std::max(it->bounds.x+it->bounds.w,body.x+body.w);
        const float y1=std::max(it->bounds.y+it->bounds.h,body.y+body.h);
        it->bounds={x0,y0,x1-x0,y1-y0};
    }
    for(const auto& group:flat_groups) {
        const Rect box{group.bounds.x-9.0F,group.bounds.y-23.0F,group.bounds.w+18.0F,group.bounds.h+32.0F};
        renderer_.rect(box.x,box.y,box.w,box.h,with_alpha(panel_alt,0.16F));
        renderer_.rect_outline(box.x,box.y,box.w,box.h,1.0F,with_alpha(panel_border,0.86F));
        if(box.w>42.0F && box.h>24.0F) {
            renderer_.rect(box.x+1.0F,box.y+1.0F,std::max(0.0F,box.w-2.0F),18.0F,with_alpha(panel,0.34F));
            auto label=fit_component_label(renderer_,functional_group_caption(group.name),std::max(24.0F,box.w-10.0F),0.70F,0.54F);
            renderer_.text(box.x+5.0F,box.y+4.0F,label.text,label.scale,text_dim);
        }
    }

    std::vector<std::vector<Vec2>> screen_routes;
    screen_routes.reserve(chip_->wires.size());
    for(const auto& wire:chip_->wires) {
        auto route=wire_route_world(*chip_,wire,{0.0F,0.0F},1.0F);
        for(auto& point:route) point=world_to_screen(point);
        screen_routes.push_back(std::move(route));
    }
    screen_routes=tracked_wire_routes(std::move(screen_routes),wire_net_ids(*chip_));
    for(std::size_t wire_index=0;wire_index<chip_->wires.size();++wire_index){
        const auto& w=chip_->wires[wire_index];
        int bits_count=1;
        for(const auto& p:pins)if(p.address.pin_id==w.source.pin_id&&p.address.pin_owner_id==w.source.pin_owner_id){bits_count=p.bit_count;break;}
        const auto wire_signal=model_signal_for_address(w.source).value_or(simulator_->observed_signal(w.source));
        auto c=signal_color(wire_signal);
        const auto& route=screen_routes[wire_index];
        const float width=bits_count>1?3.2F:2.2F;
        for(std::size_t i=1;i<route.size();++i) draw_wire_segment(renderer_,route[i-1],route[i],width,c);
    }
    if(pending_pin_){
        auto a=world_to_screen(pending_pin_->world);Vec2 b{static_cast<float>(cursor_x_),static_cast<float>(cursor_y_)};
        const float mid=(a.x+b.x)*0.5F;
        draw_wire_segment(renderer_,a,{mid,a.y},2.2F,accent);
        draw_wire_segment(renderer_,{mid,a.y},{mid,b.y},2.2F,accent);
        draw_wire_segment(renderer_,{mid,b.y},b,2.2F,accent);
    }
}

void Editor::draw_subchips() {
    if (semantic_zoom_) return;
    const bool show_pin_names=project_.description().chip_pin_names_display_mode!=0;
    for(const auto& sub:chip_->subchips){
        auto type=type_description(sub.name);if(!type)continue;
        const auto center=world_to_screen(sub.position);
        const auto symbol=symbol_size(*type);
        const float w=symbol.x*camera_.zoom,h=symbol.y*camera_.zoom;
        UiColor fill=ui_colour(sub.colour_override.value_or(type->colour));
        bool has_diff=false;
        DiffKind diff=DiffKind::Retained;
        if(const auto kind=architecture_from_chip_name(chip_->name); kind && *kind!=ArchitectureKind::LiteralFde) {
            if(const auto* previous=architecture_peer(static_cast<ArchitectureKind>(static_cast<int>(*kind)-1),chip_->name)) {
                diff=difference_kind(sub,*previous,true);
                has_diff=true;
                if(diff==DiffKind::Added) fill=mix(fill,good,0.11F);
                else if(diff==DiffKind::Changed) fill=mix(fill,accent,0.10F);
                else fill=mix(fill,retained_diff,0.05F);
            }
        }
        const bool selected=selected_hierarchy_ && selected_hierarchy_->parent_path.empty() && selected_hierarchy_->subchip_id==sub.id;
        UiColor border=selected?selected_border:(has_diff?(diff==DiffKind::Added?good:(diff==DiffKind::Changed?accent:retained_diff)):body_border_colour(fill));
        const UiColor body_text=body_text_colour(fill);

        renderer_.rect(center.x-w/2,center.y-h/2,w,h,fill);
        renderer_.rect_outline(center.x-w/2,center.y-h/2,w,h,selected?2.6F:(has_diff?2.1F:1.4F),border);
        if(has_diff && w>34.0F && h>20.0F) {
            const char* mark=diff==DiffKind::Added?"+":(diff==DiffKind::Changed?"~":"=");
            const auto mc=diff==DiffKind::Added?good:(diff==DiffKind::Changed?accent:retained_diff);
            renderer_.rect(center.x+w*0.5F-15.0F,center.y-h*0.5F+2.0F,13.0F,13.0F,mix(panel,mc,0.30F));
            renderer_.text(center.x+w*0.5F-12.0F,center.y-h*0.5F+1.0F,mark,0.60F,mc);
        }

        const std::string type_label=!type->short_name.empty()?type->short_name:compact_component_name(sub.name);
        const bool has_role=sub.label && !sub.label->empty() && *sub.label!=sub.name && lower(*sub.label)!=lower(type_label);
        const float available=std::max(12.0F,w-10.0F);
        const float preferred=std::clamp(camera_.zoom/54.0F,0.92F,1.34F);

        const std::string live_probe = execution_ && sub.label ? execution_->probe_text(semantic_identity(sub)) : std::string{};
        if(has_role && h>=64.0F && !live_probe.empty()){
            auto role=fit_component_label(renderer_,*sub.label,available,std::min(preferred,1.00F),0.84F);
            auto kind=fit_component_label(renderer_,type_label,available,std::min(preferred,1.04F),0.90F);
            auto probe=fit_component_label(renderer_,live_probe,available,std::min(preferred,0.90F),0.76F);
            const float rh=renderer_.text_height(role.scale), kh=renderer_.text_height(kind.scale), ph=renderer_.text_height(probe.scale);
            const float block_h=rh+3.0F+kh+4.0F+ph;
            const float top=center.y-block_h*0.5F;
            renderer_.text(center.x-renderer_.text_width(role.text,role.scale)*0.5F,top,role.text,role.scale,body_text);
            UiColor secondary=body_text;secondary.a=0.72F;
            renderer_.text(center.x-renderer_.text_width(kind.text,kind.scale)*0.5F,top+rh+3.0F,kind.text,kind.scale,secondary);
            renderer_.text_mono(center.x-renderer_.text_width(probe.text,probe.scale,FontFace::Mono)*0.5F,top+rh+3.0F+kh+4.0F,probe.text,probe.scale,accent);
        }else if(has_role && h>=52.0F){
            auto role=fit_component_label(renderer_,*sub.label,available,std::min(preferred,1.02F),0.84F);
            auto kind=fit_component_label(renderer_,type_label,available,std::min(preferred*1.08F,1.28F),0.92F);
            const float role_w=renderer_.text_width(role.text,role.scale);
            const float kind_w=renderer_.text_width(kind.text,kind.scale);
            const float block_h=renderer_.text_height(role.scale)+4.0F+renderer_.text_height(kind.scale);
            const float top=center.y-block_h*0.5F;
            renderer_.text(center.x-role_w*0.5F,top,role.text,role.scale,body_text);
            UiColor secondary=body_text;secondary.a=0.78F;
            renderer_.text(center.x-kind_w*0.5F,top+renderer_.text_height(role.scale)+4.0F,kind.text,kind.scale,secondary);
        }else{
            const std::string primary=has_role?*sub.label:type_label;
            auto label=fit_component_label(renderer_,primary,available,preferred,0.72F);
            const float tw=renderer_.text_width(label.text,label.scale);
            renderer_.text(center.x-tw*0.5F,center.y-renderer_.text_height(label.scale)*0.5F,label.text,label.scale,body_text);
        }

        if(is_register_component(sub.name) && camera_.zoom>=38.0F) {
            if(const auto value=register_value_text(*chip_,sub,*type,{}); !value.empty()) {
                const float vs=0.76F;
                const float tw=renderer_.text_width(value,vs,FontFace::Mono);
                float bx=center.x+w*0.5F+5.0F;
                if(bx+tw+12.0F>static_cast<float>(width_)-inspector_width-4.0F) bx=center.x-w*0.5F-tw-17.0F;
                const float by=center.y-h*0.5F;
                renderer_.rect(bx,by,tw+12.0F,19.0F,panel);
                renderer_.rect_outline(bx,by,tw+12.0F,19.0F,1.0F,accent);
                renderer_.text_mono(bx+6.0F,by+3.0F,value,vs,text_primary);
            }
        }

        if(show_pin_names && camera_.zoom>=44.0F){
            constexpr float pin_text_scale=0.82F;
            const float max_pin_width=std::max(22.0F,w*0.36F);
            for(std::size_t i=0;i<type->input_pins.size();++i){
                const auto& pin=type->input_pins[i];
                if(generic_pin_name(pin.name) && selected_subchip_!=sub.id) continue;
                const auto o=symbol_pin_offset(*type,PinDirection::Input,i,type->input_pins.size());
                const auto ps=world_to_screen({sub.position.x+o.x,sub.position.y+o.y});
                auto fitted=fit_component_label(renderer_,pin_caption(pin),max_pin_width,pin_text_scale,0.76F);
                const float tw=renderer_.text_width(fitted.text,fitted.scale);
                renderer_.text(ps.x-9.0F-tw,ps.y-renderer_.text_height(fitted.scale)*0.5F,fitted.text,fitted.scale,text_primary);
            }
            for(std::size_t i=0;i<type->output_pins.size();++i){
                const auto& pin=type->output_pins[i];
                if(generic_pin_name(pin.name) && selected_subchip_!=sub.id) continue;
                const auto o=symbol_pin_offset(*type,PinDirection::Output,i,type->output_pins.size());
                const auto ps=world_to_screen({sub.position.x+o.x,sub.position.y+o.y});
                auto fitted=fit_component_label(renderer_,pin_caption(pin),max_pin_width,pin_text_scale,0.76F);
                renderer_.text(ps.x+9.0F,ps.y-renderer_.text_height(fitted.scale)*0.5F,fitted.text,fitted.scale,text_primary);
            }
        }
    }

    for(const auto& p:collect_pins()){
        if(p.root)continue;
        const auto s=world_to_screen(p.world);
        const auto state=model_signal_for_address(p.address).value_or(simulator_->observed_signal(p.address));
        const auto signal=execution_ && !model_signal_for_address(p.address) ? pin_colour(p.colour) : signal_color(state);
        const float radius=std::clamp(camera_.zoom*0.070F,3.5F,6.0F);
        const auto configured=pin_colour(p.colour);
        if(selected_pin_ && selected_pin_->address.pin_id==p.address.pin_id && selected_pin_->address.pin_owner_id==p.address.pin_owner_id)
            renderer_.circle(s.x,s.y,radius+4.0F,selected_border);
        renderer_.circle(s.x,s.y,radius+2.0F,configured);
        renderer_.circle(s.x,s.y,radius,signal);
    }
}


void Editor::draw_removed_architecture_badges() {
    const auto kind=architecture_from_chip_name(chip_->name);
    if(!kind || *kind==ArchitectureKind::LiteralFde) return;
    const auto* previous=architecture_peer(static_cast<ArchitectureKind>(static_cast<int>(*kind)-1),chip_->name);
    if(!previous) return;

    const auto workspace=make_editor_layout(width_,height_).workspace;
    struct GroupInfo {
        std::string name;
        Rect current_bounds{};
        bool has_current{};
        float old_x_sum{};
        int old_x_count{};
        std::vector<std::string> removed;
    };
    std::vector<GroupInfo> groups;
    auto group_info=[&](std::string_view name)->GroupInfo& {
        auto it=std::find_if(groups.begin(),groups.end(),[&](const GroupInfo& group){return group.name==name;});
        if(it==groups.end()) {
            groups.emplace_back();
            groups.back().name=std::string(name);
            return groups.back();
        }
        return *it;
    };

    // Current hardware owns the drawing area. Removed hardware is represented
    // by a compact group-level badge instead of a full-size ghost component:
    // old components must never obscure or overlap the architecture that is
    // actually being inspected.
    for(const auto& sub:chip_->subchips) {
        if(!sub.group || sub.group->empty()) continue;
        const auto* type=type_description(sub.name); if(!type) continue;
        const auto center=world_to_screen(sub.position);
        const auto size=symbol_size(*type);
        const Rect body{center.x-size.x*camera_.zoom*0.5F,
                        center.y-size.y*camera_.zoom*0.5F,
                        size.x*camera_.zoom,size.y*camera_.zoom};
        auto& info=group_info(*sub.group);
        if(!info.has_current) { info.current_bounds=body; info.has_current=true; }
        else {
            const float x0=std::min(info.current_bounds.x,body.x), y0=std::min(info.current_bounds.y,body.y);
            const float x1=std::max(info.current_bounds.x+info.current_bounds.w,body.x+body.w);
            const float y1=std::max(info.current_bounds.y+info.current_bounds.h,body.y+body.h);
            info.current_bounds={x0,y0,x1-x0,y1-y0};
        }
    }

    for(const auto& old:previous->subchips) {
        const auto role=semantic_identity(old);
        const bool survives=std::any_of(chip_->subchips.begin(),chip_->subchips.end(),[&](const SubChipDescription& current){
            return semantic_identity(current)==role;
        });
        if(survives) continue;
        const std::string group_name=old.group.value_or("REMOVED");
        auto& info=group_info(group_name);
        info.old_x_sum+=world_to_screen(old.position).x;
        ++info.old_x_count;
        info.removed.push_back(old.label.value_or(compact_component_name(old.name)));
    }

    for(auto& info:groups) {
        if(info.removed.empty()) continue;
        std::sort(info.removed.begin(),info.removed.end());
        std::string label;
        if(info.removed.size()==1) label="- "+info.removed.front();
        else label="- "+std::to_string(info.removed.size())+" REMOVED";

        constexpr float scale=0.56F;
        const float text_w=renderer_.text_width(label,scale);
        const float badge_w=std::clamp(text_w+12.0F,44.0F,126.0F);
        constexpr float badge_h=19.0F;
        float cx=info.has_current ? info.current_bounds.x+info.current_bounds.w*0.5F
                                  : (info.old_x_count?info.old_x_sum/static_cast<float>(info.old_x_count):workspace.x+workspace.w*0.5F);
        float y=info.has_current ? info.current_bounds.y+info.current_bounds.h+8.0F : workspace.y+26.0F;
        if(y+badge_h>workspace.y+workspace.h-4.0F && info.has_current)
            y=info.current_bounds.y-badge_h-8.0F;
        float x=std::clamp(cx-badge_w*0.5F,workspace.x+3.0F,workspace.x+workspace.w-badge_w-3.0F);
        y=std::clamp(y,workspace.y+3.0F,workspace.y+workspace.h-badge_h-3.0F);
        renderer_.rect(x,y,badge_w,badge_h,with_alpha(danger,0.11F));
        renderer_.rect_outline(x,y,badge_w,badge_h,1.5F,with_alpha(danger,0.80F));
        auto fit=fit_component_label(renderer_,label,badge_w-8.0F,scale,0.48F);
        renderer_.text(x+(badge_w-renderer_.text_width(fit.text,fit.scale))*0.5F,
                       y+(badge_h-renderer_.text_height(fit.scale))*0.5F,
                       fit.text,fit.scale,danger);
    }
}

void Editor::draw_comparison_hierarchy(const ChipDescription& circuit, const CpuExecution& execution,
                                       const ChipDescription* comparison_peer, bool current_side,
                                       UiRect canvas, const Camera& camera, Vec2 origin, float scale,
                                       float alpha, int depth, int maximum_depth, bool compare_level) {
    if(depth>maximum_depth || alpha<0.025F || scale*camera.zoom<0.85F) return;
    comparison_max_depth_drawn_=std::max(comparison_max_depth_drawn_,depth);

    const Vec2 screen_center{canvas.x+canvas.w*0.5F,canvas.y+canvas.h*0.5F};
    auto map=[&](Vec2 p){return Vec2{screen_center.x+(p.x-camera.x)*camera.zoom,
                                    screen_center.y-(p.y-camera.y)*camera.zoom};};
    auto visible_rect=[&](Rect r){ return rect_intersects(r,canvas); };
    auto line=[&](Vec2 a,Vec2 b,float width,UiColor colour){
        if(clip_line(canvas,a,b)) draw_wire_segment(renderer_,a,b,width,colour);
    };

    // Draw the same stable functional regions in comparison panes. The region
    // itself is neutral; architecture-delta colour belongs to components and
    // semantic wires inside it.
    struct ComparisonGroupBox { std::string name; Rect bounds; };
    std::vector<ComparisonGroupBox> comparison_groups;
    for(const auto& sub:circuit.subchips) {
        if(!sub.group || sub.group->empty()) continue;
        const auto* type=type_description(sub.name); if(!type) continue;
        const Vec2 center_world{origin.x+sub.position.x*scale,origin.y+sub.position.y*scale};
        const auto center=map(center_world);
        const auto symbol=symbol_size(*type);
        const Rect body{center.x-symbol.x*scale*camera.zoom*0.5F,
                        center.y-symbol.y*scale*camera.zoom*0.5F,
                        symbol.x*scale*camera.zoom, symbol.y*scale*camera.zoom};
        auto it=std::find_if(comparison_groups.begin(),comparison_groups.end(),[&](const ComparisonGroupBox& g){return g.name==*sub.group;});
        if(it==comparison_groups.end()) { comparison_groups.push_back({*sub.group,body}); continue; }
        const float x0=std::min(it->bounds.x,body.x), y0=std::min(it->bounds.y,body.y);
        const float x1=std::max(it->bounds.x+it->bounds.w,body.x+body.w);
        const float y1=std::max(it->bounds.y+it->bounds.h,body.y+body.h);
        it->bounds={x0,y0,x1-x0,y1-y0};
    }
    for(const auto& group:comparison_groups) {
        Rect box{group.bounds.x-7.0F,group.bounds.y-20.0F,group.bounds.w+14.0F,group.bounds.h+27.0F};
        const auto clipped=rect_intersection(box,canvas);
        if(clipped.w<=0.0F || clipped.h<=0.0F) continue;
        renderer_.rect(clipped.x,clipped.y,clipped.w,clipped.h,with_alpha(panel_alt,alpha*0.14F));
        renderer_.rect_outline(clipped.x,clipped.y,clipped.w,clipped.h,1.0F,with_alpha(panel_border,alpha*0.84F));
        if(box.w>38.0F && box.y+19.0F>canvas.y && box.y<canvas.y+canvas.h) {
            const Rect header{std::max(box.x,canvas.x),std::max(box.y,canvas.y),
                              std::min(box.x+box.w,canvas.x+canvas.w)-std::max(box.x,canvas.x),18.0F};
            if(header.w>2.0F) renderer_.rect(header.x,header.y,header.w,header.h,with_alpha(panel,alpha*0.32F));
            auto label=fit_component_label(renderer_,functional_group_caption(group.name),std::max(22.0F,std::min(box.w-8.0F,canvas.w-8.0F)),0.66F,0.52F);
            const float tx=std::clamp(box.x+4.0F,canvas.x+3.0F,canvas.x+canvas.w-renderer_.text_width(label.text,label.scale)-3.0F);
            const float ty=std::clamp(box.y+3.0F,canvas.y+2.0F,canvas.y+canvas.h-renderer_.text_height(label.scale)-2.0F);
            renderer_.text(tx,ty,label.text,label.scale,with_alpha(text_dim,alpha*0.98F));
        }
    }

    // Local connectivity is rendered at every revealed level. It deliberately
    // stays quieter than the component bodies so the architecture-delta
    // overlay remains legible, but zooming now exposes the actual saved
    // internal topology rather than only enlarging an opaque block.
    std::vector<std::vector<Vec2>> comparison_routes;
    comparison_routes.reserve(circuit.wires.size());
    for(const auto& wire:circuit.wires) {
        auto route=wire_route_world(circuit,wire,origin,scale);
        for(auto& point:route) point=map(point);
        comparison_routes.push_back(std::move(route));
    }
    comparison_routes=tracked_wire_routes(std::move(comparison_routes),wire_net_ids(circuit));
    for(std::size_t wire_index=0;wire_index<circuit.wires.size();++wire_index) {
        const auto& wire=circuit.wires[wire_index];
        const auto& route=comparison_routes[wire_index];
        auto wc=with_alpha(depth==0?wire_low:text_dim,alpha*(depth==0?0.82F:0.86F));
        float wire_width=1.35F;
        if(compare_level && comparison_peer) {
            const bool retained_wire=has_semantic_wire(*comparison_peer,semantic_wire_identity(circuit,wire));
            wc=with_alpha(retained_wire?retained_diff:(current_side?good:danger),alpha*(retained_wire?0.82F:0.96F));
            wire_width=retained_wire?1.45F:1.95F;
        }
        for(std::size_t i=1;i<route.size();++i) line(route[i-1],route[i],wire_width,wc);
    }

    for(const auto& sub:circuit.subchips) {
        const auto* type=type_description(sub.name); if(!type) continue;
        const Vec2 center_world{origin.x+sub.position.x*scale,origin.y+sub.position.y*scale};
        const auto center=map(center_world);
        const auto symbol=symbol_size(*type);
        const float w=symbol.x*scale*camera.zoom;
        const float h=symbol.y*scale*camera.zoom;
        const Rect body{center.x-w*0.5F,center.y-h*0.5F,w,h};
        if(!visible_rect(body)) continue;

        const bool custom=project_.chips().find(sub.name)!=nullptr;
        const float extent=std::min(w,h);
        const auto transition=semantic_zoom_ && custom ? visible_semantic_transition(extent,depth,std::min(canvas.w,canvas.h),alpha) : SemanticTransition{};
        const float reveal=transition.reveal;
        const float shell_fade=transition.shell_fade;
        const float label_fade=transition.label_fade;
        const float shell_alpha=alpha*(1.0F-shell_fade);

        DiffKind diff=DiffKind::Retained;
        bool has_diff=false;
        const SubChipDescription* peer_sub=nullptr;
        if(compare_level && comparison_peer) {
            peer_sub=find_semantic(*comparison_peer,semantic_identity(sub));
            diff=difference_kind(sub,*comparison_peer,current_side);
            has_diff=true;
        }

        UiColor border=body_border_colour(ui_colour(sub.colour_override.value_or(type->colour)));
        UiColor fill=ui_colour(sub.colour_override.value_or(type->colour));
        const char* badge=nullptr;
        if(has_diff) {
            border=retained_diff;
            fill=mix(fill,retained_diff,0.08F);
            badge="= SAME";
            if(diff==DiffKind::Added){border=good;fill=mix(fill,good,0.13F);badge="+ ADDED";}
            else if(diff==DiffKind::Removed){border=danger;fill=mix(fill,danger,0.13F);badge="- REMOVED";}
            else if(diff==DiffKind::Changed){border=accent;fill=mix(fill,accent,0.13F);badge=current_side?"~ NEW FORM":"~ OLD FORM";}
        }

        const auto clipped=rect_intersection(body,canvas);
        if(clipped.w>0.0F && clipped.h>0.0F) {
            renderer_.rect(clipped.x,clipped.y,clipped.w,clipped.h,with_alpha(fill,shell_alpha));
            // Keep the architecture delta boundary visible even after the
            // package itself becomes transparent. This makes it obvious which
            // revealed network belongs to an added/changed/retained block.
            const float outline_alpha=has_diff ? alpha*(0.62F+0.38F*(1.0F-shell_fade)) : shell_alpha;
            renderer_.rect_outline(clipped.x,clipped.y,clipped.w,clipped.h,
                                   has_diff && diff!=DiffKind::Retained?2.6F:1.35F,
                                   with_alpha(border,outline_alpha));
        }

        if(canvas.contains(center) && shell_alpha>0.07F && w>24.0F && h>18.0F) {
            const auto role=sub.label.value_or(!type->short_name.empty()?type->short_name:compact_component_name(sub.name));
            const auto kind_label=!type->short_name.empty()?type->short_name:compact_component_name(sub.name);
            const float label_w=std::max(18.0F,std::min(w-8.0F,canvas.w-8.0F));
            const float label_alpha=alpha*(1.0F-label_fade);
            auto role_fit=fit_component_label(renderer_,role,label_w,
                std::clamp(scale*camera.zoom/62.0F,0.68F,0.94F),0.54F);
            auto tc=body_text_colour(fill);tc.a*=label_alpha;
            renderer_.text(center.x-renderer_.text_width(role_fit.text,role_fit.scale)*0.5F,
                           center.y-renderer_.text_height(role_fit.scale)*0.5F,
                           role_fit.text,role_fit.scale,tc);
            if(role!=kind_label && h>52.0F && label_fade<0.72F) {
                auto type_fit=fit_component_label(renderer_,kind_label,label_w,0.58F,0.48F);
                auto dc=tc; dc.a*=0.72F;
                renderer_.text(center.x-renderer_.text_width(type_fit.text,type_fit.scale)*0.5F,
                               center.y+13.0F,type_fit.text,type_fit.scale,dc);
            }
        }

        // The diff badge belongs to the abstraction boundary. Fade its body
        // label, but keep a compact marker while internals are being explored.
        if(has_diff && badge && canvas.contains(center) && w>44.0F && h>28.0F) {
            const char* compact=diff==DiffKind::Added?"+":diff==DiffKind::Removed?"-":diff==DiffKind::Changed?"~":"=";
            const std::string text=reveal>0.72F?compact:badge;
            const float bs=reveal>0.72F?0.64F:0.56F;
            const float bw=renderer_.text_width(text,bs)+10.0F;
            const float bx=std::clamp(body.x+4.0F,canvas.x+2.0F,canvas.x+canvas.w-bw-2.0F);
            const float by=std::clamp(body.y+h-18.0F,canvas.y+2.0F,canvas.y+canvas.h-17.0F);
            renderer_.rect(bx,by,bw,15.0F,mix(panel,border,0.28F));
            renderer_.rect_outline(bx,by,bw,15.0F,1.0F,border);
            renderer_.text(bx+5.0F,by+2.0F,text,bs,border);
        }

        if(compare_level && is_register_component(sub.name) && sub.label && alpha>0.08F && std::min(w,h)>34.0F) {
            const auto hex=execution.probe_hex_text(semantic_identity(sub));
            if(!hex.empty()) {
                const float hs=0.66F;
                const float tw=renderer_.text_width(hex,hs,FontFace::Mono);
                float bx=std::clamp(center.x+w*0.5F+3.0F,canvas.x+3.0F,canvas.x+canvas.w-tw-14.0F);
                const float by=std::clamp(center.y-h*0.5F-2.0F,canvas.y+3.0F,canvas.y+canvas.h-18.0F);
                renderer_.rect(bx,by,tw+10.0F,16.0F,with_alpha(panel,alpha*0.94F));
                renderer_.rect_outline(bx,by,tw+10.0F,16.0F,1.0F,with_alpha(border,alpha));
                renderer_.text_mono(bx+5.0F,by+2.0F,hex,hs,with_alpha(text_primary,alpha));
            }
        }

        // Public pins remain explicit while the shell fades. In comparison
        // mode these are structural anchors rather than fake live probes; the
        // architectural model only owns the top-level semantic state.
        auto draw_pin=[&](PinDirection direction,const std::vector<PinDescription>& pins){
            for(std::size_t i=0;i<pins.size();++i) {
                const auto o=symbol_pin_offset(*type,direction,i,pins.size());
                const auto p=map({center_world.x+o.x*scale,center_world.y+o.y*scale});
                if(!canvas.contains(p)) continue;
                renderer_.circle(p.x,p.y,std::clamp(2.8F*std::sqrt(std::max(scale,0.2F)),1.2F,3.5F),
                                 with_alpha(pin_colour(pins[i].colour),alpha));
            }
        };
        draw_pin(PinDirection::Input,type->input_pins);
        draw_pin(PinDirection::Output,type->output_pins);

        if(reveal>0.01F && custom && depth<maximum_depth) {
            const auto b=circuit_bounds(*type);
            const float spanx=std::max(0.5F,b[2]-b[0]), spany=std::max(0.5F,b[3]-b[1]);
            const float fit=std::min(symbol.x*0.82F/spanx,symbol.y*0.72F/spany);
            const float child_scale=scale*fit;
            const Vec2 bc{(b[0]+b[2])*0.5F,(b[1]+b[3])*0.5F};
            const Vec2 child_origin{center_world.x-bc.x*child_scale,center_world.y-bc.y*child_scale};

            // Same pin portals as the ordinary semantic view: external wires
            // terminate at the compact symbol edge, while the authored child
            // circuit starts at its own root-pin coordinates.
            auto portal=[&](PinDirection direction,const std::vector<PinDescription>& pins){
                for(std::size_t i=0;i<pins.size();++i) {
                    const auto edge_o=symbol_pin_offset(*type,direction,i,pins.size());
                    const Vec2 edge_world{center_world.x+edge_o.x*scale,center_world.y+edge_o.y*scale};
                    const Vec2 inner_world{child_origin.x+pins[i].position.x*child_scale,
                                           child_origin.y+pins[i].position.y*child_scale};
                    const auto ea=map(edge_world), ia=map(inner_world);
                    const float mid=(ea.x+ia.x)*0.5F;
                    const auto pc=with_alpha(pin_colour(pins[i].colour),alpha*reveal*0.76F);
                    line(ea,{mid,ea.y},1.35F,pc);
                    line({mid,ea.y},{mid,ia.y},1.35F,pc);
                    line({mid,ia.y},ia,1.35F,pc);
                }
            };
            portal(PinDirection::Input,type->input_pins);
            portal(PinDirection::Output,type->output_pins);

            // If the abstraction boundary represents the same semantic role
            // with a different implementation (for example CPU stage 9 vs
            // CPU stage 10 inside two BOARD views), continue the comparison
            // through that boundary.  Retained identical components keep
            // their native colours instead of turning every NAND blue.
            const ChipDescription* child_peer=nullptr;
            bool child_compare=false;
            if(compare_level && peer_sub && implementation_identity(*peer_sub)!=implementation_identity(sub)) {
                child_peer=type_description(peer_sub->name);
                child_compare=child_peer!=nullptr;
            }
            draw_comparison_hierarchy(*type,execution,child_peer,current_side,canvas,camera,
                                      child_origin,child_scale,alpha*reveal,depth+1,maximum_depth,child_compare);
        }
    }
}

void Editor::draw_comparison_chip(const ChipDescription& circuit, const CpuExecution& execution,
                                  const ChipDescription* comparison_peer,
                                  UiRect viewport, bool current_side, const Camera& camera) {
    renderer_.rect(viewport.x,viewport.y,viewport.w,viewport.h,panel_alt);
    renderer_.rect_outline(viewport.x,viewport.y,viewport.w,viewport.h,1.0F,panel_border);

    const auto kind=execution.architecture();
    renderer_.text(viewport.x+12.0F,viewport.y+8.0F,current_side?"RIGHT":"LEFT",0.72F,
                   current_side?good:text_dim);
    renderer_.text(viewport.x+12.0F,viewport.y+27.0F,std::string(architecture_name(kind)),0.86F,text_primary);
    renderer_.text_mono(viewport.x+12.0F,viewport.y+49.0F,
                        "CLK "+std::string(execution.clock_high()?"1":"0")+
                        "  CYCLE "+std::to_string(execution.cycles())+
                        "  RET "+std::to_string(execution.retired())+
                        "  ZOOM "+std::to_string(static_cast<int>(camera.zoom)),0.68F,text_dim);

    const auto canvas=comparison_canvas(viewport);
    renderer_.rect(canvas.x,canvas.y,canvas.w,canvas.h,background);
    renderer_.rect_outline(canvas.x,canvas.y,canvas.w,canvas.h,1.0F,panel_border);

    const int maximum_depth=project_.hierarchy_depth(circuit.name);
    draw_comparison_hierarchy(circuit,execution,comparison_peer,current_side,canvas,camera,
                              {0.0F,0.0F},1.0F,1.0F,0,maximum_depth,true);

    if(semantic_zoom_) {
        renderer_.text(canvas.x+8.0F,canvas.y+7.0F,
                       "SEMANTIC DEPTH 0/"+std::to_string(maximum_depth)+"  ·  ZOOM TO REVEAL INTERNAL CIRCUITS",
                       0.58F,text_faint);
    }
}

void Editor::draw_comparison() {
    if(!comparison_mode_ || !comparison_previous_ || !comparison_current_) return;
    comparison_max_depth_drawn_=0;
    const auto layout=make_editor_layout(width_,height_);
    const auto b=comparison_buttons(layout);
    const auto views=comparison_viewports(layout);
    renderer_.rect(layout.workspace.x,layout.workspace.y,layout.workspace.w,layout.workspace.h,background);
    draw_button(renderer_,b.previous_half,"LEFT 1/2");
    draw_button(renderer_,b.both_half,"BOTH 1/2",true);
    draw_button(renderer_,b.current_half,"RIGHT 1/2");
    draw_button(renderer_,b.previous_cycle,"LEFT CYCLE");
    draw_button(renderer_,b.both_cycle,"BOTH CYCLE",true);
    draw_button(renderer_,b.current_cycle,"RIGHT CYCLE");
    draw_button(renderer_,b.reset,"RESET");
    draw_button(renderer_,b.fit,"FIT CAMS");
    draw_button(renderer_,b.link,comparison_cameras_linked_?"LINKED CAMS":"FREE CAMS",comparison_cameras_linked_);

    draw_button(renderer_,b.left_previous,"LEFT -");
    draw_button(renderer_,b.left_next,"LEFT +");
    draw_button(renderer_,b.swap,"SWAP",true);
    draw_button(renderer_,b.right_previous,"RIGHT -");
    draw_button(renderer_,b.right_next,"RIGHT +");

    const float ly=layout.workspace.y+131.0F;
    renderer_.rect(layout.workspace.x+12.0F,ly+1.0F,8.0F,8.0F,retained_diff);
    renderer_.text(layout.workspace.x+24.0F,ly,"= SAME",0.62F,retained_diff);
    renderer_.rect(layout.workspace.x+84.0F,ly+1.0F,8.0F,8.0F,good);
    renderer_.text(layout.workspace.x+96.0F,ly,"+ ADDED",0.62F,good);
    renderer_.rect(layout.workspace.x+166.0F,ly+1.0F,8.0F,8.0F,accent);
    renderer_.text(layout.workspace.x+178.0F,ly,"~ CHANGED",0.62F,accent);
    renderer_.rect(layout.workspace.x+270.0F,ly+1.0F,8.0F,8.0F,danger);
    renderer_.text(layout.workspace.x+282.0F,ly,"- REMOVED",0.62F,danger);
    renderer_.text(layout.workspace.x+385.0F,ly,"WHEEL ZOOM / MMB PAN THE PANE UNDER THE CURSOR",0.62F,text_dim);

    const auto* previous=architecture_peer(comparison_previous_->architecture(),current_chip_name_);
    const auto* current=architecture_peer(comparison_current_->architecture(),current_chip_name_);
    if(previous) draw_comparison_chip(*previous,*comparison_previous_,current,views.previous,false,comparison_previous_camera_);
    if(current) draw_comparison_chip(*current,*comparison_current_,previous,views.current,true,comparison_current_camera_);
    const float separator=(views.previous.x+views.previous.w+views.current.x)*0.5F;
    renderer_.line(separator,views.previous.y,separator,layout.workspace.y+layout.workspace.h,1.0F,panel_border);
}

void Editor::draw_root_pins() {
    const bool show_names=project_.description().main_pin_names_display_mode!=0;
    const float workspace_left=sidebar_width+4.0F;
    const float workspace_right=static_cast<float>(width_)-inspector_width-4.0F;
    for(const auto& p:collect_pins()) {
        if(!p.root) continue;
        const auto s=world_to_screen(p.world);
        const auto state=model_signal_for_address(p.address).value_or(simulator_->observed_signal(p.address));
        const auto signal=signal_color(state);
        const auto configured=pin_colour(p.colour);

        const std::string raw_caption=p.bit_count>1?p.label+"["+std::to_string(p.bit_count)+"]":p.label;
        constexpr float label_scale=0.70F;
        const std::string caption=show_names?fit_text(renderer_,raw_caption,label_scale,70.0F):std::string{};
        const float text_w=caption.empty()?0.0F:renderer_.text_width(caption,label_scale);
        const float box_w=std::clamp(text_w+14.0F,32.0F,78.0F);
        const float box_h=24.0F;
        const float desired_x=p.source?s.x:s.x-box_w;
        const float bx=std::clamp(desired_x,workspace_left,workspace_right-box_w);
        const float by=s.y-box_h*0.5F;

        renderer_.rect(bx,by,box_w,box_h,panel_alt);
        renderer_.rect_outline(bx,by,box_w,box_h,1.5F,configured);
        if(!caption.empty()) {
            const float tx=bx+(box_w-renderer_.text_width(caption,label_scale))*0.5F;
            renderer_.text(tx,by+(box_h-renderer_.text_height(label_scale))*0.5F,caption,label_scale,text_primary);
        }
        renderer_.circle(s.x,s.y,5.5F,configured);
        renderer_.circle(s.x,s.y,3.5F,signal);
        if(selected_pin_ && selected_pin_->root && selected_pin_->address.pin_owner_id==p.address.pin_owner_id)
            renderer_.rect_outline(bx-3.0F,by-3.0F,box_w+6.0F,box_h+6.0F,2.0F,selected_border);

        if(p.bit_count>1) {
            const auto value=state.as_unsigned()?std::to_string(*state.as_unsigned()):state.bit_string();
            constexpr float value_scale=0.68F;
            const auto shown=fit_text(renderer_,value,value_scale,box_w-6.0F,FontFace::Mono);
            const float vx=bx+(box_w-renderer_.text_width(shown,value_scale,FontFace::Mono))*0.5F;
            renderer_.text_mono(vx,by+box_h+2.0F,shown,value_scale,text_dim);
        }
    }
}

void Editor::draw_topbar() {
    const float center_width=std::max(0.0F,static_cast<float>(width_)-sidebar_width-inspector_width);
    renderer_.rect(sidebar_width,0,center_width,topbar_height,panel);
    renderer_.line(sidebar_width,topbar_height-1,static_cast<float>(width_)-inspector_width,topbar_height-1,1,panel_border);
    const auto t=make_editor_layout(width_, height_).toolbar;
    const bool compact=width_<1000;
    draw_button(renderer_,t.back,"BACK",false,!navigation_stack_.empty());
    draw_button(renderer_,t.fit,"FIT");
    draw_button(renderer_,t.add,"ADD");
    draw_button(renderer_,t.explore,compact?"EXP":"EXPLORE",mode_==Mode::Explore);
    draw_button(renderer_,t.move,compact?"MV":"MOVE",mode_==Mode::Move);
    draw_button(renderer_,t.wire,compact?"WIR":"WIRE",mode_==Mode::Wire);
    const auto architecture=architecture_from_chip_name(current_chip_name_);
    const bool can_compare=architecture && *architecture!=ArchitectureKind::LiteralFde;
    draw_button(renderer_,t.compare,compact?"CMP":"COMPARE",comparison_mode_,can_compare);
    draw_button(renderer_,t.run,running_?"PAUSE":"RUN",running_);
    const bool has_live_execution=execution_.has_value() || multicpu_execution_.has_value();
    draw_button(renderer_,t.half,"1/2",false,has_live_execution);
    draw_button(renderer_,t.cycle,compact?"CYC":"CYCLE",false,has_live_execution);
    draw_button(renderer_,t.inst,compact?"RET":"RETIRE",false,has_live_execution);
    draw_button(renderer_,t.reset,compact?"RST":"RESET",false,has_live_execution);
    draw_button(renderer_,t.help,compact?"?":"HELP");
    draw_button(renderer_,t.save,"SAVE");
}

void Editor::draw_sidebar() {
    renderer_.rect(0,0,sidebar_width,static_cast<float>(height_),panel);
    renderer_.line(sidebar_width-1,0,sidebar_width-1,static_cast<float>(height_),1,panel_border);
    renderer_.text(14,12,"DLS++",1.24F,accent);
    renderer_.text(14,40,fit_text(renderer_,project_.description().project_name,0.86F,sidebar_width-28.0F),0.86F,text_primary);
    renderer_.text(14,topbar_height+14,"PROJECT EXPLORER",0.90F,text_dim);

    auto names=project_.chips().names();
    std::sort(names.begin(),names.end());
    std::vector<std::string> foundations,boards,cpus,blocks;
    for (const auto& name:names) {
        if (starts_with_icase(name,"FOUNDATION-")) foundations.push_back(name);
        else if (starts_with_icase(name,"BOARD") || starts_with_icase(name,"MBOARD")) boards.push_back(name);
        else if (starts_with_icase(name,"CPU")) cpus.push_back(name);
        else blocks.push_back(name);
    }
    const float view_top=topbar_height+66.0F;
    const float view_bottom=static_cast<float>(height_)-statusbar_height;
    const float max_scroll=sidebar_max_scroll();
    sidebar_scroll_=std::clamp(sidebar_scroll_,0.0F,max_scroll);
    float y=topbar_height+76.0F-sidebar_scroll_;
    auto group=[&](std::string title,const std::vector<std::string>& items,const bool* expanded=nullptr){
        std::string heading=(expanded?(*expanded?"V ":"> "):"")+title+" ("+std::to_string(items.size())+")";
        if(y+26.0F>=view_top && y<=view_bottom)
            renderer_.text(16,y+5,fit_text(renderer_,heading,0.84F,sidebar_width-28.0F),0.84F,text_dim);
        y+=30.0F;
        if(expanded && !*expanded){y+=8.0F;return;}
        for(const auto& name:items){
            if(y+26.0F>=view_top && y<=view_bottom){
                const bool active=name==current_chip_name_;
                if(active)renderer_.rect(12,y,sidebar_width-24,26,accent_soft);
                const auto shown=browser_label(project_.chips().find(name),name);
                renderer_.text(20,y+4,fit_text(renderer_,shown,0.86F,sidebar_width-34.0F),0.86F,active?accent:text_primary);
            }
            y+=28.0F;
        }
        y+=8.0F;
    };
    group("FOUNDATIONS",foundations,&foundations_expanded_);
    group("CPU BOARDS",boards);
    group("ARCHITECTURES",cpus,&cpu_views_expanded_);
    group("BUILDING BLOCKS",blocks,&building_blocks_expanded_);

    if(max_scroll>0.0F){
        const float track_h=view_bottom-view_top-12.0F;
        const float content_height=max_scroll+(view_bottom-view_top);
        const float thumb_h=std::max(36.0F,track_h*(view_bottom-view_top)/content_height);
        const float thumb_y=view_top+6.0F+(track_h-thumb_h)*(sidebar_scroll_/max_scroll);
        renderer_.rect(sidebar_width-5.0F,thumb_y,2.0F,thumb_h,text_faint);
    }
}

void Editor::draw_inspector() {
    const float x=static_cast<float>(width_)-inspector_width;
    renderer_.rect(x,0,inspector_width,static_cast<float>(height_),panel);
    renderer_.line(x,0,x,static_cast<float>(height_),1,panel_border);
    renderer_.text(x+14,14,"INSPECTOR",0.86F,text_dim);
    renderer_.text(x+14,39,fit_text(renderer_,browser_label(project_.chips().find(current_chip_name_),current_chip_name_),0.96F,inspector_width-28.0F),0.96F,text_primary);
    renderer_.line(x+14,topbar_height-1,x+inspector_width-14,topbar_height-1,1,panel_border);

    if(comparison_mode_ && comparison_previous_ && comparison_current_) {
        const auto previous_kind=comparison_previous_->architecture();
        const auto current_kind=comparison_current_->architecture();
        const auto* previous_chip=architecture_peer(previous_kind,current_chip_name_);
        const auto* current_chip=architecture_peer(current_kind,current_chip_name_);
        const bool adjacent_forward=static_cast<int>(current_kind)==static_cast<int>(previous_kind)+1;
        const auto narrative=adjacent_forward?architecture_narrative(current_kind)
                                             :ArchitectureNarrative{
                                                  "ARBITRARY ENDPOINTS MAY SPAN OR REVERSE MULTIPLE TRANSITIONS",
                                                  "THE STRUCTURAL DELTA BELOW IS COMPUTED DIRECTLY FROM THE SELECTED LEFT AND RIGHT ARCHITECTURES",
                                                  "USE ADJACENT LEFT->RIGHT STAGES WHEN YOU WANT THE SINGLE-TRANSITION MOTIVATION / TRADE-OFF TEXT"};
        std::vector<std::string> added, changed, removed;
        int retained=0, retained_wires=0, added_wires=0, removed_wires=0;
        if(previous_chip && current_chip) {
            for(const auto& sub:current_chip->subchips) {
                const auto diff=difference_kind(sub,*previous_chip,true);
                const auto role=sub.label.value_or(compact_component_name(sub.name));
                if(diff==DiffKind::Added) added.push_back(role);
                else if(diff==DiffKind::Changed) {
                    const auto* old=find_semantic(*previous_chip,semantic_identity(sub));
                    const auto old_type=old?compact_component_name(old->name):std::string{"?"};
                    changed.push_back(role+": "+old_type+" -> "+compact_component_name(sub.name));
                } else ++retained;
            }
            for(const auto& sub:previous_chip->subchips) {
                if(!find_semantic(*current_chip,semantic_identity(sub)))
                    removed.push_back(sub.label.value_or(compact_component_name(sub.name)));
            }
            for(const auto& wire:current_chip->wires) {
                if(has_semantic_wire(*previous_chip,semantic_wire_identity(*current_chip,wire))) ++retained_wires;
                else ++added_wires;
            }
            for(const auto& wire:previous_chip->wires)
                if(!has_semantic_wire(*current_chip,semantic_wire_identity(*previous_chip,wire))) ++removed_wires;
        }

        float y=topbar_height+16.0F;
        renderer_.text(x+14,y,"ARCHITECTURE COMPARISON",0.86F,accent); y+=27;
        renderer_.text(x+14,y,fit_text(renderer_,"LEFT   "+std::string(architecture_name(previous_kind)),0.72F,inspector_width-28.0F),0.72F,text_dim); y+=20;
        renderer_.text(x+14,y,fit_text(renderer_,"RIGHT  "+std::string(architecture_name(current_kind)),0.78F,inspector_width-28.0F),0.78F,text_primary); y+=30;
        renderer_.line(x+14,y,x+inspector_width-14,y,1,panel_border); y+=14;

        renderer_.text(x+14,y,"WHAT GOT BETTER",0.78F,good); y+=20;
        for(const auto& line:wrapped_lines(renderer_,narrative.improvement,0.72F,inspector_width-28.0F,FontFace::Ui,3)) {
            renderer_.text(x+14,y,line,0.72F,text_primary); y+=18;
        }
        y+=4;
        renderer_.text(x+14,y,adjacent_forward?"WHY THE PREVIOUS STAGE NEEDED IT":"COMPARISON SCOPE",0.70F,text_dim); y+=18;
        for(const auto& line:wrapped_lines(renderer_,narrative.problem,0.68F,inspector_width-28.0F,FontFace::Ui,2)) {
            renderer_.text(x+14,y,line,0.68F,text_dim); y+=17;
        }
        y+=3;
        renderer_.text(x+14,y,"COST / TRADE-OFF",0.66F,accent); y+=17;
        for(const auto& line:wrapped_lines(renderer_,narrative.cost,0.64F,inspector_width-28.0F,FontFace::Ui,2)) {
            renderer_.text(x+14,y,line,0.64F,text_faint); y+=16;
        }
        y+=4;
        renderer_.line(x+14,y,x+inspector_width-14,y,1,panel_border); y+=13;

        renderer_.text(x+14,y,"STRUCTURAL DELTA",0.76F,text_dim); y+=21;
        auto count_badge=[&](float bx, UiColor color, std::string text){
            renderer_.rect(bx,y,62.0F,18.0F,mix(panel,color,0.20F));
            renderer_.rect_outline(bx,y,62.0F,18.0F,1.0F,color);
            renderer_.text(bx+5.0F,y+3.0F,text,0.60F,color);
        };
        count_badge(x+14,retained_diff,"= "+std::to_string(retained));
        count_badge(x+80,good,"+ "+std::to_string(added.size()));
        count_badge(x+146,accent,"~ "+std::to_string(changed.size()));
        count_badge(x+212,danger,"- "+std::to_string(removed.size()));
        y+=25;
        renderer_.text_mono(x+14,y,"WIRES  ="+std::to_string(retained_wires)+
                            "  +"+std::to_string(added_wires)+
                            "  -"+std::to_string(removed_wires),0.61F,text_dim);
        y+=22;

        auto items=[&](std::string_view title, UiColor color, const std::vector<std::string>& values){
            if(values.empty()) return;
            renderer_.text(x+14,y,std::string(title),0.66F,color); y+=17;
            const std::size_t show=std::min<std::size_t>(values.size(),3);
            for(std::size_t i=0;i<show;++i){
                renderer_.text(x+22,y,fit_text(renderer_,values[i],0.65F,inspector_width-36.0F),0.65F,text_primary); y+=16;
            }
            if(values.size()>show){renderer_.text(x+22,y,"... +"+std::to_string(values.size()-show)+" more",0.62F,text_faint);y+=15;}
            y+=2;
        };
        items("+ ADDED",good,added);
        items("~ CHANGED",accent,changed);
        items("- REMOVED",danger,removed);
        renderer_.text(x+14,y,fit_text(renderer_,"= RETAINED COMPONENTS ARE BLUE IN BOTH PANES",0.62F,inspector_width-28.0F),0.62F,retained_diff); y+=23;
        renderer_.line(x+14,y,x+inspector_width-14,y,1,panel_border); y+=13;

        renderer_.text(x+14,y,"NAVIGATION",0.72F,text_dim); y+=19;
        renderer_.text(x+14,y,"WHEEL = ZOOM PANE UNDER CURSOR",0.64F,text_primary); y+=17;
        renderer_.text(x+14,y,"MMB DRAG = PAN PANE UNDER CURSOR",0.64F,text_primary); y+=17;
        renderer_.text(x+14,y,comparison_cameras_linked_?"CAMERAS: LINKED":"CAMERAS: INDEPENDENT",0.64F,comparison_cameras_linked_?good:accent); y+=21;
        renderer_.text_mono(x+14,y,"LEFT C"+std::to_string(comparison_previous_->cycles())+(comparison_previous_->clock_high()?".5":"")+
                            "  RIGHT C"+std::to_string(comparison_current_->cycles())+(comparison_current_->clock_high()?".5":""),0.66F,text_primary);
        return;
    }

    if (selected_pin_) {
        renderer_.text(x+14,topbar_height+18,"PIN",0.88F,accent);
        renderer_.text(x+14,topbar_height+45,fit_text(renderer_,selected_pin_->label,1.08F,inspector_width-28.0F),1.08F,text_primary);
        renderer_.text(x+14,topbar_height+74,selected_pin_->source?"DIRECTION  SOURCE":"DIRECTION  TARGET",0.84F,text_dim);
        renderer_.text(x+14,topbar_height+96,"WIDTH      "+std::to_string(selected_pin_->bit_count)+" BIT",0.84F,text_dim);
        renderer_.text(x+14,topbar_height+126,"NET SIGNAL",0.84F,text_dim);
        const auto net_signal = model_signal_for_address(selected_pin_->address).value_or(simulator_->observed_signal(selected_pin_->address));
        renderer_.text(x+14,topbar_height+150,format_signal(net_signal),1.00F,signal_color(net_signal));
        float next_y = topbar_height+184;
        if (const auto drive = simulator_->observed_drive(selected_pin_->address)) {
            renderer_.text(x+14,next_y,"THIS PIN DRIVES",0.84F,text_dim);
            renderer_.text(x+14,next_y+24,format_signal(*drive),0.98F,signal_color(*drive));
            next_y += 58;
        }
        if(selected_pin_->root&&selected_pin_->source&&selected_pin_->bit_count==1){
            renderer_.text(x+14,next_y,"CLICK THE PIN TO TOGGLE IT",0.82F,text_dim);
        }
        return;
    }

    if (selected_hierarchy_) {
        const ChipDescription* parent_circuit=nullptr;
        const auto* selected=resolve_selection(*selected_hierarchy_,&parent_circuit);
        if(selected){
            const auto type=type_description(selected->name);
            const bool custom=project_.chips().find(selected->name)!=nullptr;
            const bool root_edit=selected_hierarchy_->parent_path.empty();
            renderer_.text(x+14,topbar_height+18,root_edit?"COMPONENT":"NESTED COMPONENT",0.88F,accent);
            renderer_.text(x+14,topbar_height+45,fit_text(renderer_,selected->label.value_or(selected->name),1.08F,inspector_width-28.0F),1.08F,text_primary);
            renderer_.text(x+14,topbar_height+74,fit_text(renderer_,"TYPE  "+selected->name,0.84F,inspector_width-28.0F),0.84F,text_dim);
            renderer_.text(x+14,topbar_height+96,"ID    "+std::to_string(selected->id)+
                           "   DEPTH "+std::to_string(selected_hierarchy_->parent_path.size()),0.84F,text_dim);
            float meta_y=topbar_height+118.0F;
            if(selected->group && !selected->group->empty()) {
                renderer_.text(x+14,meta_y,fit_text(renderer_,"GROUP "+*selected->group,0.80F,inspector_width-28.0F),0.80F,text_dim);
                meta_y+=22.0F;
            }
            if(selected->semantic_id) {
                renderer_.text_mono(x+14,meta_y,fit_text(renderer_,"ROLE  "+*selected->semantic_id,0.72F,inspector_width-28.0F,FontFace::Mono),0.72F,text_faint);
                meta_y+=22.0F;
            }
            if(type) renderer_.text(x+14,meta_y,"PINS  "+std::to_string(type->input_pins.size())+" IN / "+
                                    std::to_string(type->output_pins.size())+" OUT",0.84F,text_dim);
            if(type) meta_y+=22.0F;
            float by=meta_y+24.0F;
            if (execution_ && selected->label) {
                const auto probe=execution_->probe_text(semantic_identity(*selected));
                const auto hex=execution_->probe_hex_text(semantic_identity(*selected));
                if(!probe.empty() || !hex.empty()){
                    renderer_.text(x+14,by,"LIVE VALUE",0.80F,text_dim);by+=22;
                    if(!hex.empty()){renderer_.text_mono(x+14,by,hex,0.92F,accent);by+=22;}
                    if(!probe.empty()){renderer_.text_mono(x+14,by,fit_text(renderer_,probe,0.76F,inspector_width-28.0F,FontFace::Mono),0.76F,text_primary);by+=30;}
                }
            }
            if(custom){
                draw_button(renderer_,{x+14,by,inspector_width-28,34},"OPEN INSIDE");
                by+=44;
            }
            if(root_edit){
                renderer_.text(x+14,by,"INSTANCE COLOUR",0.80F,text_dim);
                by+=23;
                constexpr float swatch=26.0F;
                constexpr float gap=6.0F;
                for(std::size_t i=0;i<chip_colour_presets.size();++i){
                    const auto c=chip_colour_presets[i];
                    renderer_.rect(x+14+static_cast<float>(i)*(swatch+gap),by,swatch,swatch,c);
                    renderer_.rect_outline(x+14+static_cast<float>(i)*(swatch+gap),by,swatch,swatch,1.0F,panel_border);
                }
                by+=36;
                draw_button(renderer_,{x+14,by,inspector_width-28,34},"DELETE COMPONENT",false,true);
                by+=54;
            } else {
                renderer_.text(x+14,by,"NESTED INSTANCE IS READ-ONLY HERE",0.72F,text_faint);
                by+=30;
            }
            if(type && (!type->description.empty() || !type->math_model.empty())){
                if(!type->description.empty()){
                    renderer_.text(x+14,by,"MODEL",0.80F,text_dim);by+=20;
                    for(const auto& line:wrapped_lines(renderer_,type->description,0.76F,inspector_width-28.0F,FontFace::Ui,2)){
                        renderer_.text(x+14,by,line,0.76F,text_primary);by+=19;
                    }
                }
                if(!type->math_model.empty()){
                    renderer_.text_mono(x+14,by,fit_text(renderer_,type->math_model,0.76F,inspector_width-28.0F,FontFace::Mono),0.76F,accent);by+=24;
                }
            }
            renderer_.text(x+14,by,"TIP",0.84F,text_dim);by+=20;
            renderer_.text(x+14,by,fit_text(renderer_,custom?"ZOOM DEEPER OR RMB AGAIN TO OPEN":"RMB SELECTS THE DEEPEST VISIBLE BLOCK",0.76F,inspector_width-28.0F),0.76F,text_faint);
            return;
        }
    }

    if(starts_with_icase(current_chip_name_,"FOUNDATION-")) {
        auto names=project_.chips().names();
        std::vector<std::string> foundations;
        for(const auto& name:names) if(starts_with_icase(name,"FOUNDATION-")) foundations.push_back(name);
        std::sort(foundations.begin(),foundations.end());
        const auto it=std::find(foundations.begin(),foundations.end(),current_chip_name_);
        const std::size_t index=it==foundations.end()?0:static_cast<std::size_t>(std::distance(foundations.begin(),it));

        renderer_.text(x+14,topbar_height+18,"FOUNDATION "+std::to_string(index+1)+" / "+std::to_string(foundations.size()),0.88F,accent);
        const float text_width=inspector_width-28.0F;
        const auto description_lines=wrapped_lines(renderer_,chip_->description,0.84F,text_width,FontFace::Ui,2);
        float fy=topbar_height+46;
        for(const auto& line:description_lines){renderer_.text(x+14,fy,line,0.84F,text_primary);fy+=21;}
        fy+=7;
        renderer_.text(x+14,fy,"MATHEMATICAL MODEL",0.80F,text_dim);fy+=22;
        const auto math_lines=wrapped_lines(renderer_,chip_->math_model,0.76F,text_width,FontFace::Mono,3);
        for(const auto& line:math_lines){renderer_.text(x+14,fy,line,0.76F,accent,FontFace::Mono);fy+=19;}
        fy+=10;
        draw_button(renderer_,{x+14,fy,145,32},"PREVIOUS",false,index>0);
        draw_button(renderer_,{x+169,fy,161,32},"NEXT",false,index+1<foundations.size());
        fy+=48;
        renderer_.line(x+14,fy,x+inspector_width-14,fy,1,panel_border);fy+=18;
        renderer_.text(x+14,fy,"HOW TO EXPLORE",0.82F,text_dim);fy+=24;
        renderer_.text(x+14,fy,fit_text(renderer_,"LMB INPUT TERMINALS TO TOGGLE",0.78F,inspector_width-28.0F),0.78F,text_primary);fy+=24;
        renderer_.text(x+14,fy,fit_text(renderer_,"RMB A BLOCK TO INSPECT; RMB AGAIN TO OPEN",0.72F,inspector_width-28.0F),0.72F,text_primary);fy+=24;
        renderer_.text(x+14,fy,fit_text(renderer_,"WHEEL / Z REVEALS INTERNAL LEVELS",0.76F,inspector_width-28.0F),0.76F,text_primary);fy+=24;
        renderer_.text(x+14,fy,fit_text(renderer_,"BACK RETURNS TO THE PARENT CIRCUIT",0.76F,inspector_width-28.0F),0.76F,text_dim);fy+=32;
        renderer_.line(x+14,fy,x+inspector_width-14,fy,1,panel_border);fy+=18;
        renderer_.text(x+14,fy,"STRUCTURE   DEPTH "+std::to_string(semantic_max_depth_),0.82F,text_dim);fy+=24;
        renderer_.text(x+14,fy,"SUBCHIPS  "+std::to_string(chip_->subchips.size()),0.80F,text_primary);fy+=22;
        renderer_.text(x+14,fy,"WIRES     "+std::to_string(chip_->wires.size()),0.80F,text_primary);fy+=22;
        renderer_.text(x+14,fy,"INPUTS    "+std::to_string(chip_->input_pins.size()),0.80F,text_primary);fy+=22;
        renderer_.text(x+14,fy,"OUTPUTS   "+std::to_string(chip_->output_pins.size()),0.80F,text_primary);
        return;
    }

    renderer_.text(x+14,topbar_height+18,"CHIP OVERVIEW   DEPTH "+std::to_string(semantic_max_depth_),0.88F,accent);
    renderer_.text(x+14,topbar_height+48,"SUBCHIPS  "+std::to_string(chip_->subchips.size()),0.88F,text_primary);
    renderer_.text(x+14,topbar_height+72,"WIRES     "+std::to_string(chip_->wires.size()),0.88F,text_primary);
    renderer_.text(x+14,topbar_height+96,"INPUTS    "+std::to_string(chip_->input_pins.size()),0.88F,text_primary);
    renderer_.text(x+14,topbar_height+120,"OUTPUTS   "+std::to_string(chip_->output_pins.size()),0.88F,text_primary);
    float execution_heading_y=topbar_height+170.0F;
    if(const auto kind=architecture_from_chip_name(current_chip_name_); kind && current_chip_name_.starts_with("CPU-") && *kind!=ArchitectureKind::LiteralFde) {
        const auto* previous=architecture_chip(static_cast<ArchitectureKind>(static_cast<int>(*kind)-1));
        int same=0,added=0,changed=0,removed=0;
        if(previous){
            for(const auto& sub:chip_->subchips){
                const auto diff=difference_kind(sub,*previous,true);
                if(diff==DiffKind::Added)++added; else if(diff==DiffKind::Changed)++changed; else ++same;
            }
            for(const auto& old:previous->subchips) if(!find_semantic(*chip_,semantic_identity(old))) ++removed;
        }
        const auto narrative=architecture_narrative(*kind);
        renderer_.line(x+14,topbar_height+145,x+inspector_width-14,topbar_height+145,1,panel_border);
        float dy=topbar_height+158.0F;
        renderer_.text(x+14,dy,"WHAT CHANGED VS PREVIOUS",0.72F,text_dim);dy+=21;
        renderer_.text(x+14,dy,"= "+std::to_string(same),0.66F,retained_diff);
        renderer_.text(x+65,dy,"+ "+std::to_string(added),0.66F,good);
        renderer_.text(x+116,dy,"~ "+std::to_string(changed),0.66F,accent);
        renderer_.text(x+167,dy,"- "+std::to_string(removed),0.66F,danger);dy+=22;
        renderer_.text(x+14,dy,"BLUE SAME   GREEN NEW   AMBER CHANGED",0.58F,text_faint);dy+=16;
        renderer_.text(x+14,dy,"RED - BADGE = REMOVED FROM PREVIOUS STAGE",0.58F,text_faint);dy+=22;
        renderer_.text(x+14,dy,"WHAT GOT BETTER",0.68F,good);dy+=18;
        for(const auto& line:wrapped_lines(renderer_,narrative.improvement,0.64F,inspector_width-28.0F,FontFace::Ui,2)){
            renderer_.text(x+14,dy,line,0.64F,text_primary);dy+=16;
        }
        execution_heading_y=dy+13.0F;
    } else {
        renderer_.line(x+14,topbar_height+145,x+inspector_width-14,topbar_height+145,1,panel_border);
    }
    renderer_.text(x+14,execution_heading_y,"EXECUTION",0.88F,text_dim);
    if (execution_) {
        renderer_.text(x+14,execution_heading_y+24,fit_text(renderer_,std::string(architecture_name(execution_->architecture())),0.84F,inspector_width-28.0F),0.84F,accent);
        const bool block_model = execution_->architecture()==ArchitectureKind::HardwiredControl || execution_->architecture()>=ArchitectureKind::Pipeline5;
        renderer_.text(x+14,execution_heading_y+43,block_model?"LIVE BLOCK MODEL VIEW":"GATE VIEW + LIVE ISA TRACE",0.72F,block_model?text_dim:good);
        renderer_.text(x+14,execution_heading_y+62,fit_text(renderer_,"PHASE  "+execution_->debug().phase,0.82F,inspector_width-28.0F),0.82F,text_primary);
        renderer_.text(x+14,execution_heading_y+80,"CLK "+std::string(execution_->clock_high()?"1":"0")+
                       "  CYCLE "+std::to_string(execution_->cycles())+
                       "  RET "+std::to_string(execution_->retired()),0.80F,text_dim,FontFace::Mono);
        char regs[128]{};
        std::snprintf(regs,sizeof(regs),"PC %02X  A %02X  B %02X  MAR %02X  %s",
                      execution_->state().pc,execution_->state().a,execution_->state().b,
                      execution_->state().ram_address,execution_->state().halted?"HALT":"RUN");
        renderer_.text_mono(x+14,execution_heading_y+100,regs,0.80F,text_primary);

        const auto execution_layout=make_execution_inspector_layout(height_,execution_heading_y);
        if (execution_layout.compact) {
            float cy=execution_layout.internal_state.y;
            renderer_.line(x+14,cy-8,x+inspector_width-14,cy-8,1,panel_border);
            renderer_.text(x+14,cy,"STATE",0.80F,text_dim); cy+=21.0F;
            int shown_lines=0;
            for(const auto& line:execution_->debug().lines) {
                for(const auto& wrapped:wrapped_lines(renderer_,line,0.72F,inspector_width-28.0F,FontFace::Mono,2)) {
                    if(cy+18.0F>execution_layout.program.y-8.0F || shown_lines==4) break;
                    renderer_.text_mono(x+14,cy,wrapped,0.72F,text_primary);
                    cy+=17.0F;
                    ++shown_lines;
                }
                if(shown_lines==4) break;
            }
            if(execution_layout.program.h>=34.0F) {
                const float py=execution_layout.program.y;
                renderer_.line(x+14,py-6.0F,x+inspector_width-14,py-6.0F,1,panel_border);
                const int pc=execution_->state().pc;
                char current[128]{};
                std::snprintf(current,sizeof(current),"PC %02X  %04X  %s",pc,
                    execution_->program().code[static_cast<std::size_t>(pc)],
                    disassemble_instruction(execution_->program().code[static_cast<std::size_t>(pc)]).c_str());
                renderer_.text_mono(x+14,py+4.0F,fit_text(renderer_,current,0.74F,inspector_width-28.0F,FontFace::Mono),0.74F,accent);
            }
            return;
        }

        float y=execution_layout.internal_state.y;
        renderer_.line(x+14,y-8,x+inspector_width-14,y-8,1,panel_border);
        renderer_.text(x+14,y,"INTERNAL STATE",0.84F,text_dim); y+=22;
        const int state_lines=std::max(1,std::min(12,static_cast<int>((execution_layout.internal_state.h-28.0F)/18.0F)));
        int state_shown=0;
        for (const auto& line : execution_->debug().lines) {
            for(const auto& wrapped:wrapped_lines(renderer_,line,0.78F,inspector_width-28.0F,FontFace::Mono,2)) {
                if(state_shown>=state_lines || y+18.0F>execution_layout.internal_state.y+execution_layout.internal_state.h) break;
                renderer_.text_mono(x+14,y,wrapped,0.78F,text_primary);
                y+=18;
                ++state_shown;
            }
            if(state_shown>=state_lines) break;
        }

        const float program_y=execution_layout.program.y;
        renderer_.line(x+14,program_y-10,x+inspector_width-14,program_y-10,1,panel_border);
        renderer_.text(x+14,program_y,"PROGRAM",0.84F,text_dim);
        float py=program_y+22;
        const int pc=execution_->state().pc;
        const int first=std::max(0,pc-2);
        const int program_lines=std::max(1,std::min(7,static_cast<int>((execution_layout.program.h-26.0F)/18.0F)));
        for(int i=0;i<program_lines && first+i<256;++i){
            const int address=first+i;
            char buf[96]{};
            std::snprintf(buf,sizeof(buf),"%c %02X  %04X  %s",address==pc?'>':' ',address,
                          execution_->program().code[static_cast<std::size_t>(address)],
                          disassemble_instruction(execution_->program().code[static_cast<std::size_t>(address)]).c_str());
            renderer_.text_mono(x+14,py,fit_text(renderer_,buf,0.78F,inspector_width-28.0F,FontFace::Mono),0.78F,address==pc?accent:text_primary);py+=18;
        }

        const float memory_y=execution_layout.memory.y;
        renderer_.line(x+14,memory_y-8.0F,x+inspector_width-14,memory_y-8.0F,1,panel_border);
        renderer_.text(x+14,memory_y,"DISPLAY",0.78F,text_dim);
        const float pixel=4.0F;
        const float dx=x+14.0F;
        const float dy=memory_y+20.0F;
        for(int yy=0;yy<16;++yy)for(int xx=0;xx<16;++xx){
            const bool on=execution_->state().display[static_cast<std::size_t>(yy)*16U+static_cast<std::size_t>(xx)]!=0;
            renderer_.rect(dx+static_cast<float>(xx)*pixel,dy+static_cast<float>(yy)*pixel,
                           pixel-0.5F,pixel-0.5F,on?accent:panel_alt);
        }
        const float ram_x=x+104.0F;
        renderer_.text(ram_x,memory_y,"RAM",0.78F,text_dim);
        for(int row=0;row<4;++row){
            std::string line;
            for(int col=0;col<4;++col){
                const int a=row*4+col;
                char cell[16]{};std::snprintf(cell,sizeof(cell),"%02X:%02X ",a,execution_->state().data[static_cast<std::size_t>(a)]);line+=cell;
            }
            renderer_.text_mono(ram_x,dy+static_cast<float>(row)*16.0F,
                                fit_text(renderer_,line,0.66F,inspector_width-(ram_x-x)-14.0F,FontFace::Mono),
                                0.66F,text_primary);
        }
        return;
    }
    if(multicpu_execution_) {
        const auto total=multicpu_execution_->metrics();
        renderer_.text(x+14,execution_heading_y+24,
                       fit_text(renderer_,std::string(multicpu_stage_name(multicpu_execution_->stage())),0.84F,inspector_width-28.0F),
                       0.84F,accent);
        renderer_.text(x+14,execution_heading_y+43,"TWO LIVE CPU-01 REQUESTERS",0.72F,good);
        renderer_.text_mono(x+14,execution_heading_y+62,
                            "CLK "+std::string(multicpu_execution_->clock_high()?"1":"0")+
                            "  CYCLE "+std::to_string(total.system_cycles),0.78F,text_primary);
        renderer_.text_mono(x+14,execution_heading_y+80,
                            "CONT "+std::to_string(total.contention_cycles)+
                            "  PAR "+std::to_string(total.parallel_memory_service_cycles),0.78F,text_dim);

        float y=execution_heading_y+112.0F;
        for(std::size_t core=0;core<MulticpuExecution::core_count;++core) {
            const auto metrics=multicpu_execution_->core_metrics(core);
            const auto& state=multicpu_execution_->state(core);
            renderer_.line(x+14,y-8,x+inspector_width-14,y-8,1,panel_border);
            renderer_.text(x+14,y,"CPU "+std::to_string(core),0.82F,core==0?accent:good);
            renderer_.text(x+76,y,fit_text(renderer_,std::string(multicpu_execution_->core_phase(core)),0.74F,inspector_width-104.0F),
                           0.74F,text_dim);
            y+=22;
            char registers[112]{};
            std::snprintf(registers,sizeof(registers),"PC %02X  A %02X  B %02X  MAR %02X  %s",
                          state.pc,state.a,state.b,state.ram_address,state.halted?"HALT":"RUN");
            renderer_.text_mono(x+14,y,registers,0.76F,text_primary); y+=19;
            renderer_.text_mono(x+14,y,
                                "RET "+std::to_string(metrics.retired)+
                                "  MEM "+std::to_string(metrics.memory_operations)+
                                "  WAIT "+std::to_string(metrics.arbitration_wait_cycles),0.72F,text_dim); y+=19;
            const auto instruction=multicpu_execution_->program(core).code[state.pc];
            char current[112]{};
            std::snprintf(current,sizeof(current),"%02X  %04X  %s",state.pc,instruction,
                          disassemble_instruction(instruction).c_str());
            renderer_.text_mono(x+14,y,fit_text(renderer_,current,0.70F,inspector_width-28.0F,FontFace::Mono),
                                0.70F,core==0?accent:good); y+=27;
        }
        renderer_.line(x+14,y-8,x+inspector_width-14,y-8,1,panel_border);
        renderer_.text(x+14,y,"MEMORY CONTRACT",0.78F,text_dim); y+=21;
        const char* contract=multicpu_execution_->stage()==MulticpuStage::DualPrivateMemory
            ? "2 PRIVATE PORTS / 6 CYCLES EACH"
            : multicpu_execution_->stage()==MulticpuStage::SharedBanked
                ? "2 INTERLEAVED BANKS / ADDRESS BIT 0"
                : "1 SHARED PORT / 6 CYCLES";
        renderer_.text_mono(x+14,y,fit_text(renderer_,contract,0.72F,inspector_width-28.0F,FontFace::Mono),0.72F,text_primary);
        return;
    }
    renderer_.text(x+14,topbar_height+194,fit_text(renderer_,"RMB INSPECTS; RMB AGAIN OPENS",0.80F,inspector_width-28.0F),0.80F,text_primary);
    renderer_.text(x+14,topbar_height+220,fit_text(renderer_,"BACK RETURNS TO THE PARENT CIRCUIT",0.76F,inspector_width-28.0F),0.76F,text_dim);
    renderer_.text(x+14,topbar_height+254,fit_text(renderer_,"PAUSE + STEP TO WATCH SIGNALS",0.80F,inspector_width-28.0F),0.80F,text_primary);
    renderer_.text(x+14,topbar_height+280,"H OPENS CONTROLS",0.80F,text_faint);

}

void Editor::draw_statusbar() {
    const float y=static_cast<float>(height_)-statusbar_height;
    renderer_.rect(0,y,static_cast<float>(width_),statusbar_height,rgb8(0x242424));
    renderer_.line(0,y,static_cast<float>(width_),y,1,panel_border);

    const char* mode = comparison_mode_?"COMPARE":(mode_==Mode::Explore?"EXPLORE":mode_==Mode::Move?"MOVE":"WIRE");
    const std::string mode_text=std::string("MODE ")+mode;
    constexpr float scale=0.78F;
    float x=14.0F;
    renderer_.text(x,y+11,mode_text,scale,comparison_mode_?accent:(mode_==Mode::Explore?good:accent));
    x+=renderer_.text_width(mode_text,scale)+18.0F;

    std::string sim=running_?"RUN":"PAUSE";
    if(comparison_mode_ && comparison_previous_ && comparison_current_) {
        sim+="  L"+std::to_string(comparison_previous_->cycles())+(comparison_previous_->clock_high()?".5":"")+
             "  R"+std::to_string(comparison_current_->cycles())+(comparison_current_->clock_high()?".5":"");
    } else if(execution_) {
        sim+="  C"+std::to_string(execution_->cycles())+"  R"+std::to_string(execution_->retired());
    } else if(multicpu_execution_) {
        const auto metrics=multicpu_execution_->metrics();
        const auto retired=multicpu_execution_->core_metrics(0).retired+multicpu_execution_->core_metrics(1).retired;
        sim+="  C"+std::to_string(metrics.system_cycles)+"  R"+std::to_string(retired);
    } else {
        sim+="  F"+std::to_string(simulator_->frame());
    }
    renderer_.text_mono(x,y+11,sim,scale,running_?good:text_dim);
    x+=renderer_.text_width(sim,scale,FontFace::Mono)+22.0F;

    const auto diagnostics=simulator_->diagnostics();
    std::string message;
    UiColor colour=text_faint;
    if(!diagnostics.converged) {
        message="UNSTABLE LOGIC LOOP";
        colour=danger;
    } else if(now_<status_until_) {
        message=status_;
        colour=accent;
    } else if(comparison_mode_) {
        message="C: exit compare   wheel/MMB: pane camera   step buttons: left/both/right";
    } else if(execution_ || multicpu_execution_) {
        message="LMB input   RMB inspect/open   MMB pan   Space run   , half   . cycle   / retire";
    } else {
        message="LMB input   RMB inspect/open   MMB pan   wheel zoom   Home fit   F fullscreen";
    }
    const float available=std::max(0.0F,static_cast<float>(width_)-x-14.0F);
    if(available>24.0F) renderer_.text(x,y+11,fit_text(renderer_,message,scale,available),scale,colour);
}

void Editor::draw_palette() {
    if(!palette_open_)return;
    const auto bounds=palette_bounds(width_,height_);
    const float x=bounds.x,y=bounds.y,w=bounds.w,h=bounds.h;
    renderer_.rect(0,0,static_cast<float>(width_),static_cast<float>(height_),rgb8(0x181818,0.72F));
    renderer_.rect(x,y,w,h,panel);renderer_.rect_outline(x,y,w,h,2,panel_border);
    renderer_.text(x+18,y+18,"ADD COMPONENT",1.24F,text_primary);
    draw_button(renderer_,palette_close_bounds(bounds),"CLOSE");
    renderer_.rect(x+16,y+54,w-32,30,rgb8(0x424242));
    renderer_.text(x+24,y+62,"> "+palette_query_+"_",0.92F,accent,FontFace::Mono);
    renderer_.text(x+18,y+94,"TYPE TO FILTER - CLICK A RESULT OR PRESS ENTER",0.80F,text_dim);
    const int visible=static_cast<int>((h-124.0F)/32.0F);
    const int start=std::max(0,palette_index_-visible/2);
    for(int i=0;i<visible&&start+i<static_cast<int>(palette_items_.size());++i){
        const int idx=start+i;
        const float iy=y+122.0F+static_cast<float>(i)*32.0F;
        if(idx==palette_index_)renderer_.rect(x+16,iy,w-32,30,rgb8(0x4a4a4a));
        renderer_.text(x+24,iy+5,fit_text(renderer_,palette_items_[static_cast<std::size_t>(idx)],0.88F,w-64.0F),0.88F,idx==palette_index_?text_primary:text_dim);
    }
}

void Editor::draw_help() {
    if(!show_help_) return;
    renderer_.rect(0,0,static_cast<float>(width_),static_cast<float>(height_),rgb8(0x181818,0.80F));
    const auto bounds=help_bounds(width_,height_);
    const float x=bounds.x,y=bounds.y,w=bounds.w,h=bounds.h;
    renderer_.rect(x,y,w,h,panel);
    renderer_.rect_outline(x,y,w,h,2,accent);
    renderer_.text(x+26,y+24,"DLS++ CONTROLS",1.18F,text_primary);

    float yy=y+68.0F;
    auto item=[&](std::string_view key,std::string_view description) {
        renderer_.text_mono(x+28,yy,key,0.82F,accent);
        renderer_.text(x+158,yy,fit_text(renderer_,std::string(description),0.82F,w-188.0F),0.82F,text_primary);
        yy+=30.0F;
    };
    item("LMB","toggle an exposed input");
    item("RMB","inspect the deepest visible block; RMB again opens it");
    item("MMB + drag","pan the current view");
    item("wheel","zoom; over the explorer it scrolls the chip list");
    item("Z","toggle semantic depth reveal");
    item("C","compare two CPU stages");
    item("Space","run / pause the CPU clock");
    item(",   .   /","half-cycle / cycle / retire one instruction");
    item("Home / F","fit circuit / toggle fullscreen");
    item("E / M / W","explore / move / wire mode");

    yy+=6.0F;
    renderer_.line(x+26,yy,x+w-26,yy,1,panel_border); yy+=18.0F;
    renderer_.text(x+28,yy,"COMPARISON",0.84F,text_dim); yy+=24.0F;
    renderer_.text(x+28,yy,"Choose left/right stages, step either side or both, and link cameras only when useful.",0.78F,text_primary); yy+=28.0F;
    renderer_.text(x+28,yy,"Blue = retained, green = added, yellow = changed, red = removed.",0.78F,text_dim); yy+=30.0F;
    renderer_.text(x+28,yy,"Signals: 0 low   1 high   D disconnected   ! contention",0.78F,text_dim);

    draw_button(renderer_,help_close_bounds(bounds),"CLOSE");
}

void Editor::draw_hover_tooltip() {
    if (palette_open_ || show_help_ || comparison_mode_) return;

    std::string title;
    std::string detail;
    UiColor detail_color=text_dim;
    float w=250.0F,h=58.0F;

    if (hovered_pin_) {
        title=hovered_pin_->label;
        detail=format_pin_signal(*hovered_pin_);
        detail_color=signal_color(model_signal_for_address(hovered_pin_->address).value_or(simulator_->observed_signal(hovered_pin_->address)));
    } else if (auto selection=hit_hierarchy_subchip({static_cast<float>(cursor_x_),static_cast<float>(cursor_y_)})) {
        const auto* hovered=resolve_selection(*selection);
        if(!hovered)return;
        title=hovered->label.value_or(compact_component_name(hovered->name));
        detail="TYPE " + hovered->name + "   DEPTH " + std::to_string(selection->parent_path.size()) +
               "   ID #" + std::to_string(hovered->id);
        w=std::clamp(renderer_.text_width(detail,0.92F)+20.0F,250.0F,430.0F);
    } else {
        return;
    }

    float x=static_cast<float>(cursor_x_)+14.0F;
    float y=static_cast<float>(cursor_y_)+14.0F;
    if (x+w>static_cast<float>(width_)-inspector_width) x=static_cast<float>(cursor_x_)-w-14.0F;
    if (y+h>static_cast<float>(height_)-statusbar_height) y=static_cast<float>(cursor_y_)-h-14.0F;
    renderer_.rect(x,y,w,h,rgb8(0x303030,0.98F));renderer_.rect_outline(x,y,w,h,1,panel_border);
    renderer_.text(x+10,y+8,fit_text(renderer_,title,0.92F,w-20.0F),0.92F,text_primary);
    renderer_.text(x+10,y+34,fit_text(renderer_,detail,0.78F,w-20.0F),0.78F,detail_color);
}

void Editor::draw() {
    renderer_.begin(width_,height_);
    renderer_.rect(sidebar_width,topbar_height,std::max(0.0F,static_cast<float>(width_)-sidebar_width-inspector_width),std::max(0.0F,static_cast<float>(height_)-topbar_height-statusbar_height),background);
    if(comparison_mode_) {
        draw_comparison();
    } else {
        draw_grid();
        draw_wires();
        draw_subchips();
        draw_removed_architecture_badges();
        draw_root_pins();
    }
    draw_topbar();
    draw_sidebar();
    draw_inspector();
    draw_statusbar();
    draw_hover_tooltip();
    draw_palette();
    draw_help();
    renderer_.flush();
}

void Editor::render_snapshot(int width, int height, bool show_help) {
    width_=std::max(width,1);
    height_=std::max(height,1);
    const bool previous_help=show_help_;
    const bool previous_palette=palette_open_;
    show_help_=show_help;
    palette_open_=false;
    frame_all();
    if(execution_ && execution_->retired()==0){
        for(int i=0;i<512 && !execution_->halted();++i) execution_->instruction();
    }
    if(multicpu_execution_ && multicpu_execution_->core_metrics(0).retired+multicpu_execution_->core_metrics(1).retired==0) {
        for(int i=0;i<64 && !multicpu_execution_->halted();++i) instruction_clock();
    }
    draw();
    show_help_=previous_help;
    palette_open_=previous_palette;
}

void Editor::render_snapshot_zoomed(int width, int height, float zoom_multiplier) {
    width_=std::max(width,1); height_=std::max(height,1);
    const bool previous_help=show_help_, previous_palette=palette_open_;
    show_help_=false; palette_open_=false; frame_all();
    camera_.zoom=std::clamp(camera_.zoom*zoom_multiplier,6.0F,5000.0F);
    draw();
    show_help_=previous_help; palette_open_=previous_palette;
}

void Editor::render_snapshot_comparison(int width, int height) {
    width_=std::max(width,1); height_=std::max(height,1);
    const bool previous_help=show_help_, previous_palette=palette_open_;
    show_help_=false; palette_open_=false; frame_all();
    if(!comparison_mode_) toggle_comparison();
    if(comparison_mode_) {
        for(int i=0;i<18;++i) comparison_half(true,true);
        // Deliberately desynchronise one side by a half-step so the snapshot
        // demonstrates that comparison time can diverge independently.
        comparison_half(false,true);
    }
    draw();
    show_help_=previous_help; palette_open_=previous_palette;
}

void Editor::render_snapshot_comparison_zoomed(int width, int height, float zoom_multiplier) {
    width_=std::max(width,1); height_=std::max(height,1);
    const bool previous_help=show_help_, previous_palette=palette_open_;
    show_help_=false; palette_open_=false; frame_all();
    if(!comparison_mode_) toggle_comparison();
    if(comparison_mode_) {
        for(int i=0;i<18;++i) comparison_half(true,true);
        comparison_previous_camera_.zoom=std::clamp(comparison_previous_camera_.zoom*zoom_multiplier,6.0F,5000.0F);
        comparison_current_camera_.zoom=std::clamp(comparison_current_camera_.zoom*zoom_multiplier,6.0F,5000.0F);
    }
    draw();
    show_help_=previous_help; palette_open_=previous_palette;
}

#ifdef DLS_HEADLESS_EDITOR
int Editor::test_hit_hierarchy_depth(float x, float y) const {
    const auto hit=hit_hierarchy_subchip({x,y});
    return hit ? static_cast<int>(hit->parent_path.size()) : -1;
}

void Editor::test_scale_comparison_camera(bool current_side, float multiplier) {
    width_=std::max(width_,1); height_=std::max(height_,1);
    if(!comparison_mode_) toggle_comparison();
    auto& camera=current_side?comparison_current_camera_:comparison_previous_camera_;
    camera.zoom=std::clamp(camera.zoom*multiplier,6.0F,5000.0F);
}

void Editor::test_pan_comparison_camera(bool current_side, float dx, float dy) {
    width_=std::max(width_,1); height_=std::max(height_,1);
    if(!comparison_mode_) toggle_comparison();
    auto& camera=current_side?comparison_current_camera_:comparison_previous_camera_;
    camera.x+=dx; camera.y+=dy;
}

std::pair<float,float> Editor::test_comparison_camera_zooms() const {
    return {comparison_previous_camera_.zoom,comparison_current_camera_.zoom};
}

std::array<float,4> Editor::test_comparison_camera_centers() const {
    return {comparison_previous_camera_.x,comparison_previous_camera_.y,
            comparison_current_camera_.x,comparison_current_camera_.y};
}

void Editor::test_set_comparison_architectures(int left, int right) {
    const int minimum=static_cast<int>(ArchitectureKind::LiteralFde);
    const int maximum=static_cast<int>(ArchitectureKind::ReorderBuffer);
    left=std::clamp(left,minimum,maximum);
    right=std::clamp(right,minimum,maximum);
    if(!comparison_mode_) toggle_comparison();
    comparison_previous_.emplace(static_cast<ArchitectureKind>(left),program_);
    comparison_current_.emplace(static_cast<ArchitectureKind>(right),program_);
    comparison_fit();
}

std::pair<int,int> Editor::test_comparison_architectures() const {
    if(!comparison_previous_ || !comparison_current_) return {0,0};
    return {static_cast<int>(comparison_previous_->architecture()),
            static_cast<int>(comparison_current_->architecture())};
}

std::array<int,4> Editor::test_comparison_diff_counts() const {
    // {same, added-on-right, changed, removed-from-left}
    std::array<int,4> out{};
    if(!comparison_previous_ || !comparison_current_) return out;
    const auto* left=architecture_peer(comparison_previous_->architecture(),current_chip_name_);
    const auto* right=architecture_peer(comparison_current_->architecture(),current_chip_name_);
    if(!left || !right) return out;
    for(const auto& sub:right->subchips) {
        switch(difference_kind(sub,*left,true)) {
            case DiffKind::Retained:++out[0];break;
            case DiffKind::Added:++out[1];break;
            case DiffKind::Changed:++out[2];break;
            case DiffKind::Removed:break;
        }
    }
    for(const auto& sub:left->subchips)
        if(!find_semantic(*right,semantic_identity(sub))) ++out[3];
    return out;
}

std::array<int,3> Editor::test_comparison_wire_diff_counts() const {
    // {same, added-on-right, removed-from-left}
    std::array<int,3> out{};
    if(!comparison_previous_ || !comparison_current_) return out;
    const auto* left=architecture_peer(comparison_previous_->architecture(),current_chip_name_);
    const auto* right=architecture_peer(comparison_current_->architecture(),current_chip_name_);
    if(!left || !right) return out;
    for(const auto& wire:right->wires) {
        const auto identity=semantic_wire_identity(*right,wire);
        if(has_semantic_wire(*left,identity)) ++out[0]; else ++out[1];
    }
    for(const auto& wire:left->wires)
        if(!has_semantic_wire(*right,semantic_wire_identity(*left,wire))) ++out[2];
    return out;
}

int Editor::test_comparison_max_depth_drawn() const {
    return comparison_max_depth_drawn_;
}

void Editor::test_redraw_without_overlays() {
    const bool help=show_help_, palette=palette_open_;
    show_help_=false; palette_open_=false;
    draw();
    show_help_=help; palette_open_=palette;
}

std::vector<Vec2> Editor::test_saved_wire_route(std::size_t index) const {
    if(!chip_ || index>=chip_->wires.size()) return {};
    return wire_route_world(*chip_,chip_->wires[index],{0.0F,0.0F},1.0F);
}

std::array<int,2> Editor::test_visible_wire_overlap_counts(std::string_view chip_name) const {
    const auto* tested=chip_name.empty()?chip_:project_.chips().find(chip_name);
    if(!tested) return {0,0};
    std::vector<std::vector<Vec2>> routes;
    routes.reserve(tested->wires.size());
    for(const auto& wire:tested->wires) {
        auto route=wire_route_world(*tested,wire,{0.0F,0.0F},1.0F);
        for(auto& point:route) point=world_to_screen(point);
        routes.push_back(std::move(route));
    }
    const auto nets=wire_net_ids(*tested);
    routes=tracked_wire_routes(std::move(routes),nets);
    std::array<int,2> counts{};
    for(std::size_t i=0;i<routes.size();++i) for(std::size_t j=i+1;j<routes.size();++j) {
        for(std::size_t a=1;a<routes[i].size();++a) for(std::size_t b=1;b<routes[j].size();++b) {
            if(!collinear_wire_overlap(routes[i][a-1],routes[i][a],routes[j][b-1],routes[j][b])) continue;
            ++counts[nets[i]==nets[j]?1:0];
        }
    }
    return counts;
}

void Editor::test_set_help_visible(bool visible) { show_help_=visible; }

bool Editor::test_help_visible() const { return show_help_; }

void Editor::test_click_ui(float x, float y) { handle_ui_click({x,y}); }

void Editor::test_set_sidebar_scroll(float value) { sidebar_scroll_=value; }

float Editor::test_sidebar_scroll() const { return sidebar_scroll_; }

float Editor::test_sidebar_scroll_limit() const { return sidebar_max_scroll(); }

std::array<float,3> Editor::test_semantic_transition(float screen_extent, int depth, float viewport_extent) {
    const auto transition=visible_semantic_transition(screen_extent,depth,viewport_extent,1.0F);
    return {transition.shell_fade,transition.label_fade,transition.reveal};
}
#endif


void Editor::frame(double dt) { update_input(dt);update_simulation(dt);draw(); }

} // namespace dls::app
