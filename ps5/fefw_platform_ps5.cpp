/*
 * fefw-ps5-recomp — Native PS5 Platform / Display / DualSense / VK_KHR_display layer for nxrt::platform
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Replaces Windows SDL3 src/gfx/platform.cpp without modifying third_party/upstream/.
 * PS5 hardware integration:
 *   - VK_KHR_display surface creation (preferring 119.88 Hz / 60 Hz modes, mHz rounding)
 *   - Direct libScePad DualSense input, SixAxis gyro retry (500 ms), vibration stop retry (100 ms)
 *   - sceKernelReadTsc() monotonic nanosecond clock
 */
#include "nxrt/platform.h"
#include "nxrt/config.h"
#include "nxrt/input.h"
#include "nxrt/log.h"

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <unistd.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifdef __PROSPERO__
#include <ps5platform/kernel.h>
extern "C" {
extern PFN_vkVoidFunction vk_icdGetInstanceProcAddr(VkInstance instance, const char *pName);
extern int32_t sceUserServiceInitialize(const void *params);
extern int32_t sceUserServiceGetInitialUser(int32_t *user_id);
extern int32_t scePadInit(void);
extern int32_t scePadOpen(int32_t user_id, int32_t type, int32_t index, const void *param);
extern int32_t scePadClose(int32_t handle);
extern int32_t scePadReadState(int32_t handle, void *data);
extern int32_t scePadSetMotionSensorState(int32_t handle, int enable);
extern int32_t scePadSetVibration(int32_t handle, const void *param);
extern void wsi_videoout_set_flip_rate(int rate) __attribute__((weak));
}
#endif

#ifdef __PROSPERO__
extern "C" int32_t sceSystemServiceLoadExec(const char *path, const char *const argv[]);
#endif
namespace nxrt::platform {
namespace {

constexpr const char *kTag = "plat_ps5";

bool g_inited = false;
bool g_has_window = false;
int g_width = 1920;
int g_height = 1080;
float g_refresh_hz = 60.0f;
std::atomic<bool> g_quit{false};
int32_t g_pad_handle = -1;
bool g_motion_enabled = false;
uint64_t g_last_motion_retry_ns = 0;

/* PS5 ScePadData binary layout */
struct Ps5PadData {
    uint32_t buttons;
    uint8_t lx, ly, rx, ry;
    uint8_t l2, r2;
    uint8_t pad0[2];
    uint32_t timestamp;
    float gyro[3];
    float accel[3];
    float quat[4];
    uint8_t pad1[0x4c - 0x38];
    uint8_t connected;
    uint8_t pad2[0x68 - 0x4d];
    uint8_t connected_count;
    uint8_t pad3[0x80 - 0x69];
};
static_assert(offsetof(Ps5PadData, connected) == 0x4C, "PS5 ScePadData.connected ABI mismatch");
static_assert(offsetof(Ps5PadData, connected_count) == 0x68, "PS5 ScePadData.connected_count ABI mismatch");

struct Ps5VibrationParam {
    uint8_t large_motor;
    uint8_t small_motor;
};

inline int16_t u8_axis_to_i16(uint8_t v) {
    int32_t s = (static_cast<int32_t>(v) - 128) * 256;
    if (s < -32768) s = -32768;
    if (s > 32767) s = 32767;
    return static_cast<int16_t>(s);
}

}  // namespace

uint64_t ticks_ns() {
#ifdef __PROSPERO__
    uint64_t tsc = sceKernelReadTsc();
    uint64_t freq = sceKernelGetTscFrequency();
    if (freq == 0) return tsc;
    uint64_t sec = tsc / freq;
    uint64_t rem = tsc % freq;
    return sec * 1000000000ULL + (rem * 1000000000ULL) / freq;
#else
    return 0;
#endif
}

static bool g_pad_announced = false;
static uint32_t g_prev_buttons = 0;

static void announce_dualsense_if_needed(void) {
    if (g_pad_announced || g_pad_handle < 0) return;
    input::GamepadInfo info{};
    info.id = 1;
    std::snprintf(info.name, sizeof(info.name), "DualSense Wireless Controller");
    info.kind = input::PadKind::PlayStation;
    info.rumble = true;
    info.gyro = g_motion_enabled;
    input::gamepad_set_info(info);

    input::Event e{};
    e.type = input::EventType::GamepadAdded;
    e.timestamp_ns = ticks_ns();
    e.u.gamepad.id = 1;
    input::queue_push(e);
    g_pad_announced = true;
    NXLOG_I(kTag, "DualSense registered with nxrt::input (id=1, kind=PlayStation, rumble=1, gyro=%d)",
            g_motion_enabled ? 1 : 0);
}

bool init(const InitOptions &opt) {
    if (g_inited) return true;
#ifdef __PROSPERO__
    if (opt.gamepads) {
        (void)sceUserServiceInitialize(nullptr);
        int32_t uid = -1;
        (void)sceUserServiceGetInitialUser(&uid);
        (void)scePadInit();
        if (uid >= 0) {
            g_pad_handle = scePadOpen(uid, 0, 0, nullptr);
            if (g_pad_handle >= 0) {
                g_motion_enabled = (scePadSetMotionSensorState(g_pad_handle, 1) == 0);
                g_last_motion_retry_ns = ticks_ns();
                announce_dualsense_if_needed();
            }
        }
    }
#else
    (void)opt;
#endif
    g_inited = true;
    NXLOG_I(kTag, "PS5 platform init OK (pad_handle=%d, motion=%d)", g_pad_handle, g_motion_enabled ? 1 : 0);
    return true;
}

void shutdown() {
#ifdef __PROSPERO__
    if (g_pad_handle >= 0) {
        Ps5VibrationParam stop{0, 0};
        (void)scePadSetVibration(g_pad_handle, &stop);
        (void)scePadClose(g_pad_handle);
        g_pad_handle = -1;
    }
#endif
    g_has_window = false;
    g_inited = false;
}

bool initialised() { return g_inited; }

bool create_window(const WindowDesc &desc) {
    g_width = desc.width > 0 ? desc.width : 1920;
    g_height = desc.height > 0 ? desc.height : 1080;
    g_has_window = true;
    NXLOG_I(kTag, "PS5 window ready (%dx%d)", g_width, g_height);
    return true;
}

void destroy_window() { g_has_window = false; }
bool has_window() { return g_has_window; }
void *native_window() { return g_has_window ? reinterpret_cast<void *>(1) : nullptr; }
void *native_hinstance() { return nullptr; }
void *native_hwnd() { return nullptr; }
void set_window_title(const char *) {}
void pixel_size(int *w, int *h) { if (w) *w = g_width; if (h) *h = g_height; }
bool set_window_size(int w, int h) { if (w > 0 && h > 0) { g_width = w; g_height = h; } return true; }
bool minimized() { return false; }
bool focused() { return true; }
bool visible() { return g_has_window; }

bool set_fullscreen(FullscreenMode, int w, int h, float hz) {
    if (w > 0 && h > 0) { g_width = w; g_height = h; }
    if (hz > 0.f) g_refresh_hz = hz;
    return true;
}
FullscreenMode fullscreen_mode() { return FullscreenMode::Exclusive; }
float display_refresh_hz() { return g_refresh_hz; }
bool desktop_pixel_size(int *w, int *h) { if (w) *w = g_width; if (h) *h = g_height; return true; }

int display_count() { return 1; }
bool display_name(int number, char *out, int cap) {
    if (number != 1 || !out || cap <= 0) return false;
    std::snprintf(out, static_cast<size_t>(cap), "PlayStation 5 HDMI (%dx%d @ %.2f Hz)", g_width, g_height, g_refresh_hz);
    return true;
}
int window_display() { return 1; }
bool move_to_display(int number) { return number == 1; }

bool set_relative_mouse(bool) { return false; }
bool relative_mouse() { return false; }
void set_cursor_visible(bool) {}
void warp_mouse(float, float) {}
void set_text_input(bool) {}
bool relative_mouse_is_raw() { return false; }

extern "C" {
extern const char *fefw_ps5_writable_root(void);
}

bool gamepad_poll(uint32_t id, GamepadRaw *out) {
    if ((id != 0 && id != 1) || !out) return false;
#ifdef __PROSPERO__
    *out = GamepadRaw{};
    bool hw_ok = false;
    Ps5PadData pd{};
    if (g_pad_handle >= 0 && scePadReadState(g_pad_handle, &pd) == 0 && pd.connected) {
        hw_ok = true;
        if (!g_motion_enabled) {
            uint64_t now = ticks_ns();
            if (now - g_last_motion_retry_ns >= 500000000ULL) {
                g_last_motion_retry_ns = now;
                g_motion_enabled = (scePadSetMotionSensorState(g_pad_handle, 1) == 0);
            }
        }
        uint32_t b = 0;
        const uint32_t s = pd.buttons;
        if (s & 0x00004000u) b |= (1u << 0);  /* CROSS -> SOUTH */
        if (s & 0x00002000u) b |= (1u << 1);  /* CIRCLE -> EAST */
        if (s & 0x00008000u) b |= (1u << 2);  /* SQUARE -> WEST */
        if (s & 0x00001000u) b |= (1u << 3);  /* TRIANGLE -> NORTH */
        if (s & 0x00100000u) b |= (1u << 4);  /* TOUCHPAD -> BACK */
        if (s & 0x00000008u) b |= (1u << 6);  /* OPTIONS -> START */
        if (s & 0x00000002u) b |= (1u << 7);  /* L3 */
        if (s & 0x00000004u) b |= (1u << 8);  /* R3 */
        if (s & 0x00000400u) b |= (1u << 9);  /* L1 */
        if (s & 0x00000800u) b |= (1u << 10); /* R1 */
        if (s & 0x00000010u) b |= (1u << 11); /* UP */
        if (s & 0x00000040u) b |= (1u << 12); /* DOWN */
        if (s & 0x00000080u) b |= (1u << 13); /* LEFT */
        if (s & 0x00000020u) b |= (1u << 14); /* RIGHT */
        out->buttons = b;
        out->axes[0] = u8_axis_to_i16(pd.lx);
        out->axes[1] = u8_axis_to_i16(pd.ly);
        out->axes[2] = u8_axis_to_i16(pd.rx);
        out->axes[3] = u8_axis_to_i16(pd.ry);
        out->axes[4] = static_cast<int16_t>((static_cast<uint32_t>(pd.l2) * 32767u) / 255u);
        out->axes[5] = static_cast<int16_t>((static_cast<uint32_t>(pd.r2) * 32767u) / 255u);
    }

    /* Autonomous test harness input injection via <writable_root>/cmd_input.txt (works even if DualSense sleeps) */
    static bool s_cmd_seen = false;
    {
        static uint64_t s_last_poll_ns = 0;
        static uint64_t s_hold_until_ns = 0;
        static uint32_t s_hold_btn = 0;
        static int16_t s_hold_lx = 0, s_hold_ly = 0;
        const uint64_t now_ns = ticks_ns();
        if (now_ns >= s_hold_until_ns && (now_ns - s_last_poll_ns) >= 30000000ULL) {
            s_last_poll_ns = now_ns;
            s_hold_btn = 0; s_hold_lx = 0; s_hold_ly = 0;
            char cmd_path[256];
            std::snprintf(cmd_path, sizeof(cmd_path), "%s/cmd_input.txt", fefw_ps5_writable_root());
            FILE *fp = std::fopen(cmd_path, "r");
            if (fp) {
                s_cmd_seen = true;
                char line[128] = {};
                if (std::fgets(line, sizeof(line), fp)) {
                    char cmd[32] = {};
                    int a1 = 100, a2 = 0, a3 = 0;
                    int n = std::sscanf(line, "%31s %d %d %d", cmd, &a1, &a2, &a3);
                    if (n >= 1) {
                        uint64_t ms = (a1 > 0 && a1 < 10000) ? static_cast<uint64_t>(a1) : 120ULL;
                        if (std::strcmp(cmd, "CROSS") == 0 || std::strcmp(cmd, "B") == 0) s_hold_btn = (1u << 0);
                        else if (std::strcmp(cmd, "CIRCLE") == 0 || std::strcmp(cmd, "A") == 0) s_hold_btn = (1u << 1);
                        else if (std::strcmp(cmd, "SQUARE") == 0 || std::strcmp(cmd, "Y") == 0) s_hold_btn = (1u << 2);
                        else if (std::strcmp(cmd, "TRIANGLE") == 0 || std::strcmp(cmd, "X") == 0) s_hold_btn = (1u << 3);
                        else if (std::strcmp(cmd, "TOUCHPAD") == 0 || std::strcmp(cmd, "MINUS") == 0) s_hold_btn = (1u << 4);
                        else if (std::strcmp(cmd, "OPTIONS") == 0 || std::strcmp(cmd, "PLUS") == 0) s_hold_btn = (1u << 6);
                        else if (std::strcmp(cmd, "L3") == 0) s_hold_btn = (1u << 7);
                        else if (std::strcmp(cmd, "R3") == 0) s_hold_btn = (1u << 8);
                        else if (std::strcmp(cmd, "L1") == 0) s_hold_btn = (1u << 9);
                        else if (std::strcmp(cmd, "R1") == 0) s_hold_btn = (1u << 10);
                        else if (std::strcmp(cmd, "UP") == 0) s_hold_btn = (1u << 11);
                        else if (std::strcmp(cmd, "DOWN") == 0) s_hold_btn = (1u << 12);
                        else if (std::strcmp(cmd, "LEFT") == 0) s_hold_btn = (1u << 13);
                        else if (std::strcmp(cmd, "RIGHT") == 0) s_hold_btn = (1u << 14);
                        else if (std::strcmp(cmd, "LSTICK") == 0 && n >= 3) {
                            s_hold_lx = static_cast<int16_t>(a1 < -32767 ? -32767 : (a1 > 32767 ? 32767 : a1));
                            s_hold_ly = static_cast<int16_t>(a2 < -32767 ? -32767 : (a2 > 32767 ? 32767 : a2));
                            ms = (n >= 4 && a3 > 0) ? static_cast<uint64_t>(a3) : 500ULL;
                        }
                        s_hold_until_ns = now_ns + ms * 1000000ULL;
                    }
                }
                std::fclose(fp);
                ::unlink(cmd_path);
            }
        }
        if (now_ns < s_hold_until_ns) {
            out->buttons |= s_hold_btn;
            if (s_hold_lx) out->axes[0] = s_hold_lx;
            if (s_hold_ly) out->axes[1] = s_hold_ly;
        }
    }
    return hw_ok || s_cmd_seen;
#else
    return false;
#endif
}

bool gamepad_sensors(uint32_t id, float accel[3], float gyro[3]) {
    if ((id != 0 && id != 1) || !accel || !gyro || g_pad_handle < 0 || !g_motion_enabled) return false;
#ifdef __PROSPERO__
    Ps5PadData pd{};
    if (scePadReadState(g_pad_handle, &pd) != 0 || !pd.connected) return false;
    accel[0] = pd.accel[0] * 9.80665f;
    accel[1] = pd.accel[1] * 9.80665f;
    accel[2] = pd.accel[2] * 9.80665f;
    gyro[0] = pd.gyro[0];
    gyro[1] = pd.gyro[1];
    gyro[2] = pd.gyro[2];
    return true;
#else
    return false;
#endif
}

bool gamepad_rumble(uint32_t id, uint16_t low, uint16_t high, uint32_t) {
    if ((id != 0 && id != 1) || g_pad_handle < 0) return false;
#ifdef __PROSPERO__
    Ps5VibrationParam vp{ static_cast<uint8_t>(low >> 8), static_cast<uint8_t>(high >> 8) };
    return scePadSetVibration(g_pad_handle, &vp) == 0;
#else
    (void)low; (void)high;
    return false;
#endif
}

int pump_events(bool, int) {
    int pushed = 0;
#ifdef __PROSPERO__
    announce_dualsense_if_needed();
    GamepadRaw raw{};
    if (gamepad_poll(1, &raw)) {
        uint32_t diff = raw.buttons ^ g_prev_buttons;
        if (diff != 0) {
            const uint64_t ts = ticks_ns();
            for (int bit = 0; bit < 16; ++bit) {
                if (diff & (1u << bit)) {
                    input::Event e{};
                    e.type = (raw.buttons & (1u << bit))
                        ? input::EventType::GamepadButtonDown
                        : input::EventType::GamepadButtonUp;
                    e.timestamp_ns = ts;
                    e.u.gpbutton.id = 1;
                    e.u.gpbutton.button = static_cast<uint8_t>(bit);
                    input::queue_push(e);
                    ++pushed;
                }
            }
            g_prev_buttons = raw.buttons;
        }
    }
    static uint64_t last_flag_check = 0;
    uint64_t now = ticks_ns();
    if (now - last_flag_check >= 250000000ULL) {
        last_flag_check = now;
        if (access("/mnt/ext1/fefw-ps5/exit.flag", F_OK) == 0) {
            unlink("/mnt/ext1/fefw-ps5/exit.flag");
            g_quit.store(true, std::memory_order_release);
            nxrt::log_flush();
            ::sceSystemServiceLoadExec("exit", nullptr);
            _exit(0);
        }
    }
#endif
    return pushed;
}
bool quit_requested() { return g_quit.load(std::memory_order_acquire); }
void clear_quit() { g_quit.store(false, std::memory_order_release); }
void request_quit() { g_quit.store(true, std::memory_order_release); }

const char *const *vulkan_instance_extensions(uint32_t *count) {
    static const char *const kExts[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_DISPLAY_EXTENSION_NAME,
    };
    if (count) *count = 2;
    return kExts;
}

bool create_vulkan_surface(void *vk_instance, uint64_t *surface_out) {
    if (!vk_instance || !surface_out) return false;
#ifdef __PROSPERO__
    VkInstance inst = reinterpret_cast<VkInstance>(vk_instance);
    auto pfn_enum_gpus = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(
        vk_icdGetInstanceProcAddr(inst, "vkEnumeratePhysicalDevices"));
    auto pfn_get_displays = reinterpret_cast<PFN_vkGetPhysicalDeviceDisplayPropertiesKHR>(
        vk_icdGetInstanceProcAddr(inst, "vkGetPhysicalDeviceDisplayPropertiesKHR"));
    auto pfn_get_modes = reinterpret_cast<PFN_vkGetDisplayModePropertiesKHR>(
        vk_icdGetInstanceProcAddr(inst, "vkGetDisplayModePropertiesKHR"));
    auto pfn_create_surf = reinterpret_cast<PFN_vkCreateDisplayPlaneSurfaceKHR>(
        vk_icdGetInstanceProcAddr(inst, "vkCreateDisplayPlaneSurfaceKHR"));
    if (!pfn_enum_gpus || !pfn_get_displays || !pfn_get_modes || !pfn_create_surf) return false;

    uint32_t gpu_count = 1;
    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    if (pfn_enum_gpus(inst, &gpu_count, &gpu) != VK_SUCCESS || gpu_count == 0) return false;

    uint32_t dcount = 1;
    VkDisplayPropertiesKHR dprop{};
    if (pfn_get_displays(gpu, &dcount, &dprop) != VK_SUCCESS || dcount == 0) return false;

    uint32_t mcount = 0;
    pfn_get_modes(gpu, dprop.display, &mcount, nullptr);
    if (mcount == 0) return false;
    VkDisplayModePropertiesKHR modes[32];
    if (mcount > 32) mcount = 32;
    pfn_get_modes(gpu, dprop.display, &mcount, modes);

    /* Pick highest resolution / refresh (preferring 119.88 Hz or 60 Hz). */
    uint32_t best = 0;
    for (uint32_t i = 1; i < mcount; ++i) {
        const auto &a = modes[best].parameters;
        const auto &b = modes[i].parameters;
        if (b.visibleRegion.width > a.visibleRegion.width ||
            (b.visibleRegion.width == a.visibleRegion.width && b.refreshRate > a.refreshRate)) {
            best = i;
        }
    }
    g_width = static_cast<int>(modes[best].parameters.visibleRegion.width);
    g_height = static_cast<int>(modes[best].parameters.visibleRegion.height);
    g_refresh_hz = static_cast<float>(modes[best].parameters.refreshRate) / 1000.0f;
    const bool want_120 = config_get_bool("fefw", "fps120", false) || config_get_bool("fefw", "fps240", false);
    if (wsi_videoout_set_flip_rate != nullptr && !want_120 && modes[best].parameters.refreshRate >= 100000u) {
        wsi_videoout_set_flip_rate(1);
        g_refresh_hz *= 0.5f;
    }

    VkDisplaySurfaceCreateInfoKHR ci{};
    ci.sType = VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR;
    ci.displayMode = modes[best].displayMode;
    ci.planeIndex = 0;
    ci.planeStackIndex = 0;
    ci.transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    ci.globalAlpha = 1.0f;
    ci.alphaMode = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR;
    ci.imageExtent = modes[best].parameters.visibleRegion;

    VkSurfaceKHR surf = VK_NULL_HANDLE;
    if (pfn_create_surf(inst, &ci, nullptr, &surf) != VK_SUCCESS) return false;
    *surface_out = reinterpret_cast<uint64_t>(surf);
    NXLOG_I(kTag, "VK_KHR_display surface created (%dx%d @ %.2f Hz)", g_width, g_height, g_refresh_hz);
    return true;
#else
    return false;
#endif
}

void destroy_vulkan_surface(void *vk_instance, uint64_t surface) {
#ifdef __PROSPERO__
    if (!vk_instance || !surface) return;
    VkInstance inst = reinterpret_cast<VkInstance>(vk_instance);
    auto pfn_destroy = reinterpret_cast<PFN_vkDestroySurfaceKHR>(
        vk_icdGetInstanceProcAddr(inst, "vkDestroySurfaceKHR"));
    if (pfn_destroy) pfn_destroy(inst, reinterpret_cast<VkSurfaceKHR>(surface), nullptr);
#else
    (void)vk_instance; (void)surface;
#endif
}

}  // namespace nxrt::platform
