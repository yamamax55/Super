#include "ui_style.h"
#include "vendor/imgui/imgui.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace sm {
namespace {

ImVec4 rgba(int r,int g,int b,float a=1.0f) { return ImVec4(r/255.0f,g/255.0f,b/255.0f,a); }

std::string utf8(const std::filesystem::path& path) {
    const auto text=path.u8string();
    return std::string(text.begin(),text.end());
}

}  // namespace

const char* uiFontName(UiFont font) {
    switch(font) {
    case UiFont::YuGothicUi: return "Yu Gothic UI";
    case UiFont::YuGothic: return "Yu Gothic";
    case UiFont::Meiryo: return "Meiryo";
    case UiFont::MsGothic: return "MS Gothic";
    case UiFont::ImGuiDefault: break;
    }
    return "ImGui default";
}

// D19 section 2.1: translucent dark navy ground (#0B1015..#111820), gold title text (#E5C158, uiBegin), cyan for the
// selection and the focus. Faction colours are left to the frame corners and lamps of each window.
void uiApplyStyle() {
    ImGuiStyle& style=ImGui::GetStyle();
    ImGui::StyleColorsDark(&style);
    style.WindowRounding=style.ChildRounding=style.FrameRounding=style.PopupRounding=0.0f;
    style.ScrollbarRounding=style.GrabRounding=style.TabRounding=0.0f;
    style.WindowBorderSize=1.0f;
    style.WindowPadding=ImVec2(12.0f,10.0f);
    style.ItemSpacing=ImVec2(8.0f,6.0f);
    float g[4];
    uiWindowGround(g);
    const ImVec4 ground(g[0],g[1],g[2],g[3]), ground2=rgba(0x11,0x18,0x20,0.94f);
    const ImVec4 cyan=rgba(0x3F,0xD0,0xE0), cyanDim=rgba(0x3F,0xD0,0xE0,0.45f), cyanFaint=rgba(0x3F,0xD0,0xE0,0.25f);
    const ImVec4 band=rgba(0x16,0x20,0x2C,0.96f), bandActive=rgba(0x1C,0x2A,0x3A,0.98f);
    auto* c=style.Colors;
    c[ImGuiCol_Text]=rgba(0xE6,0xEA,0xF0);
    c[ImGuiCol_TextDisabled]=rgba(0x8A,0x94,0xA0);
    c[ImGuiCol_WindowBg]=ground;
    c[ImGuiCol_ChildBg]=rgba(0,0,0,0);
    c[ImGuiCol_PopupBg]=ground2;
    c[ImGuiCol_Border]=rgba(0x5A,0x6E,0x82,0.70f);
    c[ImGuiCol_FrameBg]=rgba(0x1A,0x24,0x30,0.90f);
    c[ImGuiCol_FrameBgHovered]=cyanFaint;
    c[ImGuiCol_FrameBgActive]=cyanDim;
    c[ImGuiCol_TitleBg]=band;
    c[ImGuiCol_TitleBgActive]=bandActive;
    c[ImGuiCol_TitleBgCollapsed]=band;
    c[ImGuiCol_MenuBarBg]=band;
    c[ImGuiCol_Button]=rgba(0x1E,0x2C,0x3C,0.95f);
    c[ImGuiCol_ButtonHovered]=cyanFaint;
    c[ImGuiCol_ButtonActive]=cyanDim;
    c[ImGuiCol_Header]=rgba(0x3F,0xD0,0xE0,0.32f);
    c[ImGuiCol_HeaderHovered]=cyanFaint;
    c[ImGuiCol_HeaderActive]=cyanDim;
    c[ImGuiCol_CheckMark]=cyan;
    c[ImGuiCol_SliderGrab]=cyan;
    c[ImGuiCol_SliderGrabActive]=cyan;
    c[ImGuiCol_ResizeGrip]=cyanFaint;
    c[ImGuiCol_ResizeGripHovered]=cyanDim;
    c[ImGuiCol_ResizeGripActive]=cyan;
    c[ImGuiCol_Separator]=rgba(0x5A,0x6E,0x82,0.60f);
    c[ImGuiCol_SeparatorHovered]=cyanDim;
    c[ImGuiCol_SeparatorActive]=cyan;
    c[ImGuiCol_TableHeaderBg]=band;
    c[ImGuiCol_DragDropTarget]=cyan;
    c[ImGuiCol_NavCursor]=cyan;
}

void uiClearColor(float out[4]) {
    // The space behind the windows: darker than the window ground so the translucent windows read as panels.
    out[0]=0x05/255.0f; out[1]=0x08/255.0f; out[2]=0x0C/255.0f; out[3]=1.0f;
}

void uiWindowGround(float out[4]) {
    out[0]=0x0B/255.0f; out[1]=0x10/255.0f; out[2]=0x15/255.0f; out[3]=0.88f;
}

unsigned int uiGold() { return IM_COL32(0xE5,0xC1,0x58,0xFF); }
unsigned int uiCyan() { return IM_COL32(0x3F,0xD0,0xE0,0xFF); }

// The faces are the ones of the old executable (imgui_view.cpp): YuGothM.ttc face 1 is Yu Gothic UI, YuGothR.ttc face 0 Yu
// Gothic, meiryo.ttc face 0 Meiryo, msgothic.ttc face 0 MS Gothic. The font files are never put in the repository. ImGui 1.92
// loads glyphs as they are needed, so no Japanese range is built.
unsigned int uiTone(UiTone tone) {
    switch(tone) {
    case UiTone::Gold: return uiGold();
    case UiTone::Cyan: return uiCyan();
    case UiTone::Text: return IM_COL32(0xE6,0xEA,0xF0,0xFF);
    case UiTone::Muted: return IM_COL32(0xA9,0xB8,0xC8,0xFF);
    case UiTone::Line: return IM_COL32(0x2A,0x3B,0x4E,0xFF);
    case UiTone::Track: return IM_COL32(0x1B,0x2A,0x3A,0xE0);
    case UiTone::Grid: return IM_COL32(0x2D,0xD4,0xBF,0x10);
    case UiTone::Ground: return IM_COL32(0x0B,0x10,0x15,0xD9);
    case UiTone::Red: return IM_COL32(0xDC,0x26,0x26,0xFF);
    case UiTone::RedSoft: return IM_COL32(0xFC,0xA5,0xA5,0xFF);
    case UiTone::RedFaint: return IM_COL32(0xDC,0x26,0x26,0x8C);
    case UiTone::Amber: return IM_COL32(0xF5,0x9E,0x0B,0xFF);
    case UiTone::Violet: return IM_COL32(0xA5,0xB4,0xFC,0xFF);
    case UiTone::VioletFaint: return IM_COL32(0x81,0x8C,0xF8,0x1A);
    case UiTone::CyanFaint: return IM_COL32(0x3F,0xD0,0xE0,0x80);
    case UiTone::Space: return IM_COL32(0x04,0x07,0x0D,0xFF);    // the deep space under the map
    case UiTone::Star: return IM_COL32(0xD8,0xE4,0xF4,0xFF);
    case UiTone::Nebula: return IM_COL32(0x5B,0x4B,0x8A,0xFF);   // the dark nebulae's contour lines
    }
    return uiCyan();
}

unsigned int uiToneAlpha(UiTone tone,int alpha) {
    const unsigned int a=static_cast<unsigned int>(alpha<0?0:(alpha>255?255:alpha));
    return (uiTone(tone)&~IM_COL32_A_MASK)|(a<<IM_COL32_A_SHIFT);
}

UiFont uiLoadFont(ImGuiIO& io,float px,bool fontMissing) {
    wchar_t* root=nullptr;
    size_t rootLength=0;
    const bool haveRoot=_wdupenv_s(&root,&rootLength,L"WINDIR")==0 && root && *root;
    const std::filesystem::path fonts=std::filesystem::path(haveRoot?root:L"C:\\Windows")/L"Fonts";
    std::free(root);
    struct Face { const wchar_t* file; int index; UiFont font; };
    // A face that cannot be read is passed over, never asserted on: NoLoadError covers the file, and the error recovery's
    // assert is off while the faces are tried.
    const bool assertOnError=io.ConfigErrorRecoveryEnableAssert;
    io.ConfigErrorRecoveryEnableAssert=false;
    if(!fontMissing) {
        for(const Face face:{Face{L"YuGothM.ttc",1,UiFont::YuGothicUi},Face{L"YuGothR.ttc",0,UiFont::YuGothic},
                             Face{L"meiryo.ttc",0,UiFont::Meiryo},Face{L"msgothic.ttc",0,UiFont::MsGothic}}) {
            const auto path=fonts/face.file;
            std::error_code error;
            if(!std::filesystem::exists(path,error)) continue;
            // BUG-019: a file of 100 bytes or fewer stops ImGui on its own assert; try the next face.
            const auto size=std::filesystem::file_size(path,error);
            if(error || size<=100) continue;
            ImFontConfig config;
            config.FontNo=face.index;
            config.Flags|=ImFontFlags_NoLoadError;
            if(io.Fonts->AddFontFromFileTTF(utf8(path).c_str(),px,&config)) {
                io.ConfigErrorRecoveryEnableAssert=assertOnError;
                return face.font;
            }
        }
    }
    io.ConfigErrorRecoveryEnableAssert=assertOnError;
    ImFontConfig fallback;
    fallback.SizePixels=px;
    io.Fonts->AddFontDefault(&fallback);
    return UiFont::ImGuiDefault;
}

namespace {
ImFont* titleFont=nullptr;
}
void uiLoadTitleFont(ImGuiIO& io,bool fontMissing) {
    titleFont=nullptr;
    if(fontMissing) return;
    wchar_t* root=nullptr;
    size_t rootLength=0;
    const bool haveRoot=_wdupenv_s(&root,&rootLength,L"WINDIR")==0 && root && *root;
    const std::filesystem::path fonts=std::filesystem::path(haveRoot?root:L"C:\\Windows")/L"Fonts";
    std::free(root);
    const bool assertOnError=io.ConfigErrorRecoveryEnableAssert;
    io.ConfigErrorRecoveryEnableAssert=false;
    for(const wchar_t* file:{L"yumindb.ttf",L"yumin.ttf"}) {
        const auto path=fonts/file;
        std::error_code error;
        if(!std::filesystem::exists(path,error)) continue;
        const auto size=std::filesystem::file_size(path,error);
        if(error || size<=100) continue;   // BUG-019, as uiLoadFont
        ImFontConfig config;
        config.Flags|=ImFontFlags_NoLoadError;
        titleFont=io.Fonts->AddFontFromFileTTF(utf8(path).c_str(),96.0f,&config);
        if(titleFont) break;
    }
    io.ConfigErrorRecoveryEnableAssert=assertOnError;
}
ImFont* uiTitleFont() { return titleFont; }

bool uiBegin(const char* name,bool* open,int flags) {
    ImGui::PushStyleColor(ImGuiCol_Text,ImGui::ColorConvertU32ToFloat4(uiGold()));
    const bool shown=ImGui::Begin(name,open,flags);
    ImGui::PopStyleColor();
    return shown;
}

namespace {
int factionAccent=-1;
}
void uiSetFactionAccent(int faction) { factionAccent=faction<0?-1:faction==0?0:1; }
int uiFactionAccent() { return factionAccent; }
// 2026-11-26 (the user's decision): the alliance blue (cyan), the empire red, as on the map.
unsigned int uiAccent() { return factionAccent==1?uiCyan():(factionAccent==0?uiTone(UiTone::Red):uiGold()); }

void uiCornerMarks(unsigned int color,float length) {
    const ImVec2 min=ImGui::GetWindowPos();
    const ImVec2 max(min.x+ImGui::GetWindowWidth(),min.y+ImGui::GetWindowHeight());
    ImDrawList* draw=ImGui::GetWindowDrawList();
    draw->PushClipRect(min,max,false);
    const float t=2.0f;
    draw->AddRectFilled(min,ImVec2(min.x+length,min.y+t),color);
    draw->AddRectFilled(min,ImVec2(min.x+t,min.y+length),color);
    draw->AddRectFilled(ImVec2(max.x-length,min.y),ImVec2(max.x,min.y+t),color);
    draw->AddRectFilled(ImVec2(max.x-t,min.y),ImVec2(max.x,min.y+length),color);
    draw->AddRectFilled(ImVec2(min.x,max.y-t),ImVec2(min.x+length,max.y),color);
    draw->AddRectFilled(ImVec2(min.x,max.y-length),ImVec2(min.x+t,max.y),color);
    draw->AddRectFilled(ImVec2(max.x-length,max.y-t),max,color);
    draw->AddRectFilled(ImVec2(max.x-t,max.y-length),max,color);
    // The faction's mark at the middle of the top edge, clear of the title (left) and the window's buttons (right).
    if(factionAccent>=0) {
        const ImVec2 c(std::floor((min.x+max.x)*0.5f),min.y+4.0f);
        if(factionAccent==0)
            draw->AddQuadFilled(ImVec2(c.x,c.y-3.5f),ImVec2(c.x+3.5f,c.y),ImVec2(c.x,c.y+3.5f),ImVec2(c.x-3.5f,c.y),color);
        else
            draw->AddRectFilled(ImVec2(c.x-5.0f,c.y-1.5f),ImVec2(c.x+5.0f,c.y+1.5f),color);
    }
    draw->PopClipRect();
}

void uiCardBand(unsigned int color,float height) {
    const ImVec2 at=ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddRectFilled(at,ImVec2(at.x+3.0f,at.y+height),color);
}

}  // namespace sm
