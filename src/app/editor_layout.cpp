#include "editor_layout.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <sstream>

namespace dls::app {

std::vector<std::pair<std::string, UiRect>> ToolbarLayout::named() const {
    return {
        {"back",back},{"fit",fit},{"add",add},{"explore",explore},{"move",move},{"wire",wire},{"compare",compare},
        {"run",run},{"half",half},{"cycle",cycle},{"inst",inst},{"reset",reset},{"help",help},{"save",save},
    };
}

namespace {
std::vector<UiRect> make_row(float start_x, float y, float available_width,
                             std::span<const float> natural_widths) {
    constexpr float h=36.0F;
    constexpr float natural_gap=4.0F;
    const float natural_total = [&] {
        float total=0;
        for(float w:natural_widths) total+=w;
        if(natural_widths.size()>1) total+=natural_gap*static_cast<float>(natural_widths.size()-1);
        return total;
    }();
    const float scale = natural_total > available_width ? std::max(0.60F, available_width/natural_total) : 1.0F;
    const float gap = natural_gap*scale;
    std::vector<UiRect> out;
    out.reserve(natural_widths.size());
    float x=start_x;
    for(float natural:natural_widths) {
        const float w=natural*scale;
        out.push_back({x,y,w,h});
        x+=w+gap;
    }
    return out;
}
}

EditorLayout make_editor_layout(int width, int height) {
    EditorLayout l;
    l.width=std::max(width,1);
    l.height=std::max(height,1);
    l.sidebar={0,0,sidebar_width,static_cast<float>(l.height)};
    l.inspector={static_cast<float>(l.width)-inspector_width,0,inspector_width,static_cast<float>(l.height)};
    l.topbar={sidebar_width,0,std::max(0.0F,static_cast<float>(l.width)-sidebar_width-inspector_width),topbar_height};
    l.statusbar={0,static_cast<float>(l.height)-statusbar_height,static_cast<float>(l.width),statusbar_height};
    l.workspace={sidebar_width,topbar_height,
        std::max(0.0F,static_cast<float>(l.width)-sidebar_width-inspector_width),
        std::max(0.0F,static_cast<float>(l.height)-topbar_height-statusbar_height)};

    const float start=sidebar_width+10.0F;
    const float available=std::max(0.0F,l.topbar.w-20.0F);
    constexpr std::array<float,7> row1w={60,42,60,92,48,48,82};
    constexpr std::array<float,7> row2w={64,48,62,70,62,54,54};
    const auto r1=make_row(start,10.0F,available,row1w);
    const auto r2=make_row(start,58.0F,available,row2w);
    l.toolbar={r1[0],r1[1],r1[2],r1[3],r1[4],r1[5],r1[6],r2[0],r2[1],r2[2],r2[3],r2[4],r2[5],r2[6]};
    return l;
}


InspectorExecutionLayout make_execution_inspector_layout(int height, float execution_heading_y) {
    InspectorExecutionLayout out;
    const float content_bottom=static_cast<float>(height)-statusbar_height-12.0F;
    out.summary={0,execution_heading_y,inspector_width,116.0F};
    const float detail_top=execution_heading_y+124.0F;
    const float available=std::max(0.0F,content_bottom-detail_top);
    out.compact=available<300.0F;
    if(out.compact) {
        const float program_y=std::max(detail_top+82.0F,content_bottom-48.0F);
        out.internal_state={0,detail_top,inspector_width,std::max(0.0F,program_y-detail_top-8.0F)};
        out.program={0,program_y,inspector_width,std::max(0.0F,content_bottom-program_y)};
        out.memory={0,content_bottom,inspector_width,0.0F};
        return out;
    }
    constexpr float memory_height=104.0F;
    constexpr float program_height=126.0F;
    constexpr float gap=10.0F;
    const float memory_y=content_bottom-memory_height;
    const float program_y=memory_y-gap-program_height;
    out.internal_state={0,detail_top,inspector_width,std::max(0.0F,program_y-gap-detail_top)};
    out.program={0,program_y,inspector_width,program_height};
    out.memory={0,memory_y,inspector_width,memory_height};
    return out;
}
std::vector<LayoutIssue> audit_editor_layout(const EditorLayout& l) {
    std::vector<LayoutIssue> issues;
    if(l.width<900||l.height<600) issues.push_back({"viewport is below supported minimum 900x600"});
    if(l.workspace.w<=0||l.workspace.h<=0) issues.push_back({"workspace has non-positive size"});

    // Major surfaces may touch at their borders, but must never cover each other.
    const std::array<std::pair<std::string,UiRect>,5> major={{{"sidebar",l.sidebar},{"topbar",l.topbar},{"inspector",l.inspector},{"workspace",l.workspace},{"statusbar",l.statusbar}}};
    for(std::size_t i=0;i<major.size();++i) for(std::size_t j=i+1;j<major.size();++j) {
        // The full-height sidebar/inspector intentionally extend behind the top/status bars,
        // so only test the mutually exclusive central surfaces here.
        const auto& a=major[i];const auto& b=major[j];
        const bool intentional =
            ((a.first=="sidebar"||a.first=="inspector")&&(b.first=="topbar"||b.first=="statusbar")) ||
            ((b.first=="sidebar"||b.first=="inspector")&&(a.first=="topbar"||a.first=="statusbar"));
        if(!intentional && a.second.overlaps(b.second)) issues.push_back({a.first+" overlaps "+b.first});
    }

    const auto buttons=l.toolbar.named();
    for(const auto& [name,rect]:buttons) {
        if(!l.topbar.contains(rect)) issues.push_back({"toolbar button '"+name+"' escapes the top bar"});
    }
    for(std::size_t i=0;i<buttons.size();++i) for(std::size_t j=i+1;j<buttons.size();++j) {
        if(buttons[i].second.overlaps(buttons[j].second))
            issues.push_back({"toolbar buttons '"+buttons[i].first+"' and '"+buttons[j].first+"' overlap"});
    }
    const auto execution=make_execution_inspector_layout(l.height);
    if(!execution.compact && execution.internal_state.overlaps(execution.program))
        issues.push_back({"inspector internal-state region overlaps program region"});
    if(!execution.compact && execution.program.overlaps(execution.memory))
        issues.push_back({"inspector program region overlaps display/RAM region"});
    if(execution.program.y+execution.program.h>l.statusbar.y+0.01F)
        issues.push_back({"inspector program region escapes into the status bar"});
    if(execution.memory.y+execution.memory.h>l.statusbar.y+0.01F)
        issues.push_back({"inspector display/RAM region escapes into the status bar"});
    return issues;
}

} // namespace dls::app
