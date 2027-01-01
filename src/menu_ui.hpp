#pragma once
#include "imgui.h"
#include <string>
#include <windows.h>
#include "launcher_version.h"
namespace gm { namespace ui {
#ifdef PETITPLANET_EDITION_TTXM
inline constexpr bool TtxmEdition = true;
#else
inline constexpr bool TtxmEdition = false;
#endif
inline constexpr char ReleasesUrl[] = "https://github.com/MegumiKatou02/PetitPlanet-Meguri/releases";
inline constexpr char BrandName[] = "Meguri";
inline constexpr char MenuWindowName[] = "Meguri##GM";
// GPU texture of the brand icon set by the renderer; 0 falls back to the vector mark.
inline ImTextureID brandTexture = 0;
inline void SetBrandTexture(ImTextureID texture) { brandTexture = texture; }

constexpr ImVec4 Rgb(unsigned hex) {
    return ImVec4(float((hex >> 16) & 255) / 255.f, float((hex >> 8) & 255) / 255.f,
        float(hex & 255) / 255.f, 1.f);
}

namespace palette {
inline constexpr auto Accent = Rgb(0xCBBEFF);
inline constexpr auto Primary = Rgb(0xAB95F4);
inline constexpr auto PrimaryHover = Rgb(0xC0ACFF);
inline constexpr auto PrimaryActive = Rgb(0x9C84E1);
inline constexpr auto PrimaryInk = Rgb(0x201530);
inline constexpr auto NavigationSelected = Rgb(0x352850);
inline constexpr auto SwitchOn = Rgb(0x7456C5);
inline constexpr auto SwitchOnHover = Rgb(0x8769D7);
inline constexpr auto SwitchOff = Rgb(0x39314D);
inline constexpr auto SwitchOffHover = Rgb(0x4B3E62);
inline constexpr auto SwitchKnob = Rgb(0xF4EEFF);
inline constexpr auto Connected = Rgb(0xA2DABF);
inline constexpr auto Attention = Rgb(0xF0BC7C);
}

enum class Language { Vietnamese,English };
enum class Page { General,Esp,Collection,Misc,Appearance,Count };
inline Language language=Language::Vietnamese;
inline Page page=Page::General;
inline const char* T(const char* vi,const char* en) { return language==Language::Vietnamese?vi:en; }
inline std::string Label(const char* id,const char* vi,const char* en) { return std::string(T(vi,en))+"###"+id; }
inline bool PageVisible(Page value) {
    if (!TtxmEdition) return true;
    return value == Page::General || value == Page::Appearance;
}
inline const char* PageName(Page value) {
    switch(value) {
    case Page::General:return T("Chung","General");
    case Page::Esp:return T("ESP","ESP");
    case Page::Collection:return T("Tự động","Automation");
    case Page::Misc:return T("Khác","Misc");
    default:return T("Ngoại hình","Appearance");
    }
}
inline bool LoadFonts() {
    auto& io=ImGui::GetIO(); char windowsPath[MAX_PATH]{};
    // ImGui keeps this pointer until the atlas is built. The CJK glyph ranges
    // stay because game data names (Luca/outfit/card names) can be Chinese.
    static const ImWchar ranges[]={
        0x0020,0x024F, 0x0300,0x052F, 0x1100,0x11FF, 0x1E00,0x1EFF,
        0x2000,0x26FF, 0x3000,0x318F, 0x31F0,0x31FF, 0x3400,0x9FFF,
        0xA960,0xA97F, 0xAC00,0xD7FF, 0xF900,0xFAFF, 0xFF00,0xFFEF,
        0xFFFD,0xFFFD, 0};
    bool loaded=false,cjk=false;
    io.Fonts->TexDesiredWidth=4096;
    auto add=[&](const std::string& path,bool isCjk) {
        ImFontConfig config; config.MergeMode=loaded;
        config.OversampleH=1; config.OversampleV=1;
        if(io.Fonts->AddFontFromFileTTF(path.c_str(),17.f,&config,ranges)) {
            loaded=true; if(isCjk) cjk=true;
        }
    };
    if(GetWindowsDirectoryA(windowsPath,MAX_PATH)) {
        // Retain the existing menu face, then fill missing glyphs. Windows
        // language packs vary, so no single optional font is assumed present.
        for(const char* file:{"msyh.ttc","YuGothR.ttc","meiryo.ttc","malgun.ttf","simsun.ttc","segoeui.ttf","arial.ttf"}) {
            std::string path=std::string(windowsPath)+"\\Fonts\\"+file;
            if(GetFileAttributesA(path.c_str())==INVALID_FILE_ATTRIBUTES) continue;
            add(path,std::string(file)!="segoeui.ttf"&&std::string(file)!="arial.ttf");
        }
    }
    if(!loaded||!cjk) {
        // Wine/yaagl (macOS): the prefix's C:\windows\Fonts has none of the
        // Windows font files above (or only stub fonts without Vietnamese
        // glyphs), so fall back to the host's macOS system fonts through the
        // default Z: drive mapping (Z:\ == /). Arial Unicode has Vietnamese and
        // CJK in one face; the others cover the rest of the macOS installs.
        struct Candidate { const char* path; bool cjk; };
        static const Candidate macFonts[]={
            {"Z:\\System\\Library\\Fonts\\Supplemental\\Arial Unicode.ttf",true},
            {"Z:\\Library\\Fonts\\Arial Unicode.ttf",true},
            {"Z:\\System\\Library\\Fonts\\Supplemental\\Arial.ttf",false},
            {"Z:\\System\\Library\\Fonts\\Supplemental\\Tahoma.ttf",false},
            {"Z:\\System\\Library\\Fonts\\PingFang.ttc",true},
            {"Z:\\System\\Library\\Fonts\\STHeiti Light.ttc",true},
            {"Z:\\System\\Library\\Fonts\\Hiragino Sans GB.ttc",true},
            {"Z:\\System\\Library\\Fonts\\Songti.ttc",true},
        };
        for(const auto& font:macFonts) {
            if(loaded&&cjk) break;
            if(GetFileAttributesA(font.path)==INVALID_FILE_ATTRIBUTES) continue;
            add(font.path,font.cjk);
        }
        if(!loaded&&GetWindowsDirectoryA(windowsPath,MAX_PATH)) {
            // Wine ships its own fonts under the same directory with other names.
            for(const char* file:{"tahoma.ttf","verdana.ttf","simsun.ttc"}) {
                if(loaded) break;
                add(std::string(windowsPath)+"\\Fonts\\"+file,false);
            }
        }
    }
    if(!loaded) io.Fonts->AddFontDefault();
    return cjk;
}
inline void ApplyTheme() {
    ImGui::StyleColorsDark(); auto& s=ImGui::GetStyle();
    s.WindowRounding=16; s.ChildRounding=11; s.FrameRounding=7; s.PopupRounding=9;
    s.GrabRounding=4; s.ScrollbarRounding=8; s.WindowBorderSize=1; s.ChildBorderSize=1;
    s.WindowPadding=ImVec2(20,18); s.FramePadding=ImVec2(10,7); s.ItemSpacing=ImVec2(10,10);
    s.ItemInnerSpacing=ImVec2(8,6); s.ScrollbarSize=6; s.GrabMinSize=12;
    auto& colors = s.Colors;
    colors[ImGuiCol_WindowBg] = Rgb(0x161324);
    colors[ImGuiCol_WindowBg].w = .98f;
    colors[ImGuiCol_ChildBg] = Rgb(0x201B31);
    colors[ImGuiCol_PopupBg] = Rgb(0x28203C);
    colors[ImGuiCol_Border] = Rgb(0x403552);
    colors[ImGuiCol_Text] = Rgb(0xF0EBFA);
    colors[ImGuiCol_TextDisabled] = Rgb(0xADA2C0);
    colors[ImGuiCol_FrameBg] = Rgb(0x2D2542);
    colors[ImGuiCol_FrameBgHovered] = Rgb(0x393054);
    colors[ImGuiCol_FrameBgActive] = Rgb(0x493967);
    colors[ImGuiCol_Button] = Rgb(0x33294C);
    colors[ImGuiCol_ButtonHovered] = Rgb(0x483660);
    colors[ImGuiCol_ButtonActive] = Rgb(0x563F75);
    colors[ImGuiCol_CheckMark] = palette::Accent;
    colors[ImGuiCol_SliderGrab] = palette::Primary;
    colors[ImGuiCol_SliderGrabActive] = palette::PrimaryHover;
    colors[ImGuiCol_Header] = palette::NavigationSelected;
    colors[ImGuiCol_HeaderHovered] = colors[ImGuiCol_ButtonHovered];
    colors[ImGuiCol_HeaderActive] = colors[ImGuiCol_ButtonActive];
    colors[ImGuiCol_Separator] = colors[ImGuiCol_Border];
    colors[ImGuiCol_SeparatorHovered] = Rgb(0x8A73AC);
    colors[ImGuiCol_SeparatorActive] = palette::Primary;
    colors[ImGuiCol_ResizeGrip] = Rgb(0x403352);
    colors[ImGuiCol_ResizeGripHovered] = colors[ImGuiCol_SeparatorHovered];
    colors[ImGuiCol_ResizeGripActive] = palette::Primary;
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0,0,0,0);
    colors[ImGuiCol_ScrollbarGrab] = Rgb(0x685784);
    colors[ImGuiCol_ScrollbarGrabHovered] = colors[ImGuiCol_SeparatorHovered];
    colors[ImGuiCol_ScrollbarGrabActive] = palette::Primary;
    colors[ImGuiCol_TextSelectedBg] = ImVec4(.62f,.48f,.88f,.42f);
    colors[ImGuiCol_NavCursor] = palette::Accent;
    colors[ImGuiCol_PlotHistogram] = palette::Primary;
}
}}
