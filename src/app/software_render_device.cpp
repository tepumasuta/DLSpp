#include "software_render_device.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace dls::app {
namespace {
float edge(float ax, float ay, float bx, float by, float px, float py) {
    return (px-ax)*(by-ay) - (py-ay)*(bx-ax);
}

std::uint32_t crc32(std::span<const std::uint8_t> data) {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (auto byte : data) {
        crc ^= byte;
        for (int k=0;k<8;++k) crc = (crc >> 1U) ^ (0xEDB88320U & (0U - (crc & 1U)));
    }
    return ~crc;
}

std::uint32_t adler32(std::span<const std::uint8_t> data) {
    constexpr std::uint32_t mod = 65521U;
    std::uint32_t a=1, b=0;
    for (auto byte:data) { a=(a+byte)%mod; b=(b+a)%mod; }
    return (b<<16U)|a;
}

void append_u32be(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>((value>>24U)&0xFFU));
    out.push_back(static_cast<std::uint8_t>((value>>16U)&0xFFU));
    out.push_back(static_cast<std::uint8_t>((value>>8U)&0xFFU));
    out.push_back(static_cast<std::uint8_t>(value&0xFFU));
}

void append_chunk(std::vector<std::uint8_t>& png, const char type[4], std::span<const std::uint8_t> payload) {
    append_u32be(png, static_cast<std::uint32_t>(payload.size()));
    const std::size_t crc_start=png.size();
    png.insert(png.end(), type, type+4);
    png.insert(png.end(), payload.begin(), payload.end());
    append_u32be(png, crc32(std::span<const std::uint8_t>(png).subspan(crc_start,4+payload.size())));
}
}

void SoftwareRenderDevice::begin(int width, int height, UiColor clear) {
    width_=std::max(width,1);
    height_=std::max(height,1);
    rgba_.resize(static_cast<std::size_t>(width_*height_*4));
    const auto cv=[](float v){return static_cast<std::uint8_t>(std::clamp(v,0.0F,1.0F)*255.0F+0.5F);};
    for(int y=0;y<height_;++y) for(int x=0;x<width_;++x) {
        const std::size_t i=static_cast<std::size_t>((y*width_+x)*4);
        rgba_[i]=cv(clear.r); rgba_[i+1]=cv(clear.g); rgba_[i+2]=cv(clear.b); rgba_[i+3]=cv(clear.a);
    }
}

float SoftwareRenderDevice::sample_font(const FontAtlas& atlas,float u,float v) {
    if(!atlas.valid()) return 1.0F;
    const float fx=std::clamp(u,0.0F,1.0F)*static_cast<float>(atlas.atlas_width()-1);
    const float fy=std::clamp(v,0.0F,1.0F)*static_cast<float>(atlas.atlas_height()-1);
    const int x0=static_cast<int>(std::floor(fx)), y0=static_cast<int>(std::floor(fy));
    const int x1=std::min(x0+1,atlas.atlas_width()-1), y1=std::min(y0+1,atlas.atlas_height()-1);
    const float tx=fx-static_cast<float>(x0), ty=fy-static_cast<float>(y0);
    const auto at=[&](int x,int y){return atlas.pixels()[static_cast<std::size_t>(y*atlas.atlas_width()+x)]/255.0F;};
    const float a=at(x0,y0)*(1-tx)+at(x1,y0)*tx;
    const float b=at(x0,y1)*(1-tx)+at(x1,y1)*tx;
    return a*(1-ty)+b*ty;
}

void SoftwareRenderDevice::blend_pixel(int x,int y,float r,float g,float b,float a) {
    if(x<0||y<0||x>=width_||y>=height_) return;
    const std::size_t i=static_cast<std::size_t>((y*width_+x)*4);
    const float da=rgba_[i+3]/255.0F;
    const float dr=rgba_[i]/255.0F, dg=rgba_[i+1]/255.0F, db=rgba_[i+2]/255.0F;
    const float oa=a+da*(1-a);
    const float rr=oa>0?(r*a+dr*da*(1-a))/oa:0;
    const float rg=oa>0?(g*a+dg*da*(1-a))/oa:0;
    const float rb=oa>0?(b*a+db*da*(1-a))/oa:0;
    const auto cv=[](float v){return static_cast<std::uint8_t>(std::clamp(v,0.0F,1.0F)*255.0F+0.5F);};
    rgba_[i]=cv(rr);rgba_[i+1]=cv(rg);rgba_[i+2]=cv(rb);rgba_[i+3]=cv(oa);
}

void SoftwareRenderDevice::raster_triangle(const RenderVertex& a,const RenderVertex& b,const RenderVertex& c,
                                           const FontAtlas& ui_font,const FontAtlas& mono_font) {
    const float area=edge(a.x,a.y,b.x,b.y,c.x,c.y);
    if(std::abs(area)<1e-6F) return;
    const int minx=std::max(0,static_cast<int>(std::floor(std::min({a.x,b.x,c.x}))));
    const int maxx=std::min(width_-1,static_cast<int>(std::ceil(std::max({a.x,b.x,c.x}))));
    const int miny=std::max(0,static_cast<int>(std::floor(std::min({a.y,b.y,c.y}))));
    const int maxy=std::min(height_-1,static_cast<int>(std::ceil(std::max({a.y,b.y,c.y}))));
    for(int y=miny;y<=maxy;++y) for(int x=minx;x<=maxx;++x) {
        const float px=static_cast<float>(x)+0.5F, py=static_cast<float>(y)+0.5F;
        const float w0=edge(b.x,b.y,c.x,c.y,px,py)/area;
        const float w1=edge(c.x,c.y,a.x,a.y,px,py)/area;
        const float w2=1.0F-w0-w1;
        if(w0<-1e-4F||w1<-1e-4F||w2<-1e-4F) continue;
        float r=a.r*w0+b.r*w1+c.r*w2;
        float g=a.g*w0+b.g*w1+c.g*w2;
        float bb=a.b*w0+b.b*w1+c.b*w2;
        float alpha=a.a*w0+b.a*w1+c.a*w2;
        const float mode=a.mode*w0+b.mode*w1+c.mode*w2;
        if(mode>=0.5F) {
            const float u=a.u*w0+b.u*w1+c.u*w2;
            const float v=a.v*w0+b.v*w1+c.v*w2;
            const FontAtlas& atlas=mode<1.5F?ui_font:(mono_font.valid()?mono_font:ui_font);
            alpha*=sample_font(atlas,u,v);
        }
        if(alpha>0.001F) blend_pixel(x,y,r,g,bb,alpha);
    }
}

void SoftwareRenderDevice::draw(std::span<const RenderVertex> vertices,const FontAtlas& ui_font,const FontAtlas& mono_font) {
    for(std::size_t i=0;i+2<vertices.size();i+=3) raster_triangle(vertices[i],vertices[i+1],vertices[i+2],ui_font,mono_font);
}

void SoftwareRenderDevice::save_png(const std::filesystem::path& path) const {
    if(width_<=0||height_<=0||rgba_.empty()) throw std::runtime_error("software renderer has no image");
    std::vector<std::uint8_t> raw;
    raw.reserve(static_cast<std::size_t>(height_*(1+width_*4)));
    for(int y=0;y<height_;++y) {
        raw.push_back(0); // PNG filter: none
        const auto begin=rgba_.begin()+static_cast<std::ptrdiff_t>(y*width_*4);
        raw.insert(raw.end(),begin,begin+width_*4);
    }

    std::vector<std::uint8_t> z;
    z.push_back(0x78);z.push_back(0x01); // zlib, no compression
    std::size_t pos=0;
    while(pos<raw.size()) {
        const std::size_t count=std::min<std::size_t>(65535,raw.size()-pos);
        const bool final=pos+count==raw.size();
        z.push_back(final?0x01:0x00);
        const auto len=static_cast<std::uint16_t>(count);
        const auto nlen=static_cast<std::uint16_t>(~len);
        z.push_back(static_cast<std::uint8_t>(len&0xFF));z.push_back(static_cast<std::uint8_t>((len>>8)&0xFF));
        z.push_back(static_cast<std::uint8_t>(nlen&0xFF));z.push_back(static_cast<std::uint8_t>((nlen>>8)&0xFF));
        z.insert(z.end(),raw.begin()+static_cast<std::ptrdiff_t>(pos),raw.begin()+static_cast<std::ptrdiff_t>(pos+count));
        pos+=count;
    }
    append_u32be(z,adler32(raw));

    std::vector<std::uint8_t> png={137,80,78,71,13,10,26,10};
    std::array<std::uint8_t,13> ihdr{};
    ihdr[0]=static_cast<std::uint8_t>((width_>>24)&0xFF);ihdr[1]=static_cast<std::uint8_t>((width_>>16)&0xFF);ihdr[2]=static_cast<std::uint8_t>((width_>>8)&0xFF);ihdr[3]=static_cast<std::uint8_t>(width_&0xFF);
    ihdr[4]=static_cast<std::uint8_t>((height_>>24)&0xFF);ihdr[5]=static_cast<std::uint8_t>((height_>>16)&0xFF);ihdr[6]=static_cast<std::uint8_t>((height_>>8)&0xFF);ihdr[7]=static_cast<std::uint8_t>(height_&0xFF);
    ihdr[8]=8;ihdr[9]=6; // RGBA
    append_chunk(png,"IHDR",ihdr);
    append_chunk(png,"IDAT",z);
    append_chunk(png,"IEND",{});
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(png.data()),static_cast<std::streamsize>(png.size()));
}

} // namespace dls::app
