#include "renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <cstddef>
#include <iostream>

namespace dls::app {
namespace {

using Glyph = std::array<unsigned char, 7>;

Glyph glyph_rows(char c) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    switch (c) {
        case 'A': return {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; case 'B': return {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
        case 'C': return {0x0F,0x10,0x10,0x10,0x10,0x10,0x0F}; case 'D': return {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E};
        case 'E': return {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; case 'F': return {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
        case 'G': return {0x0F,0x10,0x10,0x17,0x11,0x11,0x0F}; case 'H': return {0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
        case 'I': return {0x1F,0x04,0x04,0x04,0x04,0x04,0x1F}; case 'J': return {0x07,0x02,0x02,0x02,0x12,0x12,0x0C};
        case 'K': return {0x11,0x12,0x14,0x18,0x14,0x12,0x11}; case 'L': return {0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
        case 'M': return {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; case 'N': return {0x11,0x19,0x15,0x13,0x11,0x11,0x11};
        case 'O': return {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; case 'P': return {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
        case 'Q': return {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; case 'R': return {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
        case 'S': return {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; case 'T': return {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
        case 'U': return {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; case 'V': return {0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
        case 'W': return {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}; case 'X': return {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11};
        case 'Y': return {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; case 'Z': return {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F};
        case '0': return {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; case '1': return {0x04,0x0C,0x14,0x04,0x04,0x04,0x1F};
        case '2': return {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}; case '3': return {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E};
        case '4': return {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; case '5': return {0x1F,0x10,0x10,0x1E,0x01,0x01,0x1E};
        case '6': return {0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E}; case '7': return {0x1F,0x01,0x02,0x04,0x08,0x08,0x08};
        case '8': return {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; case '9': return {0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E};
        case '-': return {0,0,0,0x1F,0,0,0}; case '_': return {0,0,0,0,0,0,0x1F}; case '.': return {0,0,0,0,0,0x04,0x04};
        case ':': return {0,0x04,0x04,0,0x04,0x04,0}; case '/': return {0x01,0x02,0x02,0x04,0x08,0x08,0x10};
        case '\\': return {0x10,0x08,0x08,0x04,0x02,0x02,0x01}; case '+': return {0,0x04,0x04,0x1F,0x04,0x04,0};
        case '=': return {0,0,0x1F,0,0x1F,0,0}; case '>': return {0x10,0x08,0x04,0x02,0x04,0x08,0x10};
        case '<': return {0x01,0x02,0x04,0x08,0x04,0x02,0x01}; case '[': return {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E};
        case ']': return {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}; case '(': return {0x02,0x04,0x08,0x08,0x08,0x04,0x02};
        case ')': return {0x08,0x04,0x02,0x02,0x02,0x04,0x08}; case '*': return {0,0x11,0x0A,0x04,0x0A,0x11,0};
        case '#': return {0x0A,0x1F,0x0A,0x0A,0x1F,0x0A,0}; case '?': return {0x0E,0x11,0x01,0x02,0x04,0,0x04};
        case '!': return {0x04,0x04,0x04,0x04,0x04,0,0x04}; case ' ': return {0,0,0,0,0,0,0};
        default: return {0x1F,0x11,0x01,0x06,0x04,0,0x04};
    }
}

constexpr float tau = 6.2831853071795864769F;

struct DecodedCodepoint {
    std::uint32_t value{};
    std::size_t bytes{1};
};

DecodedCodepoint decode_utf8(std::string_view text, std::size_t offset) noexcept {
    const auto byte=[&](std::size_t index) { return static_cast<unsigned char>(text[index]); };
    const auto first=byte(offset);
    if(first<0x80U) return {first,1};
    const auto continuation=[&](std::size_t index) {
        return index<text.size() && (byte(index)&0xC0U)==0x80U;
    };
    if(first>=0xC2U && first<=0xDFU && continuation(offset+1))
        return {static_cast<std::uint32_t>(((first&0x1FU)<<6U)|(byte(offset+1)&0x3FU)),2};
    if(first>=0xE0U && first<=0xEFU && continuation(offset+1) && continuation(offset+2)) {
        const auto second=byte(offset+1);
        if((first==0xE0U && second<0xA0U) || (first==0xEDU && second>=0xA0U)) return {'?',1};
        return {static_cast<std::uint32_t>(((first&0x0FU)<<12U)|((second&0x3FU)<<6U)|(byte(offset+2)&0x3FU)),3};
    }
    if(first>=0xF0U && first<=0xF4U && continuation(offset+1) && continuation(offset+2) && continuation(offset+3)) {
        const auto second=byte(offset+1);
        if((first==0xF0U && second<0x90U) || (first==0xF4U && second>=0x90U)) return {'?',1};
        return {static_cast<std::uint32_t>(((first&0x07U)<<18U)|((second&0x3FU)<<12U)|((byte(offset+2)&0x3FU)<<6U)|(byte(offset+3)&0x3FU)),4};
    }
    return {'?',1};
}

} // namespace

Renderer2D::Renderer2D(RenderDevice& device) : device_(device) {
    vertices_.reserve(6 * 65536);
    const bool ui_loaded = ui_font_.load_ui();
    const bool mono_loaded = mono_font_.load_mono();
    if (ui_loaded) std::cout << "UI font: " << ui_font_.source_name() << '\n';
    else std::cerr << "DLS: FreeType/system UI font unavailable; using debug fallback font.\n";
    if (!mono_loaded && ui_loaded) std::cerr << "DLS: monospace font unavailable; program view uses UI font.\n";
}

void Renderer2D::begin(int width, int height) {
    width_ = std::max(width, 1);
    height_ = std::max(height, 1);
    vertices_.clear();
    device_.begin(width_, height_, {40.0F/255.0F, 40.0F/255.0F, 40.0F/255.0F, 1.0F});
}

void Renderer2D::triangle(float ax, float ay, float bx, float by, float cx, float cy, UiColor c) {
    vertices_.push_back({ax,ay,0,0,c.r,c.g,c.b,c.a,0});
    vertices_.push_back({bx,by,0,0,c.r,c.g,c.b,c.a,0});
    vertices_.push_back({cx,cy,0,0,c.r,c.g,c.b,c.a,0});
}

void Renderer2D::textured_quad(float x,float y,float w,float h,float u0,float v0,float u1,float v1,UiColor c,float mode) {
    vertices_.push_back({x,y,u0,v0,c.r,c.g,c.b,c.a,mode});
    vertices_.push_back({x+w,y,u1,v0,c.r,c.g,c.b,c.a,mode});
    vertices_.push_back({x+w,y+h,u1,v1,c.r,c.g,c.b,c.a,mode});
    vertices_.push_back({x,y,u0,v0,c.r,c.g,c.b,c.a,mode});
    vertices_.push_back({x+w,y+h,u1,v1,c.r,c.g,c.b,c.a,mode});
    vertices_.push_back({x,y+h,u0,v1,c.r,c.g,c.b,c.a,mode});
}

void Renderer2D::rect(float x,float y,float w,float h,UiColor c) {
    triangle(x,y,x+w,y,x+w,y+h,c); triangle(x,y,x+w,y+h,x,y+h,c);
}

void Renderer2D::rect_outline(float x,float y,float w,float h,float t,UiColor c) {
    rect(x,y,w,t,c); rect(x,y+h-t,w,t,c); rect(x,y+t,t,h-2*t,c); rect(x+w-t,y+t,t,h-2*t,c);
}

void Renderer2D::rounded_rect(float x,float y,float w,float h,float radius,UiColor c) {
    radius = std::clamp(radius, 0.0F, std::min(w,h)*0.5F);
    if (radius <= 0.01F) { rect(x,y,w,h,c); return; }
    rect(x+radius,y,w-2*radius,h,c);
    rect(x,y+radius,radius,h-2*radius,c);
    rect(x+w-radius,y+radius,radius,h-2*radius,c);
    circle(x+radius,y+radius,radius,c,24);
    circle(x+w-radius,y+radius,radius,c,24);
    circle(x+radius,y+h-radius,radius,c,24);
    circle(x+w-radius,y+h-radius,radius,c,24);
}

void Renderer2D::arc(float cx,float cy,float radius,float a0,float a1,float thickness,UiColor c,int segments) {
    Vec2 previous{cx+std::cos(a0)*radius,cy+std::sin(a0)*radius};
    const float segment_count=static_cast<float>(segments);
    for (int i=1;i<=segments;++i) {
        const float t=static_cast<float>(i)/segment_count;
        const float a=a0+(a1-a0)*t;
        Vec2 current{cx+std::cos(a)*radius,cy+std::sin(a)*radius};
        line(previous.x,previous.y,current.x,current.y,thickness,c);
        previous=current;
    }
}

void Renderer2D::rounded_rect_outline(float x,float y,float w,float h,float radius,float thickness,UiColor c) {
    radius=std::clamp(radius,thickness*0.5F,std::min(w,h)*0.5F);
    line(x+radius,y,x+w-radius,y,thickness,c);
    line(x+radius,y+h,x+w-radius,y+h,thickness,c);
    line(x,y+radius,x,y+h-radius,thickness,c);
    line(x+w,y+radius,x+w,y+h-radius,thickness,c);
    constexpr float pi=3.14159265358979323846F;
    arc(x+radius,y+radius,radius,pi,1.5F*pi,thickness,c,8);
    arc(x+w-radius,y+radius,radius,1.5F*pi,2.0F*pi,thickness,c,8);
    arc(x+w-radius,y+h-radius,radius,0,0.5F*pi,thickness,c,8);
    arc(x+radius,y+h-radius,radius,0.5F*pi,pi,thickness,c,8);
}

void Renderer2D::line(float x0,float y0,float x1,float y1,float thickness,UiColor c) {
    // Circuit wiring is overwhelmingly orthogonal. Round caps used to cost
    // 12 triangles at *each* end of every segment, turning a simple three-leg
    // wire into hundreds of CPU-generated vertices. Adjacent orthogonal quads
    // already meet without visible gaps, so keep a line to exactly two quads.
    const float dx=x1-x0,dy=y1-y0;
    const float len=std::sqrt(dx*dx+dy*dy);
    if(len<0.001F)return;
    const float nx=-dy/len*thickness*0.5F,ny=dx/len*thickness*0.5F;
    triangle(x0+nx,y0+ny,x1+nx,y1+ny,x1-nx,y1-ny,c);
    triangle(x0+nx,y0+ny,x1-nx,y1-ny,x0-nx,y0-ny,c);
}

void Renderer2D::bezier(Vec2 p0,Vec2 p1,Vec2 p2,Vec2 p3,float thickness,UiColor c,int segments) {
    if (segments <= 0) {
        const float span=std::hypot(p3.x-p0.x,p3.y-p0.y)+std::hypot(p1.x-p0.x,p1.y-p0.y)+std::hypot(p3.x-p2.x,p3.y-p2.y);
        segments=std::clamp(static_cast<int>(span/18.0F),12,48);
    }
    auto point=[&](float t){
        const float u=1.0F-t;
        return Vec2{
            u*u*u*p0.x+3*u*u*t*p1.x+3*u*t*t*p2.x+t*t*t*p3.x,
            u*u*u*p0.y+3*u*u*t*p1.y+3*u*t*t*p2.y+t*t*t*p3.y
        };
    };
    Vec2 previous=p0;
    const float segment_count=static_cast<float>(segments);
    for(int i=1;i<=segments;++i) {
        const Vec2 current=point(static_cast<float>(i)/segment_count);
        line(previous.x,previous.y,current.x,current.y,thickness,c);
        previous=current;
    }
}

void Renderer2D::circle(float cx,float cy,float radius,UiColor c,int segments) {
    segments=std::max(segments,8);
    const float segment_count=static_cast<float>(segments);
    for(int i=0;i<segments;++i) {
        const float a0=tau*static_cast<float>(i)/segment_count;
        const float a1=tau*static_cast<float>(i+1)/segment_count;
        triangle(cx,cy,
                 cx+std::cos(a0)*radius,cy+std::sin(a0)*radius,
                 cx+std::cos(a1)*radius,cy+std::sin(a1)*radius,c);
    }
}

void Renderer2D::circle_outline(float cx,float cy,float radius,float thickness,UiColor c,int segments) {
    arc(cx,cy,radius,0,tau,thickness,c,std::max(segments,12));
}

void Renderer2D::fallback_glyph(float x,float y,char c,float scale,UiColor color) {
    const auto rows=glyph_rows(c);
    for(int row=0;row<7;++row) {
        for(int col=0;col<5;++col) {
            if(!(rows[static_cast<std::size_t>(row)]&(1U<<(4-col)))) continue;
            rounded_rect(x+static_cast<float>(col)*scale,y+static_cast<float>(row)*scale,
                         scale*0.88F,scale*0.88F,scale*0.18F,color);
        }
    }
}

void Renderer2D::text(float x,float y,std::string_view value,float scale,UiColor color,FontFace face) {
    const FontAtlas* atlas = face==FontFace::Mono ? &mono_font_ : &ui_font_;
    if (!atlas->valid() && face==FontFace::Mono && ui_font_.valid()) atlas=&ui_font_;
    if (!atlas->valid()) {
        // Keep the emergency bitmap font at approximately the same physical
        // size as the real 18 px font. It should be ugly, but never tiny.
        const float pixel_scale=scale*(18.0F/7.0F);
        float cx=x;
        for(std::size_t offset=0;offset<value.size();) {
            const auto decoded=decode_utf8(value,offset);
            offset+=decoded.bytes;
            if(decoded.value=='\n'){y+=pixel_scale*9.0F;cx=x;continue;}
            const char fallback=decoded.value<128U?static_cast<char>(decoded.value):'?';
            fallback_glyph(cx,y,fallback,pixel_scale,color);
            cx+=pixel_scale*6.0F;
        }
        return;
    }

    constexpr float base_px=18.0F;
    const float factor=base_px*scale/atlas->raster_height();
    float pen_x=x;
    // y is the top of the visible text box.  Derive the baseline from the
    // actual face raster metrics instead of a hard-coded 0.82 em guess.
    float baseline=y+atlas->ascent()*factor;
    for(std::size_t offset=0;offset<value.size();) {
        const auto decoded=decode_utf8(value,offset);
        offset+=decoded.bytes;
        if(decoded.value=='\n'){y+=atlas->line_height()*factor;baseline=y+atlas->ascent()*factor;pen_x=x;continue;}
        const auto& g=atlas->glyph(decoded.value);
        if(!g.present){pen_x+=base_px*scale*0.55F;continue;}
        const float gx=pen_x+g.bearing_x*factor;
        const float gy=baseline-g.bearing_y*factor;
        if(g.width>0&&g.height>0)textured_quad(gx,gy,g.width*factor,g.height*factor,g.u0,g.v0,g.u1,g.v1,color,face==FontFace::Mono?2.0F:1.0F);
        pen_x+=g.advance*factor;
    }
}

float Renderer2D::text_width(std::string_view value,float scale,FontFace face) const {
    const FontAtlas* atlas = face==FontFace::Mono ? &mono_font_ : &ui_font_;
    if (!atlas->valid() && face==FontFace::Mono && ui_font_.valid()) atlas=&ui_font_;
    if(!atlas->valid()) {
        std::size_t current{},maximum{};
        for(std::size_t offset=0;offset<value.size();) {
            const auto decoded=decode_utf8(value,offset); offset+=decoded.bytes;
            if(decoded.value=='\n'){maximum=std::max(maximum,current);current=0;} else ++current;
        }
        maximum=std::max(maximum,current);
        return static_cast<float>(maximum)*scale*(18.0F/7.0F)*6.0F;
    }
    constexpr float base_px=18.0F;
    const float factor=base_px*scale/atlas->raster_height();
    float current=0,max_width=0;
    for(std::size_t offset=0;offset<value.size();) {
        const auto decoded=decode_utf8(value,offset); offset+=decoded.bytes;
        if(decoded.value=='\n'){max_width=std::max(max_width,current);current=0;continue;}
        const auto& g=atlas->glyph(decoded.value);
        current+=g.present?g.advance*factor:base_px*scale*0.55F;
    }
    return std::max(max_width,current);
}

float Renderer2D::text_height(float scale, FontFace face) const noexcept {
    const FontAtlas* atlas = face==FontFace::Mono ? &mono_font_ : &ui_font_;
    if (!atlas->valid() && face==FontFace::Mono && ui_font_.valid()) atlas=&ui_font_;
    if (!atlas->valid()) return 18.0F * scale;
    constexpr float base_px=18.0F;
    const float factor=base_px*scale/atlas->raster_height();
    return (atlas->ascent()+atlas->descent())*factor;
}

void Renderer2D::flush() {
    device_.draw(vertices_, ui_font_, mono_font_);
    device_.finish();
}

} // namespace dls::app
