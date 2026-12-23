/*
 * fefw-ps5-recomp — Native PS5 In-Game Menu & 5-Position FPS HUD (nxrt::gfx::Overlay)
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Palette matches Fire Emblem: Fortune's Weave in-game UI:
 *   - Panel bg:        #11222C (translucent dark slate-teal)
 *   - Header bg:       #0D1B23
 *   - Metallic border: #5D747E / gold accent #C9B684
 *   - Selected row:    #3A3F32 with #C6B074 highlight border
 *   - Primary text:    #ECE8DC (ivory), muted #8EA3AD
 *
 * Scoped strictly to PS5 controls (no PC window/keyboard/DLSS/RenderDoc options),
 * 100% clean English ASCII, with 5-position adjustable FPS HUD (Golden Rules).
 */
#include "nxrt/overlay.h"

#include <volk.h>
#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include "nxrt/config.h"
#include "nxrt/extras.h"
#include "gfx/play/play_ui.h"
#include "nxrt/gfx.h"
#include "nxrt/input_source.h"
#include "nxrt/log.h"
#include "nxrt/nvn.h"
#include "nxrt/nvn_backend.h"
#include "nxrt/platform.h"
#include "nxrt/services_api.h"
#include "fps_stats.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <unistd.h>
#include <vector>

#ifdef __PROSPERO__
#include <pthread.h>
extern "C" {
extern int32_t sceSystemServiceLoadExec(const char *path, const char *const argv[]);
extern int32_t sceKernelUsleep(uint32_t microseconds);
extern void fefw_ps5_install_sig_handlers(void);
extern void fefw_ps5_frame_heartbeat(void);
extern const char *fefw_ps5_writable_root(void);
}
#endif

namespace nxrt::gfx {
namespace {

constexpr const char *kTag = "overlay_ps5";
std::atomic<int> g_shader_backlog{0};

/* UTF-8 helpers for swkbd (max_len is in UTF-16 code units, matching Nintendo swkbd / am.cpp). */
size_t utf8_char_bytes(unsigned char lead) {
    if (lead < 0x80u) return 1;
    if ((lead & 0xE0u) == 0xC0u) return 2;
    if ((lead & 0xF0u) == 0xE0u) return 3;
    if ((lead & 0xF8u) == 0xF0u) return 4;
    return 1;
}

size_t utf8_utf16_len(const std::string &s) {
    size_t u16 = 0;
    size_t i = 0;
    while (i < s.size()) {
        const size_t n = utf8_char_bytes(static_cast<unsigned char>(s[i]));
        if (i + n > s.size()) {
            u16 += 1;
            break;
        }
        u16 += (n == 4) ? 2 : 1;
        i += n;
    }
    return u16;
}

std::string utf8_truncate_utf16(const std::string &s, size_t max_u16) {
    size_t u16 = 0;
    size_t i = 0;
    while (i < s.size()) {
        const size_t n = utf8_char_bytes(static_cast<unsigned char>(s[i]));
        if (i + n > s.size()) break;
        const size_t units = (n == 4) ? 2 : 1;
        if (u16 + units > max_u16) break;
        u16 += units;
        i += n;
    }
    return s.substr(0, i);
}

void utf8_pop_back(std::string &s) {
    while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0u) == 0x80u) {
        s.pop_back();
    }
    if (!s.empty()) s.pop_back();
}

/* 5-position FPS HUD (0=Off, 1=Top-Left, 2=Top-Center, 3=Top-Right, 4=Bottom-Left, 5=Bottom-Right) */
constexpr const char *kHudPosNames[6] = {
    "Off",
    "Top-Left",
    "Top-Center",
    "Top-Right",
    "Bottom-Left",
    "Bottom-Right",
};

constexpr const char *kResNames[3] = {
    "1080P (RESTART)",
    "1440P (RESTART)",
    "4K NATIVE (RESTART)",
};

constexpr const char *kResShort[3] = {
    "1080P",
    "1440P",
    "4K",
};

constexpr double kFpsTargets[3] = {30.0, 60.0, 0.0};
constexpr const char *kFpsLabels[3] = {"30 FPS (Native)", "60 FPS", "Uncapped"};

/* Apply Fire Emblem: Fortune's Weave slate-teal & gold theme to ImGui */
void apply_fefw_theme(ImGuiStyle &st) {
    ImGui::StyleColorsDark(&st);
    st.WindowRounding = 2.0f;
    st.ChildRounding = 2.0f;
    st.FrameRounding = 2.0f;
    st.PopupRounding = 2.0f;
    st.GrabRounding = 2.0f;
    st.TabRounding = 2.0f;
    st.WindowBorderSize = 2.0f;
    st.FrameBorderSize = 1.0f;
    st.WindowPadding = ImVec2(18.0f, 14.0f);
    st.FramePadding = ImVec2(10.0f, 6.0f);
    st.ItemSpacing = ImVec2(10.0f, 8.0f);

    ImVec4 *c = st.Colors;
    c[ImGuiCol_Text]                 = ImVec4(0.925f, 0.910f, 0.863f, 1.00f); /* #ECE8DC ivory */
    c[ImGuiCol_TextDisabled]         = ImVec4(0.557f, 0.639f, 0.678f, 1.00f); /* #8EA3AD muted slate */
    c[ImGuiCol_WindowBg]             = ImVec4(0.067f, 0.133f, 0.173f, 0.94f); /* #11222C dark slate-teal */
    c[ImGuiCol_ChildBg]              = ImVec4(0.055f, 0.110f, 0.145f, 0.85f); /* #0E1C25 */
    c[ImGuiCol_PopupBg]              = ImVec4(0.067f, 0.133f, 0.173f, 0.96f);
    c[ImGuiCol_Border]               = ImVec4(0.365f, 0.455f, 0.494f, 0.92f); /* #5D747E metallic border */
    c[ImGuiCol_BorderShadow]         = ImVec4(0.020f, 0.045f, 0.060f, 0.60f);
    c[ImGuiCol_FrameBg]              = ImVec4(0.090f, 0.176f, 0.224f, 0.90f); /* #172D39 */
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.227f, 0.247f, 0.196f, 0.95f); /* #3A3F32 olive-gold */
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.310f, 0.325f, 0.235f, 1.00f);
    c[ImGuiCol_TitleBg]              = ImVec4(0.051f, 0.106f, 0.137f, 0.98f); /* #0D1B23 deep header */
    c[ImGuiCol_TitleBgActive]        = ImVec4(0.051f, 0.106f, 0.137f, 0.98f);
    c[ImGuiCol_TitleBgCollapsed]     = ImVec4(0.051f, 0.106f, 0.137f, 0.85f);
    c[ImGuiCol_Header]               = ImVec4(0.227f, 0.247f, 0.196f, 0.92f); /* #3A3F32 selected row */
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.290f, 0.310f, 0.225f, 0.98f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.350f, 0.360f, 0.250f, 1.00f);
    c[ImGuiCol_Button]               = ImVec4(0.110f, 0.205f, 0.255f, 0.92f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.227f, 0.247f, 0.196f, 0.98f); /* #3A3F32 */
    c[ImGuiCol_ButtonActive]         = ImVec4(0.340f, 0.345f, 0.240f, 1.00f);
    c[ImGuiCol_CheckMark]            = ImVec4(0.788f, 0.714f, 0.518f, 1.00f); /* #C9B684 gold */
    c[ImGuiCol_SliderGrab]           = ImVec4(0.776f, 0.690f, 0.455f, 1.00f); /* #C6B074 gold */
    c[ImGuiCol_SliderGrabActive]     = ImVec4(0.886f, 0.827f, 0.639f, 1.00f); /* #E2D3A3 */
    c[ImGuiCol_Separator]            = ImVec4(0.310f, 0.396f, 0.435f, 0.85f); /* #4F656F */
    c[ImGuiCol_NavHighlight]         = ImVec4(0.776f, 0.690f, 0.455f, 1.00f); /* #C6B074 gold nav */
}

}  // namespace

void set_shader_backlog(int pending) { g_shader_backlog.store(pending, std::memory_order_relaxed); }
int shader_backlog() { return g_shader_backlog.load(std::memory_order_relaxed); }
void draw_mod_panels() {}
bool has_mod_panels() { return false; }

struct Overlay::Impl {
    Context ctx{};
    ImGuiContext *imgui = nullptr;
    ImGuiStyle base_style{};
    VkFormat color_format = VK_FORMAT_B8G8R8A8_UNORM;
    bool backend_ready = false;
    float ui_scale = 1.0f;

    std::mutex mu;
    std::atomic<bool> visible{false};
    std::atomic<uint64_t> drawn{0};
    std::chrono::steady_clock::time_point last_frame = std::chrono::steady_clock::now();

    /* PS5-scoped settings */
    int hud_pos = 2;       /* 0=Off, 1=Top-Left, 2=Top-Center, 3=Top-Right, 4=Bottom-Left, 5=Bottom-Right */
    int last_hud_pos = 2;  /* Last non-zero HUD position restored when L3+R3 re-enables HUD */
    int hud_mode = 2;      /* 0=Off, 1=Compact (FPS only), 2=Full (FPS + ms + Res) */
    int res_idx = 1;       /* 0=1080P, 1=1440P, 2=4K */
    int fps_idx = 1;       /* 0=30, 1=60, 2=Uncapped */
    int upscale_idx = 0;   /* 0=Off, 1=FSR 1 (EASU+RCAS), 2=NIS */
    int sharp_pct = 80;    /* 0..100 % */
    int lang_idx = 0;      /* 0=Auto (PS5), 1=es-419, 2=es, 3=en-US, ... */
    int audio_vol = 100;   /* 0..100 % */
    bool show_frametime = true;
    int selected_row = 0;
    std::string status_msg;

    /* Native DualSense On-Screen Keyboard (swkbdui) */
    Overlay *owner = nullptr;
    std::atomic<bool> kbd_pump_stop{false};
#ifdef __PROSPERO__
    pthread_t kbd_pump_thread{};
    bool kbd_pump_started = false;
#endif
    uint64_t kbd_id = 0;
    nxrt::services::swkbdui::Request kbd_req{};
    std::string kbd_text;
    int kbd_row = 0;
    int kbd_col = 0;
    bool kbd_upper = true;
    uint64_t kbd_prev_buttons = 0;
    uint64_t kbd_swallow_mask = 0;
    int kbd_repeat_dir = 0;
    std::chrono::steady_clock::time_point kbd_repeat_at{};

    void sync_swkbd_locked() {
        nxrt::services::swkbdui::Request r{};
        uint64_t id = nxrt::services::swkbdui::pending(&r);
        if (id != kbd_id) {
            kbd_id = id;
            if (id != 0) {
                kbd_req = r;
                kbd_text = r.initial;
                if (kbd_req.max_len > 0) {
                    kbd_text = utf8_truncate_utf16(kbd_text, kbd_req.max_len);
                }
                kbd_row = 0;
                kbd_col = 0;
                kbd_upper = true;
                kbd_prev_buttons = 0;
                NXLOG_I(kTag, "PS5 On-Screen Keyboard opened (id=%llu, initial='%s', max=%u)",
                        static_cast<unsigned long long>(id), kbd_text.c_str(), kbd_req.max_len);
            }
        }
    }

    void draw_swkbd(const FrameInfo &f) {
        if (kbd_id == 0) return;
        static constexpr const char *kRowsUpper[4] = {
            "1234567890",
            "QWERTYUIOP",
            "ASDFGHJKL-",
            "ZXCVBNM_ ."
        };
        static constexpr const char *kRowsLower[4] = {
            "1234567890",
            "qwertyuiop",
            "asdfghjkl-",
            "zxcvbnm_ ."
        };
        const char *const *rows = kbd_upper ? kRowsUpper : kRowsLower;

        const float w = static_cast<float>(f.extent.width);
        const float h = static_cast<float>(f.extent.height);
        ImGui::SetNextWindowPos(ImVec2(w * 0.5f, h * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(720.0f * ui_scale, 0.0f), ImGuiCond_Always);
        constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav;
        const char *title = kbd_req.header.empty() ? "Enter Name  -  PS5 Keyboard" : kbd_req.header.c_str();
        if (ImGui::Begin(title, nullptr, kFlags)) {
            const ImVec4 gold(0.886f, 0.827f, 0.639f, 1.0f);
            const ImVec4 muted(0.557f, 0.639f, 0.678f, 1.0f);
            const ImVec4 sel_bg(0.227f, 0.247f, 0.196f, 1.0f);
            const ImVec4 sel_bd(0.776f, 0.690f, 0.455f, 1.0f);

            /* Current text preview box */
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.045f, 0.090f, 0.120f, 0.96f));
            ImGui::BeginChild("##kbd_preview", ImVec2(-1.0f, 48.0f * ui_scale), true);
            std::string disp = kbd_text + "_";
            ImGui::TextColored(gold, " %s", disp.c_str());
            ImGui::EndChild();
            ImGui::PopStyleColor();
            ImGui::Spacing();

            const float kw = 60.0f * ui_scale;
            const float kh = 42.0f * ui_scale;
            for (int r = 0; r < 4; ++r) {
                for (int c = 0; c < 10; ++c) {
                    if (c > 0) ImGui::SameLine();
                    bool sel = (kbd_row == r && kbd_col == c);
                    if (sel) {
                        ImGui::PushStyleColor(ImGuiCol_Button, sel_bg);
                        ImGui::PushStyleColor(ImGuiCol_Border, sel_bd);
                    }
                    char lbl[8];
                    char ch = rows[r][c];
                    if (ch == ' ') std::snprintf(lbl, sizeof(lbl), "SPC");
                    else std::snprintf(lbl, sizeof(lbl), "%c", ch);
                    ImGui::PushID(r * 16 + c);
                    ImGui::Button(lbl, ImVec2(kw, kh));
                    ImGui::PopID();
                    if (sel) ImGui::PopStyleColor(2);
                }
            }
            ImGui::Spacing();
            static constexpr const char *kActions[4] = {"SHIFT", "BACKSPACE", "CONFIRM (OK)", "CANCEL"};
            const float aw = 160.0f * ui_scale;
            for (int c = 0; c < 4; ++c) {
                if (c > 0) ImGui::SameLine();
                bool sel = (kbd_row == 4 && kbd_col == c);
                if (sel) {
                    ImGui::PushStyleColor(ImGuiCol_Button, sel_bg);
                    ImGui::PushStyleColor(ImGuiCol_Border, sel_bd);
                }
                ImGui::PushID(100 + c);
                ImGui::Button(kActions[c], ImVec2(aw, kh));
                ImGui::PopID();
                if (sel) ImGui::PopStyleColor(2);
            }
            ImGui::Spacing();
            ImGui::TextColored(muted, "D-Pad/Stick: Move  |  X: Type  |  Square: Del  |  Triangle: Shift  |  Options: OK  |  O: Cancel");
        }
        ImGui::End();
    }

    /* DualSense state */
    uint64_t prev_buttons = 0;
    uint64_t swallow_mask = 0;
    std::chrono::steady_clock::time_point last_menu_toggle{};
    std::chrono::steady_clock::time_point last_hud_toggle{};
    std::chrono::steady_clock::time_point last_snap_poll{};
    float rstick_x = 0.0f;
    float rstick_y = 0.0f;

    /* Rolling FPS stats & Golden Rules 4.5s boot toast */
    double fps_ema = 0.0;
    double ms_ema = 0.0;
    bool toast_started = false;
    bool toast_done = false;
    std::chrono::steady_clock::time_point toast_t0{};

    void draw_boot_toast(const FrameInfo &f, float alpha) {
        if (alpha <= 0.005f) return;
        const float pad = 24.0f * ui_scale;
        const float w = static_cast<float>(f.extent.width);
        const float h = static_cast<float>(f.extent.height);
        /* Avoid colliding with Bottom-Right FPS HUD if active */
        const float y_off = (hud_pos == 5) ? (pad + 54.0f * ui_scale) : pad;
        ImGui::SetNextWindowPos(ImVec2(w - pad, h - y_off), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.86f * alpha);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
        constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
        if (ImGui::Begin("##fefw_ps5_boot_toast", nullptr, kFlags)) {
            const ImVec4 gold(0.788f, 0.714f, 0.518f, alpha);
            const ImVec4 muted(0.557f, 0.639f, 0.678f, alpha);
            ImGui::TextColored(gold, "PS5 PORT");
            ImGui::SameLine();
            ImGui::TextColored(muted, "// GITHUB.COM/CLOUDINY");
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }

    void update_scale(VkExtent2D ext) {
        float s = std::clamp(static_cast<float>(ext.height) / 1080.0f, 0.75f, 2.25f);
        if (std::fabs(s - ui_scale) > 0.01f) {
            ui_scale = s;
            ImGuiStyle st = base_style;
            st.ScaleAllSizes(s);
            ImGui::GetStyle() = st;
            ImGui::GetIO().FontGlobalScale = s;
        }
    }

    void draw_fps_hud(const FrameInfo &f) {
        if (hud_pos <= 0 || hud_pos > 5 || hud_mode <= 0) return;
        const float pad = 22.0f * ui_scale;
        const float w = static_cast<float>(f.extent.width);
        const float h = static_cast<float>(f.extent.height);
        ImVec2 pos(pad, pad), pivot(0.0f, 0.0f);
        switch (hud_pos) {
            case 1: pos = ImVec2(pad, pad);         pivot = ImVec2(0.0f, 0.0f); break; /* Top-Left */
            case 2: pos = ImVec2(w * 0.5f, pad);    pivot = ImVec2(0.5f, 0.0f); break; /* Top-Center */
            case 3: pos = ImVec2(w - pad, pad);     pivot = ImVec2(1.0f, 0.0f); break; /* Top-Right */
            case 4: pos = ImVec2(pad, h - pad);     pivot = ImVec2(0.0f, 1.0f); break; /* Bottom-Left */
            case 5: pos = ImVec2(w - pad, h - pad); pivot = ImVec2(1.0f, 1.0f); break; /* Bottom-Right */
        }
        ImGui::SetNextWindowPos(pos, ImGuiCond_Always, pivot);
        ImGui::SetNextWindowBgAlpha(0.84f);
        constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
        if (ImGui::Begin("##fefw_ps5_fps_hud", nullptr, kFlags)) {
            const ImVec4 gold(0.886f, 0.827f, 0.639f, 1.0f);
            const ImVec4 muted(0.557f, 0.639f, 0.678f, 1.0f);
            const int backlog = shader_backlog();
            ImGui::TextColored(gold, "%4.1f FPS", fps_ema);
            if (hud_mode >= 2) {
                if (show_frametime) {
                    ImGui::SameLine();
                    ImGui::TextColored(muted, "| %.1f ms", ms_ema);
                }
                const char *ren_lbl = kResShort[std::clamp(res_idx, 0, 2)];
                const char *out_lbl = (f.extent.height >= 2000) ? "4K" : (f.extent.height >= 1400 ? "1440P" : "1080P");
                const char *up_lbl  = (upscale_idx == 1) ? " FSR1" : (upscale_idx == 2 ? " NIS" : "");
                ImGui::SameLine();
                if (std::strcmp(ren_lbl, out_lbl) != 0) {
                    ImGui::TextColored(muted, "| %s > %s%s", ren_lbl, out_lbl, up_lbl);
                } else {
                    ImGui::TextColored(muted, "| %s%s", ren_lbl, up_lbl);
                }
                if (backlog > 0) {
                    ImGui::SameLine();
                    ImGui::TextColored(gold, "| SHADERS %d", backlog);
                }
            }
        }
        ImGui::End();
    }

    void draw_ps5_menu(const FrameInfo &f) {
        const float w = static_cast<float>(f.extent.width);
        const float h = static_cast<float>(f.extent.height);
        ImGui::SetNextWindowPos(ImVec2(w * 0.5f, h * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(620.0f * ui_scale, 0.0f), ImGuiCond_Always);
        constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove;

        if (ImGui::Begin("Fire Emblem: Fortune's Weave  -  PS5 Menu", nullptr, kFlags)) {
            const ImVec4 gold(0.788f, 0.714f, 0.518f, 1.0f);
            const ImVec4 muted(0.557f, 0.639f, 0.678f, 1.0f);

            ImGui::TextColored(muted, "PS5 Port  |  github.com/Cloudiny");
            ImGui::Spacing();

            ImGui::TextColored(gold, "DISPLAY & PERFORMANCE");
            ImGui::Separator();

            static constexpr const char *kRenderDims[3] = {"1920x1080", "2560x1440", "3840x2160"};
            if (ImGui::Combo("Resolution", &res_idx, kResNames, 3)) {
                const char *dim = kRenderDims[std::clamp(res_idx, 0, 2)];
                (void)config_write("fefw", "output", dim);
                (void)config_write("fefw", "render", dim);
                status_msg = "Saved to ObeliskChamber.ini (applies on restart).";
            }
            if (ImGui::Combo("Frame Rate Target", &fps_idx, kFpsLabels, 3)) {
                if (ctx.limiter) ctx.limiter->set_target_fps(kFpsTargets[fps_idx]);
                (void)config_write("fefw", "fps60", fps_idx == 1 ? "true" : "false");
                (void)config_write("fefw", "fps120", fps_idx == 2 ? "true" : "false");
                status_msg = "Frame rate target updated & saved.";
            }

            static constexpr const char *kUpscaleLabels[3] = {"Off (Native)", "FSR 1 (EASU + RCAS)", "NIS (Spatial)"};
            static constexpr const char *kUpscaleKeys[3]   = {"off", "fsr1", "nis"};
            if (ImGui::Combo("Upscaling / FSR", &upscale_idx, kUpscaleLabels, 3)) {
                auto es = nxrt::extras::settings();
                es.upscale.mode = (upscale_idx == 1) ? nxrt::extras::UpscaleMode::Fsr1
                                : (upscale_idx == 2) ? nxrt::extras::UpscaleMode::Nis
                                                     : nxrt::extras::UpscaleMode::Off;
                nxrt::extras::set_settings(es);
                (void)config_write("upscale", "mode", kUpscaleKeys[std::clamp(upscale_idx, 0, 2)]);
                status_msg = "Upscaler applied live & saved.";
            }
            if (ImGui::SliderInt("FSR / NIS Sharpness", &sharp_pct, 0, 100, "%d%%")) {
                auto es = nxrt::extras::settings();
                es.upscale.sharpness = static_cast<double>(sharp_pct) / 100.0;
                nxrt::extras::set_settings(es);
                char sb[16];
                std::snprintf(sb, sizeof(sb), "%.2f", es.upscale.sharpness);
                (void)config_write("upscale", "sharpness", sb);
            }

            static constexpr const char *kLangLabels[14] = {
                "Auto (PS5 System)",
                "Espanol (Latinoamerica)",
                "Espanol (Espana)",
                "Portugues (Brasil)",
                "Portugues (Portugal)",
                "English (US)",
                "English (UK)",
                "Francais",
                "Deutsch",
                "Italiano",
                "Japanese (ja)",
                "Korean (ko)",
                "Chinese Simplified (zh-Hans)",
                "Chinese Traditional (zh-Hant)",
            };
            static constexpr const char *kLangKeys[14] = {
                "", "es-419", "es", "pt-BR", "pt", "en-US", "en-GB", "fr", "de", "it", "ja", "ko", "zh-Hans", "zh-Hant",
            };
            if (ImGui::Combo("Language (Restart)", &lang_idx, kLangLabels, 14)) {
                (void)config_write("system", "language", kLangKeys[std::clamp(lang_idx, 0, 13)]);
                status_msg = "Language saved to ObeliskChamber.ini (applies on restart).";
            }

            {
                auto *ph = nxrt::play::ui_host();
                nxrt::play::Settings ps = ph->settings();
                int pad_layout = ps.pad.label_abxy ? 0 : 1;
                static constexpr const char *kPadLayouts[2] = {
                    "PlayStation (Cross=A, Circle=B)",
                    "Switch Original (Circle=A, Cross=B)",
                };
                if (ImGui::Combo("Button Layout", &pad_layout, kPadLayouts, 2)) {
                    ps.pad.label_abxy = (pad_layout == 0);
                    ph->apply(ps);
                    status_msg = ps.pad.label_abxy
                        ? "Button layout: PlayStation (Cross=A) saved to controls.ini."
                        : "Button layout: Switch Original (Circle=A) saved to controls.ini.";
                }
            }

            ImGui::Spacing();
            ImGui::TextColored(gold, "FPS HUD");
            ImGui::Separator();

            static constexpr const char *kHudModeNames[3] = {"Off", "Compact (FPS)", "Full (FPS + ms + Res)"};
            if (ImGui::Combo("FPS HUD Mode (L3+R3)", &hud_mode, kHudModeNames, 3)) {
                if (hud_mode > 0 && hud_pos == 0) hud_pos = (last_hud_pos > 0) ? last_hud_pos : 2;
                (void)config_write("ps5", "fps_hud_mode", std::to_string(hud_mode));
            }
            if (ImGui::Combo("FPS HUD Position", &hud_pos, kHudPosNames, 6)) {
                if (hud_pos > 0) {
                    last_hud_pos = hud_pos;
                    if (hud_mode == 0) hud_mode = 2;
                }
                (void)config_write("ps5", "fps_hud_pos", std::to_string(hud_pos));
            }
            ImGui::Checkbox("Show Frame Time (ms)", &show_frametime);

            ImGui::Spacing();
            ImGui::TextColored(gold, "AUDIO");
            ImGui::Separator();

            ImGui::SliderInt("Master Volume", &audio_vol, 0, 100, "%d%%");

            ImGui::Spacing();
            ImGui::TextColored(gold, "SYSTEM");
            ImGui::Separator();

            if (ImGui::Button("Resume Game", ImVec2(-1.0f, 0.0f))) {
                visible.store(false, std::memory_order_release);
            }
            if (ImGui::Button("Exit to PS5 Home", ImVec2(-1.0f, 0.0f))) {
#ifdef __PROSPERO__
                nxrt::log_flush();
                sceSystemServiceLoadExec("exit", nullptr);
                _exit(0);
#endif
            }

            if (!status_msg.empty()) {
                ImGui::Spacing();
                ImGui::TextColored(gold, "%s", status_msg.c_str());
            }
            ImGui::Spacing();
            ImGui::TextColored(muted, "L1+R1+OPTIONS: Menu  |  L3+R3: FPS HUD  |  X: Select  |  O: Close");
        }
        ImGui::End();
    }
};

std::unique_ptr<Overlay> Overlay::create(const Context &ctx, std::string *error) {
    if (!ctx.device || !ctx.renderer) {
        if (error) *error = "Overlay::create requires device and renderer";
        return nullptr;
    }
    std::unique_ptr<Overlay> o(new Overlay());
    o->impl_ = new Impl();
    Impl &s = *o->impl_;
    s.ctx = ctx;
    s.color_format = ctx.renderer->format();
    s.hud_pos = static_cast<int>(std::clamp<int64_t>(config_get_int("ps5", "fps_hud_pos", 2), 0, 5));
    s.last_hud_pos = (s.hud_pos > 0) ? s.hud_pos : 2;
    s.hud_mode = static_cast<int>(std::clamp<int64_t>(config_get_int("ps5", "fps_hud_mode", s.hud_pos > 0 ? 2 : 0), 0, 2));
    {
        const std::string ren = config_get_str("fefw", "render", "2560x1440");
        if (ren.find("1080") != std::string::npos) s.res_idx = 0;
        else if (ren.find("2160") != std::string::npos) s.res_idx = 2;
        else s.res_idx = 1; /* 1440P default */
        if (config_get_bool("fefw", "fps120", false) || config_get_bool("fefw", "fps240", false)) s.fps_idx = 2;
        else if (config_get_bool("fefw", "fps60", true)) s.fps_idx = 1;
        else s.fps_idx = 0;
        const std::string um = config_get_str("upscale", "mode", "off");
        if (um == "fsr1" || um == "spatial") s.upscale_idx = 1;
        else if (um == "nis") s.upscale_idx = 2;
        else s.upscale_idx = 0;
        s.sharp_pct = static_cast<int>(std::clamp(config_get_double("upscale", "sharpness", 0.8), 0.0, 1.0) * 100.0 + 0.5);
        static constexpr const char *kInitLangKeys[14] = {
            "", "es-419", "es", "pt-BR", "pt", "en-US", "en-GB", "fr", "de", "it", "ja", "ko", "zh-Hans", "zh-Hant",
        };
        const std::string cur_lang = config_get_str("system", "language", "");
        s.lang_idx = 0;
        for (int li = 1; li < 14; ++li) {
            if (cur_lang == kInitLangKeys[li]) { s.lang_idx = li; break; }
        }
    }

    IMGUI_CHECKVERSION();
    s.imgui = ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    apply_fefw_theme(ImGui::GetStyle());
    io.Fonts->AddFontDefaultVector();
    ImGui::GetStyle().FontSizeBase = 18.0f;
    s.base_style = ImGui::GetStyle();
    const VkExtent2D e = ctx.renderer->extent();
    io.DisplaySize = ImVec2(static_cast<float>(e.width), static_cast<float>(e.height));

    VkPipelineRenderingCreateInfoKHR rci = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR};
    rci.colorAttachmentCount = 1;
    rci.pColorAttachmentFormats = &s.color_format;
    ImGui_ImplVulkan_InitInfo ii = {};
    ii.ApiVersion = VK_API_VERSION_1_3;
    ii.Instance = ctx.device->instance();
    ii.PhysicalDevice = ctx.device->physical();
    ii.Device = ctx.device->device();
    ii.QueueFamily = ctx.device->queue_family();
    ii.Queue = ctx.device->queue();
    ii.DescriptorPoolSize = 16;
    ii.MinImageCount = 2;
    ii.ImageCount = std::max(2u, ctx.renderer->image_count());
    ii.UseDynamicRendering = true;
    ii.PipelineInfoMain.PipelineRenderingCreateInfo = rci;
    ii.CheckVkResultFn = [](VkResult r) {
        static bool logged = false;
        if (r != VK_SUCCESS && !logged) {
            logged = true;
            NXLOG_E(kTag, "ImGui Vulkan call failed (%d)", static_cast<int>(r));
        }
    };
    if (!ImGui_ImplVulkan_Init(&ii)) {
        if (error) *error = "ImGui_ImplVulkan_Init failed";
        ImGui::DestroyContext(s.imgui);
        s.imgui = nullptr;
        return nullptr;
    }
    s.backend_ready = true;
    s.owner = o.get();
#ifdef __PROSPERO__
    fefw_ps5_install_sig_handlers();
    auto pump_fn = [](void *arg) -> void * {
        Impl *st = static_cast<Impl *>(arg);
        while (!st->kbd_pump_stop.load(std::memory_order_acquire)) {
            if (nxrt::services::swkbdui::pending(nullptr) != 0) {
                platform::GamepadRaw raw{};
                if (platform::gamepad_poll(1, &raw)) {
                    uint64_t b = 0;
                    if (raw.buttons & (1u << 0))  b |= hid::btn(hid::kBtnA);     /* Cross -> Confirm key */
                    if (raw.buttons & (1u << 1))  b |= hid::btn(hid::kBtnB);     /* Circle -> Cancel */
                    if (raw.buttons & (1u << 2))  b |= hid::btn(hid::kBtnY);     /* Square -> Backspace */
                    if (raw.buttons & (1u << 3))  b |= hid::btn(hid::kBtnX);     /* Triangle -> Shift */
                    if (raw.buttons & (1u << 6))  b |= hid::btn(hid::kBtnPlus);  /* Options -> OK */
                    if (raw.buttons & (1u << 11)) b |= hid::btn(hid::kBtnUp);
                    if (raw.buttons & (1u << 12)) b |= hid::btn(hid::kBtnDown);
                    if (raw.buttons & (1u << 13)) b |= hid::btn(hid::kBtnLeft);
                    if (raw.buttons & (1u << 14)) b |= hid::btn(hid::kBtnRight);
                    const int lx = static_cast<int>(raw.axes[0]);
                    const int ly = -static_cast<int>(raw.axes[1]);
                    if (st->owner) (void)st->owner->set_keyboard_pad(b, lx, ly);
                }
                nxrt::nvn::present_last_frame_again();
                sceKernelUsleep(16666u);
            } else {
                sceKernelUsleep(50000u);
            }
        }
        return nullptr;
    };
    if (pthread_create(&s.kbd_pump_thread, nullptr, +pump_fn, &s) == 0) {
        s.kbd_pump_started = true;
    }
#endif
    NXLOG_I(kTag, "PS5 overlay ready (FEFW slate/gold theme, 5-position FPS HUD=%s)", kHudPosNames[s.hud_pos]);
    return o;
}

Overlay::~Overlay() {
    if (!impl_) return;
    impl_->kbd_pump_stop.store(true, std::memory_order_release);
#ifdef __PROSPERO__
    if (impl_->kbd_pump_started) {
        pthread_join(impl_->kbd_pump_thread, nullptr);
        impl_->kbd_pump_started = false;
    }
#endif
    if (impl_->ctx.device) impl_->ctx.device->wait_idle();
    if (impl_->backend_ready) ImGui_ImplVulkan_Shutdown();
    if (impl_->imgui) ImGui::DestroyContext(impl_->imgui);
    delete impl_;
}

bool Overlay::handle_event(const input::Event &) { return visible(); }
void Overlay::set_visible(bool v) { if (impl_) impl_->visible.store(v, std::memory_order_release); }
bool Overlay::visible() const { return impl_ && impl_->visible.load(std::memory_order_acquire); }
void Overlay::toggle() { if (impl_) impl_->visible.store(!visible(), std::memory_order_release); }
int Overlay::toggle_scancode() const { return 0; }
int Overlay::mods_scancode() const { return 0; }
void Overlay::set_toggle_scancode(int) {}
bool Overlay::keyboard_open() const {
    if (!impl_) return false;
    return nxrt::services::swkbdui::pending(nullptr) != 0;
}
bool Overlay::blocks_game() const { return visible() || keyboard_open(); }
void Overlay::set_keyboard_abxy(bool) {}

uint64_t Overlay::set_keyboard_pad(uint64_t buttons, int lx, int ly) {
    if (!impl_) return 0;
    Impl &s = *impl_;
    std::lock_guard lk(s.mu);
    s.sync_swkbd_locked();
    if (s.kbd_id == 0) {
        s.kbd_swallow_mask &= buttons;
        return s.kbd_swallow_mask;
    }

    const bool up    = (buttons & hid::btn(hid::kBtnUp))    != 0 || ly > 16000;
    const bool down  = (buttons & hid::btn(hid::kBtnDown))  != 0 || ly < -16000;
    const bool left  = (buttons & hid::btn(hid::kBtnLeft))  != 0 || lx < -16000;
    const bool right = (buttons & hid::btn(hid::kBtnRight)) != 0 || lx > 16000;
    const int dir = up ? 1 : (down ? 2 : (left ? 3 : (right ? 4 : 0)));
    const auto now = std::chrono::steady_clock::now();
    bool move_fire = false;
    if (dir == 0) {
        s.kbd_repeat_dir = 0;
    } else if (dir != s.kbd_repeat_dir) {
        s.kbd_repeat_dir = dir;
        s.kbd_repeat_at = now + std::chrono::milliseconds(260);
        move_fire = true;
    } else if (now >= s.kbd_repeat_at) {
        s.kbd_repeat_at = now + std::chrono::milliseconds(90);
        move_fire = true;
    }
    if (move_fire) {
        if (dir == 1) s.kbd_row = (s.kbd_row + 4) % 5;
        else if (dir == 2) s.kbd_row = (s.kbd_row + 1) % 5;
        const int cols = (s.kbd_row == 4) ? 4 : 10;
        if (s.kbd_col >= cols) s.kbd_col = cols - 1;
        if (dir == 3) s.kbd_col = (s.kbd_col + cols - 1) % cols;
        else if (dir == 4) s.kbd_col = (s.kbd_col + 1) % cols;
    }

    const uint64_t fresh = buttons & ~s.kbd_prev_buttons;
    s.kbd_prev_buttons = buttons;

    auto confirm = [&]() {
        std::string out = s.kbd_text;
        if (out.empty() && s.kbd_req.min_len > 0) out = "Player";
        uint64_t id = s.kbd_id;
        s.kbd_id = 0;
        s.kbd_swallow_mask = buttons;
        nxrt::services::swkbdui::answer(id, true, out);
    };
    auto cancel = [&]() {
        uint64_t id = s.kbd_id;
        s.kbd_id = 0;
        s.kbd_swallow_mask = buttons;
        nxrt::services::swkbdui::answer(id, false, s.kbd_text);
    };

    /* Options / Plus = Confirm immediately */
    if (fresh & hid::btn(hid::kBtnPlus)) {
        confirm();
        return ~uint64_t{0};
    }
    /* Circle / B = Cancel */
    if (fresh & hid::btn(hid::kBtnB)) {
        cancel();
        return ~uint64_t{0};
    }
    /* Square / Y = Backspace */
    if (fresh & hid::btn(hid::kBtnY)) {
        utf8_pop_back(s.kbd_text);
    }
    /* Triangle / X = Toggle Shift */
    if (fresh & hid::btn(hid::kBtnX)) {
        s.kbd_upper = !s.kbd_upper;
    }
    /* Cross / A = Activate selected key */
    if (fresh & hid::btn(hid::kBtnA)) {
        if (s.kbd_row < 4) {
            static constexpr const char *kRowsUpper[4] = {
                "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM_ ."
            };
            static constexpr const char *kRowsLower[4] = {
                "1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm_ ."
            };
            const char ch = (s.kbd_upper ? kRowsUpper : kRowsLower)[s.kbd_row][std::clamp(s.kbd_col, 0, 9)];
            const size_t lim = (s.kbd_req.max_len > 0) ? static_cast<size_t>(s.kbd_req.max_len) : 32u;
            if (utf8_utf16_len(s.kbd_text) < lim) s.kbd_text.push_back(ch);
        } else {
            if (s.kbd_col == 0) s.kbd_upper = !s.kbd_upper;
            else if (s.kbd_col == 1) { utf8_pop_back(s.kbd_text); }
            else if (s.kbd_col == 2) confirm();
            else if (s.kbd_col == 3) cancel();
        }
    }
    return ~uint64_t{0};
}

bool Overlay::wants_input() const { return visible() || keyboard_open(); }
bool Overlay::wants_mouse() const { return false; }
bool Overlay::wants_keyboard() const { return visible() || keyboard_open(); }
void Overlay::add_panel(const std::string &, std::function<void()>) {}
void Overlay::set_menu(std::function<void()>) {}
void Overlay::request_hide() { set_visible(false); }
const Overlay::Context &Overlay::context() const { return impl_->ctx; }

uint64_t Overlay::set_menu_pad(uint64_t buttons, int lx, int ly, int rx, int ry) {
    if (!impl_) return 0;
    Impl &s = *impl_;
    const auto now = std::chrono::steady_clock::now();
    const uint64_t chord1 = hid::btn(hid::kBtnL) | hid::btn(hid::kBtnR) | hid::btn(hid::kBtnPlus);
    const uint64_t chord2 = hid::btn(hid::kBtnMinus) | hid::btn(hid::kBtnPlus);
    const uint64_t chord_hud = hid::btn(hid::kBtnStickL) | hid::btn(hid::kBtnStickR);
    const bool hit1 = ((buttons & chord1) == chord1) && ((s.prev_buttons & chord1) != chord1);
    const bool hit2 = ((buttons & chord2) == chord2) && ((s.prev_buttons & chord2) != chord2);
    const bool hit_hud = ((buttons & chord_hud) == chord_hud) && ((s.prev_buttons & chord_hud) != chord_hud);
    if ((hit1 || hit2) && (now - s.last_menu_toggle) >= std::chrono::milliseconds(450)) {
        s.last_menu_toggle = now;
        const bool now_vis = !s.visible.load(std::memory_order_acquire);
        s.visible.store(now_vis, std::memory_order_release);
        if (!now_vis) s.swallow_mask = buttons;
    }
    if (hit_hud && !s.visible.load(std::memory_order_acquire) &&
        (now - s.last_hud_toggle) >= std::chrono::milliseconds(450)) {
        s.last_hud_toggle = now;
        std::lock_guard lk(s.mu);
        /* Cycle Full (2) -> Compact (1) -> Off (0) -> Full (2) */
        if (s.hud_pos == 0 || s.hud_mode == 0) {
            if (s.hud_pos == 0) s.hud_pos = (s.last_hud_pos > 0) ? s.last_hud_pos : 2;
            s.hud_mode = 2;
        } else if (s.hud_mode == 2) {
            s.hud_mode = 1;
        } else {
            s.hud_mode = 0;
        }
        (void)config_write("ps5", "fps_hud_mode", std::to_string(s.hud_mode));
        s.swallow_mask |= chord_hud;
    }
    s.prev_buttons = buttons;

    if (!s.visible.load(std::memory_order_acquire)) {
        s.swallow_mask &= buttons;
        s.rstick_x = 0.0f;
        s.rstick_y = 0.0f;
        return s.swallow_mask;
    }

    std::lock_guard lk(s.mu);
    ImGui::SetCurrentContext(s.imgui);
    ImGuiIO &io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiKey_GamepadDpadUp,    (buttons & hid::btn(hid::kBtnUp))    != 0 || ly > 16000);
    io.AddKeyEvent(ImGuiKey_GamepadDpadDown,  (buttons & hid::btn(hid::kBtnDown))  != 0 || ly < -16000);
    io.AddKeyEvent(ImGuiKey_GamepadDpadLeft,  (buttons & hid::btn(hid::kBtnLeft))  != 0 || lx < -16000);
    io.AddKeyEvent(ImGuiKey_GamepadDpadRight, (buttons & hid::btn(hid::kBtnRight)) != 0 || lx > 16000);
    io.AddKeyEvent(ImGuiKey_GamepadFaceDown,  (buttons & hid::btn(hid::kBtnA))     != 0);
    io.AddKeyEvent(ImGuiKey_GamepadFaceRight, (buttons & hid::btn(hid::kBtnB))     != 0);
    io.AddKeyEvent(ImGuiKey_GamepadL1,        (buttons & hid::btn(hid::kBtnL))     != 0);
    io.AddKeyEvent(ImGuiKey_GamepadR1,        (buttons & hid::btn(hid::kBtnR))     != 0);

    if ((buttons & hid::btn(hid::kBtnB)) && !(s.swallow_mask & hid::btn(hid::kBtnB))) {
        /* Circle closes menu when not editing a combo */
        if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId)) {
            s.visible.store(false, std::memory_order_release);
            s.swallow_mask = buttons;
        }
    }
    s.rstick_x = static_cast<float>(rx) / 32767.0f;
    s.rstick_y = static_cast<float>(ry) / 32767.0f;
    return ~0ull;
}

void Overlay::menu_right_stick(float *x, float *y) const {
    if (!impl_) return;
    if (x) *x = impl_->rstick_x;
    if (y) *y = impl_->rstick_y;
}

void Overlay::apply_pending() {}
void Overlay::apply_present_pending() {}
void Overlay::apply_window_pending() {}

void Overlay::set_counter(const CounterConfig &c) {
    if (!impl_) return;
    /* Ignore upstream PC default show=false; PS5 HUD position is owned by [ps5] fps_hud_pos and the PS5 Menu. */
    if (!c.show) return;
    std::lock_guard lk(impl_->mu);
    static constexpr int kMap[4] = {1, 3, 4, 5};
    impl_->hud_pos = kMap[std::clamp(c.corner, 0, 3)];
    impl_->show_frametime = (c.detail >= 1);
}

void Overlay::set_pointer(bool, float, float, bool) {}

void Overlay::draw(const FrameInfo &f) {
#ifdef __PROSPERO__
    fefw_ps5_frame_heartbeat();
#endif
    if (!impl_ || !impl_->backend_ready) return;
    Impl &s = *impl_;
    const auto now = std::chrono::steady_clock::now();
#ifdef __PROSPERO__
    if (s.ctx.renderer && (now - s.last_snap_poll) >= std::chrono::milliseconds(250)) {
        s.last_snap_poll = now;
        std::string snap_flag = std::string(fefw_ps5_writable_root()) + "/snap.flag";
        if (::access(snap_flag.c_str(), F_OK) == 0) {
            ::unlink(snap_flag.c_str());
            std::string snap_out = std::string(fefw_ps5_writable_root()) + "/logs/snap.png";
            s.ctx.renderer->request_screenshot(snap_out);
            NXLOG_I(kTag, "snap.flag -> requested %s", snap_out.c_str());
        }
    }
#endif
    float toast_alpha = 0.0f;
    if (!s.toast_done) {
        if (!s.toast_started) {
            s.toast_started = true;
            s.toast_t0 = now;
        }
        const double elapsed = std::chrono::duration<double>(now - s.toast_t0).count();
        if (elapsed < 3.5) {
            toast_alpha = 1.0f;
        } else if (elapsed < 4.5) {
            toast_alpha = static_cast<float>(4.5 - elapsed);
        } else {
            s.toast_done = true;
            toast_alpha = 0.0f;
        }
    }
    const bool show_menu = s.visible.load(std::memory_order_acquire);
    const bool show_hud = (s.hud_pos > 0 && s.hud_mode > 0);
    const bool show_toast = (toast_alpha > 0.005f);
    const bool show_kbd = (nxrt::services::swkbdui::pending(nullptr) != 0);
    if (!show_menu && !show_hud && !show_toast && !show_kbd) return;

    std::lock_guard lk(s.mu);
    s.sync_swkbd_locked();
    const double dt = std::chrono::duration<double>(now - s.last_frame).count();
    s.last_frame = now;
    if (dt > 1e-5 && dt < 2.0) {
        const double inst_ms = dt * 1000.0;
        const double inst_fps = 1.0 / dt;
        s.ms_ema = (s.ms_ema <= 0.0) ? inst_ms : (s.ms_ema * 0.90 + inst_ms * 0.10);
        s.fps_ema = (s.fps_ema <= 0.0) ? inst_fps : (s.fps_ema * 0.90 + inst_fps * 0.10);
    }

    ImGui::SetCurrentContext(s.imgui);
    ImGuiIO &io = ImGui::GetIO();
    io.DeltaTime = static_cast<float>(std::clamp(dt, 1.0 / 1000.0, 0.25));
    io.DisplaySize = ImVec2(static_cast<float>(f.extent.width), static_cast<float>(f.extent.height));
    s.update_scale(f.extent);

    ImGui_ImplVulkan_NewFrame();
    ImGui::NewFrame();
    if (show_hud) s.draw_fps_hud(f);
    if (show_toast) s.draw_boot_toast(f, toast_alpha);
    if (s.kbd_id != 0) s.draw_swkbd(f);
    if (show_menu) s.draw_ps5_menu(f);
    ImGui::Render();

    ImDrawData *dd = ImGui::GetDrawData();
    if (!dd || dd->TotalVtxCount == 0) return;

    VkRenderingAttachmentInfo att = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    att.imageView = f.view;
    att.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

    VkRenderingInfo ri = {VK_STRUCTURE_TYPE_RENDERING_INFO};
    ri.renderArea = {{0, 0}, f.extent};
    ri.layerCount = 1;
    ri.colorAttachmentCount = 1;
    ri.pColorAttachments = &att;

    vkCmdBeginRendering(f.cmd, &ri);
    ImGui_ImplVulkan_RenderDrawData(dd, f.cmd);
    vkCmdEndRendering(f.cmd);
    const uint64_t n = s.drawn.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n == 1 || (n % 60) == 0) {
        NXLOG_I(kTag, "LIVE FRAME #%llu (%.1f FPS, %.1f ms, %ux%u, hud=%s)",
                static_cast<unsigned long long>(n), s.fps_ema, s.ms_ema,
                f.extent.width, f.extent.height, kHudPosNames[std::clamp(s.hud_pos, 0, 5)]);
        nxrt::log_flush();
    }
}

void Overlay::install_on_renderer() {
    if (!impl_ || !impl_->ctx.renderer) return;
    impl_->ctx.renderer->set_overlay_hook([this](const FrameInfo &f) { this->draw(f); });
}

uint64_t Overlay::frames_drawn() const { return impl_ ? impl_->drawn.load(std::memory_order_relaxed) : 0; }

}  // namespace nxrt::gfx
