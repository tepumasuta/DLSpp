#include "font.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#if defined(__linux__) || defined(__APPLE__)
#include <dlfcn.h>
#endif

namespace dls::app {
namespace {

// Minimal ABI declarations for the small FreeType surface used here.  The port
// loads FreeType dynamically so the source does not require FreeType headers or
// a link-time dependency.  If the runtime is absent, Renderer2D falls back to
// its tiny built-in debug font.
using FT_Byte = unsigned char;
using FT_Char = char;
using FT_Int = int;
using FT_UInt = unsigned int;
using FT_Short = short;
using FT_UShort = unsigned short;
using FT_Long = long;
using FT_ULong = unsigned long;
using FT_Fixed = long;
using FT_Pos = long;
using FT_Int32 = std::int32_t;
using FT_Error = int;
using FT_Glyph_Format = std::uint32_t;

struct FT_LibraryRec_;
struct FT_FaceRec_;
struct FT_GlyphSlotRec_;
struct FT_SizeRec_;
struct FT_CharMapRec_;
using FT_Library = FT_LibraryRec_*;
using FT_Face = FT_FaceRec_*;
using FT_GlyphSlot = FT_GlyphSlotRec_*;
using FT_Size = FT_SizeRec_*;
using FT_CharMap = FT_CharMapRec_*;

struct FT_Generic { void* data; void (*finalizer)(void*); };
struct FT_Vector { FT_Pos x; FT_Pos y; };
struct FT_BBox { FT_Pos xMin, yMin, xMax, yMax; };
struct FT_Bitmap_Size { FT_Short height, width; FT_Pos size, x_ppem, y_ppem; };
struct FT_Glyph_Metrics {
    FT_Pos width, height;
    FT_Pos horiBearingX, horiBearingY, horiAdvance;
    FT_Pos vertBearingX, vertBearingY, vertAdvance;
};
struct FT_Bitmap {
    unsigned int rows;
    unsigned int width;
    int pitch;
    unsigned char* buffer;
    unsigned short num_grays;
    unsigned char pixel_mode;
    unsigned char palette_mode;
    void* palette;
};

struct FT_GlyphSlotRec_ {
    FT_Library library;
    FT_Face face;
    FT_GlyphSlot next;
    FT_UInt glyph_index;
    FT_Generic generic;
    FT_Glyph_Metrics metrics;
    FT_Fixed linearHoriAdvance;
    FT_Fixed linearVertAdvance;
    FT_Vector advance;
    FT_Glyph_Format format;
    FT_Bitmap bitmap;
    FT_Int bitmap_left;
    FT_Int bitmap_top;
};

struct FT_FaceRec_ {
    FT_Long num_faces;
    FT_Long face_index;
    FT_Long face_flags;
    FT_Long style_flags;
    FT_Long num_glyphs;
    FT_Char* family_name;
    FT_Char* style_name;
    FT_Int num_fixed_sizes;
    FT_Bitmap_Size* available_sizes;
    FT_Int num_charmaps;
    FT_CharMap* charmaps;
    FT_Generic generic;
    FT_BBox bbox;
    FT_UShort units_per_EM;
    FT_Short ascender;
    FT_Short descender;
    FT_Short height;
    FT_Short max_advance_width;
    FT_Short max_advance_height;
    FT_Short underline_position;
    FT_Short underline_thickness;
    FT_GlyphSlot glyph;
    FT_Size size;
    FT_CharMap charmap;
};

constexpr FT_Int32 FT_LOAD_RENDER = 1 << 2;

class FreeTypeApi {
public:
    using Init = FT_Error (*)(FT_Library*);
    using NewFace = FT_Error (*)(FT_Library, const char*, FT_Long, FT_Face*);
    using SetPixelSizes = FT_Error (*)(FT_Face, FT_UInt, FT_UInt);
    using LoadChar = FT_Error (*)(FT_Face, FT_ULong, FT_Int32);
    using DoneFace = FT_Error (*)(FT_Face);
    using DoneLibrary = FT_Error (*)(FT_Library);

    FreeTypeApi() {
#if defined(__linux__) || defined(__APPLE__)
        constexpr const char* candidates[] = {
#if defined(__APPLE__)
            "libfreetype.6.dylib", "libfreetype.dylib",
#else
            "libfreetype.so.6", "libfreetype.so",
#endif
        };
        for (const char* candidate : candidates) {
            handle_ = dlopen(candidate, RTLD_NOW | RTLD_LOCAL);
            if (handle_) break;
        }
        if (!handle_) return;
        init = symbol<Init>("FT_Init_FreeType");
        new_face = symbol<NewFace>("FT_New_Face");
        set_pixel_sizes = symbol<SetPixelSizes>("FT_Set_Pixel_Sizes");
        load_char = symbol<LoadChar>("FT_Load_Char");
        done_face = symbol<DoneFace>("FT_Done_Face");
        done_library = symbol<DoneLibrary>("FT_Done_FreeType");
        ok_ = init && new_face && set_pixel_sizes && load_char && done_face && done_library;
#endif
    }

    ~FreeTypeApi() {
#if defined(__linux__) || defined(__APPLE__)
        if (handle_) dlclose(handle_);
#endif
    }

    [[nodiscard]] bool valid() const noexcept { return ok_; }

    Init init{};
    NewFace new_face{};
    SetPixelSizes set_pixel_sizes{};
    LoadChar load_char{};
    DoneFace done_face{};
    DoneLibrary done_library{};

private:
    void* handle_{};
    bool ok_{};

    template<class T>
    T symbol(const char* name) {
#if defined(__linux__) || defined(__APPLE__)
        return reinterpret_cast<T>(dlsym(handle_, name));
#else
        (void)name;
        return nullptr;
#endif
    }
};

std::vector<std::filesystem::path> font_candidates(bool mono) {
    std::vector<std::filesystem::path> result;
    if (const char* explicit_font = std::getenv(mono ? "DLS_MONO_FONT" : "DLS_UI_FONT")) {
        result.emplace_back(explicit_font);
    }

    if (mono) {
        result.insert(result.end(), {
            "/usr/share/fonts/truetype/firacode/FiraCode-Regular.ttf",
            "/usr/share/fonts/truetype/fira-code/FiraCode-Regular.ttf",
            "/usr/share/fonts/opentype/firacode/FiraCode-Regular.ttf",
            "/usr/local/share/fonts/FiraCode-Regular.ttf",
            "/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf",
            "/usr/share/fonts/opentype/noto/NotoSansMono-Regular.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
            "/usr/share/fonts/truetype/liberation2/LiberationMono-Regular.ttf",
        });
    } else {
        result.insert(result.end(), {
            "/usr/share/fonts/opentype/firamath/FiraMath-Regular.otf",
            "/usr/share/fonts/opentype/fira-math/FiraMath-Regular.otf",
            "/usr/share/fonts/truetype/firamath/FiraMath-Regular.ttf",
            "/usr/local/share/fonts/FiraMath-Regular.otf",
            // Fira Code is preferable to the generic fallbacks when Fira Math
            // is not installed, even though it makes the UI monospaced.
            "/usr/share/fonts/truetype/firacode/FiraCode-Regular.ttf",
            "/usr/share/fonts/truetype/fira-code/FiraCode-Regular.ttf",
            "/usr/share/fonts/opentype/firacode/FiraCode-Regular.ttf",
            "/usr/local/share/fonts/FiraCode-Regular.ttf",
            "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
            "/usr/share/fonts/opentype/noto/NotoSans-Regular.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
        });
    }

    if (const char* home = std::getenv("HOME")) {
        const std::filesystem::path base = std::filesystem::path(home) / ".local/share/fonts";
        if (mono) {
            result.push_back(base / "FiraCode-Regular.ttf");
            result.push_back(base / "FiraCode" / "FiraCode-Regular.ttf");
            result.push_back(base / "NotoSansMono-Regular.ttf");
            result.push_back(base / "DejaVuSansMono.ttf");
        } else {
            result.push_back(base / "FiraMath-Regular.otf");
            result.push_back(base / "FiraMath" / "FiraMath-Regular.otf");
            result.push_back(base / "FiraCode-Regular.ttf");
            result.push_back(base / "FiraCode" / "FiraCode-Regular.ttf");
            result.push_back(base / "NotoSans-Regular.ttf");
            result.push_back(base / "DejaVuSans.ttf");
        }
    }
    return result;
}

std::optional<std::filesystem::path> choose_font(bool mono) {
    for (const auto& path : font_candidates(mono)) {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error)) return path;
    }

    // Last-resort Linux search. It runs once at startup and keeps the executable
    // independent from fontconfig while still working on distributions that use
    // different font directory layouts.
    std::vector<std::filesystem::path> roots = {
        std::filesystem::path{"/usr/share/fonts"},
        std::filesystem::path{"/usr/local/share/fonts"},
    };
    if (const char* home = std::getenv("HOME")) {
        roots.emplace_back(std::filesystem::path(home) / ".local/share/fonts");
        roots.emplace_back(std::filesystem::path(home) / ".fonts");
    }

    const std::vector<std::string_view> wanted = mono
        ? std::vector<std::string_view>{
            "FiraCode-Regular.ttf",
            "FiraCode-VF.ttf",
            "NotoSansMono-Regular.ttf",
            "DejaVuSansMono.ttf",
            "LiberationMono-Regular.ttf",
            "FreeMono.ttf",
        }
        : std::vector<std::string_view>{
            "FiraMath-Regular.otf",
            "FiraMath-Regular.ttf",
            "FiraCode-Regular.ttf",
            "FiraCode-VF.ttf",
            "NotoSans-Regular.ttf",
            "DejaVuSans.ttf",
            "LiberationSans-Regular.ttf",
            "FreeSans.ttf",
        };

    for (const auto& root : roots) {
        std::error_code error;
        if (!std::filesystem::exists(root, error)) continue;
        for (std::filesystem::recursive_directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied, error), end;
             it != end && !error; it.increment(error)) {
            if (!it->is_regular_file(error)) continue;
            const auto name = it->path().filename().string();
            if (std::find(wanted.begin(), wanted.end(), name) != wanted.end()) return it->path();
        }
    }
    return std::nullopt;
}

} // namespace

bool FontAtlas::load_ui() { return load(false); }
bool FontAtlas::load_mono() { return load(true); }

bool FontAtlas::load(bool mono) {
    FreeTypeApi ft;
    const auto font_path = choose_font(mono);
    if (!ft.valid() || !font_path) return false;

    FT_Library library{};
    const FT_Error library_error = ft.init(&library);
    std::unique_ptr<FT_LibraryRec_, FreeTypeApi::DoneLibrary> library_owner{
        library,
        ft.done_library,
    };
    if (library_error != 0 || !library_owner) return false;

    FT_Face face{};
    const FT_Error face_error = ft.new_face(library_owner.get(), font_path->c_str(), 0, &face);
    std::unique_ptr<FT_FaceRec_, FreeTypeApi::DoneFace> face_owner{face, ft.done_face};
    if (face_error != 0 || !face_owner) return false;

    constexpr int pixel_height = 64;
    constexpr int atlas_w = 2048;
    constexpr int atlas_h = 1024;
    constexpr int pad = 8;
    if (ft.set_pixel_sizes(face_owner.get(), 0, pixel_height) != 0) return false;

    glyphs_ = {};
    pixels_.assign(static_cast<std::size_t>(atlas_w * atlas_h), 0);
    atlas_width_ = atlas_w;
    atlas_height_ = atlas_h;
    int pen_x = pad;
    int pen_y = pad;
    int row_h = 0;
    float max_ascent = 0.0F;
    float max_descent = 0.0F;

    std::vector<unsigned int> codepoints;
    codepoints.reserve(98);
    for (unsigned int code = 32; code < 127; ++code) codepoints.push_back(code);
    // Non-ASCII characters deliberately used by the editor/project UI.
    codepoints.push_back(0x00B7U); // middle dot
    codepoints.push_back(0x00D7U); // multiplication sign
    codepoints.push_back(0x2014U); // em dash

    for (const unsigned int code : codepoints) {
        if (ft.load_char(face_owner.get(), code, FT_LOAD_RENDER) != 0 || !face_owner->glyph) continue;
        const FT_GlyphSlot slot = face_owner->glyph;
        const int gw = static_cast<int>(slot->bitmap.width);
        const int gh = static_cast<int>(slot->bitmap.rows);
        if (pen_x + gw + pad >= atlas_w) {
            pen_x = pad;
            pen_y += row_h + pad;
            row_h = 0;
        }
        if (pen_y + gh + pad >= atlas_h) break;

        for (int y = 0; y < gh; ++y) {
            const int source_y = slot->bitmap.pitch >= 0 ? y : gh - 1 - y;
            const unsigned char* src = slot->bitmap.buffer + source_y * std::abs(slot->bitmap.pitch);
            auto* dst = pixels_.data() + static_cast<std::size_t>((pen_y + y) * atlas_w + pen_x);
            std::memcpy(dst, src, static_cast<std::size_t>(gw));
        }

        auto& glyph = glyphs_[code];
        glyph.advance = static_cast<float>(slot->advance.x) / 64.0F;
        glyph.bearing_x = static_cast<float>(slot->bitmap_left);
        glyph.bearing_y = static_cast<float>(slot->bitmap_top);
        glyph.width = static_cast<float>(gw);
        glyph.height = static_cast<float>(gh);
        glyph.u0 = static_cast<float>(pen_x) / atlas_w;
        glyph.v0 = static_cast<float>(pen_y) / atlas_h;
        glyph.u1 = static_cast<float>(pen_x + gw) / atlas_w;
        glyph.v1 = static_cast<float>(pen_y + gh) / atlas_h;
        glyph.present = true;
        max_ascent = std::max(max_ascent, glyph.bearing_y);
        max_descent = std::max(max_descent, glyph.height - glyph.bearing_y);

        pen_x += gw + pad;
        row_h = std::max(row_h, gh);
    }

    raster_height_ = static_cast<float>(pixel_height);
    ascent_ = max_ascent > 0.0F ? max_ascent : static_cast<float>(pixel_height) * 0.80F;
    descent_ = max_descent >= 0.0F ? max_descent : static_cast<float>(pixel_height) * 0.20F;
    line_height_ = std::max(ascent_ + descent_, static_cast<float>(pixel_height)) * 1.12F;
    source_name_ = font_path->filename().string();
    return true;
}

} // namespace dls::app
