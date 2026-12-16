/*
 * fefw-ps5-recomp — PS5 Stubs & Native Replacements for Excluded PC-Only / Win32-Diag TUs
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "nxrt/cpu_info.h"
#include "nxrt/diag.h"
#include "nxrt/gpu_capture.h"
#include "nxrt/haptic.h"
#include "nxrt/mod_api.h"
#include "nxrt/log.h"
#include <pthread.h>
#include "nxrt/mod_interfaces.h"
#include "nxrt/mod_panels.h"
#include "nxrt/platform.h"
#include "nxrt/services.h"
#include "nxrt/services_api.h"
#include "nxrt/symbols.h"
#include "nxrt/tt.h"
#include "extras/framegen.h"
#include "extras/framegen_ffx.h"
#include "extras/temporal.h"
#include "extras/win_display.h"
#include "play/play_selftest.h"

#include <exception>
#include <volk.h>
#include <SDL3/SDL.h>
#include <zstd.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sched.h>
#include <string>
#include <vector>

#ifdef __PROSPERO__
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>
#include "nxrt/memory.h"
extern "C" {
extern int32_t sceKernelUsleep(uint32_t microseconds);
extern int32_t sceSystemServiceHideSplashScreen(void);
extern int32_t sceSystemServiceLoadExec(const char *path, const char *const argv[]);
extern int32_t sceKernelDebugOutText(int32_t channel, const char *text);
}

static std::atomic<std::string (*)()> g_ps5_gpu_ckpt_fn{nullptr};
static std::atomic<uint64_t> g_ps5_last_frame_ns{0};
static std::atomic<bool> g_ps5_ckpt_dumped{false};

extern "C" void fefw_ps5_frame_heartbeat(void) {
    g_ps5_last_frame_ns.store(nxrt::platform::ticks_ns(), std::memory_order_relaxed);
    g_ps5_ckpt_dumped.store(false, std::memory_order_relaxed);
}

extern "C" void __real__ZN4nxrt3gfx21set_device_lost_extraEPFNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEvE(
    std::string (*fn)());
extern "C" void __wrap__ZN4nxrt3gfx21set_device_lost_extraEPFNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEvE(
    std::string (*fn)()) {
    g_ps5_gpu_ckpt_fn.store(fn, std::memory_order_release);
    __real__ZN4nxrt3gfx21set_device_lost_extraEPFNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEvE(fn);
}

static void *fefw_ps5_exit_watcher(void *) {
    for (;;) {
        sceKernelUsleep(250000);
        const uint64_t last_ns = g_ps5_last_frame_ns.load(std::memory_order_relaxed);
        if (last_ns != 0 && !g_ps5_ckpt_dumped.load(std::memory_order_relaxed)) {
            const uint64_t now_ns = nxrt::platform::ticks_ns();
            if (now_ns > last_ns && (now_ns - last_ns) > 6000000000ULL) {
                auto fn = g_ps5_gpu_ckpt_fn.load(std::memory_order_acquire);
                if (fn) {
                    g_ps5_ckpt_dumped.store(true, std::memory_order_relaxed);
                    std::string rep = fn();
                    int fd = open("/mnt/ext1/fefw-ps5/logs/ps5_gpu_hang.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
                    if (fd >= 0) {
                        (void)write(fd, rep.data(), rep.size());
                        close(fd);
                    }
                    NXLOG_E("ps5_gpu", "GPU HANG CHECKPOINT REPORT:\n%s", rep.c_str());
                    nxrt::log_flush();
                }
            }
        }
        if (access("/mnt/ext1/fefw-ps5/exit.flag", F_OK) == 0) {
            unlink("/mnt/ext1/fefw-ps5/exit.flag");
            nxrt::log_flush();
            sceSystemServiceLoadExec("exit", nullptr);
            _exit(0);
        }
    }
    return nullptr;
}

static uint8_t g_ps5_sigaltstack_buf[65536] __attribute__((aligned(16)));
static int g_ps5_crash_fd = -1;

static void fefw_ps5_sig_handler(int sig, siginfo_t *si, void *uctx) {
    uint64_t addr = si ? static_cast<uint64_t>(reinterpret_cast<uintptr_t>(si->si_addr)) : 0;
    /* First try lazy heap demand-commit if fault is in guest heap */
    if ((sig == SIGSEGV || sig == SIGBUS) && addr && nxrt::mem::heap_lazy_fault(addr)) {
        return;
    }
    int fd = g_ps5_crash_fd;
    if (fd < 0) fd = open("/mnt/ext1/fefw-ps5/logs/ps5_crash.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        (void)write(fd, "[fefw-ps5] SIG_ENTER\n", 21);
    }
    uint64_t rip = 0, rsp = 0, rbp = 0, trapno = 0, err = 0;
    int si_code = si ? si->si_code : 0;
    if (uctx) {
        ucontext_t *uc = reinterpret_cast<ucontext_t *>(uctx);
        rip = static_cast<uint64_t>(uc->uc_mcontext.mc_rip);
        rsp = static_cast<uint64_t>(uc->uc_mcontext.mc_rsp);
        rbp = static_cast<uint64_t>(uc->uc_mcontext.mc_rbp);
        trapno = static_cast<uint64_t>(uc->uc_mcontext.mc_trapno);
        err = static_cast<uint64_t>(uc->uc_mcontext.mc_err);
    }
    char msg[1024];
    int n = std::snprintf(
        msg, sizeof(msg),
        "\n[fefw-ps5] FATAL SIGNAL %d (si_code=%d trap=%llu err=0x%llx) addr=0x%llx rip=0x%llx (pie_off=0x%llx) rsp=0x%llx rbp=0x%llx\n",
        sig, si_code,
        static_cast<unsigned long long>(trapno),
        static_cast<unsigned long long>(err),
        static_cast<unsigned long long>(addr),
        static_cast<unsigned long long>(rip),
        static_cast<unsigned long long>(rip >= 0x400000ULL ? (rip - 0x400000ULL) : rip),
        static_cast<unsigned long long>(rsp),
        static_cast<unsigned long long>(rbp)
    );
    if (fd >= 0) {
        if (n > 0) (void)write(fd, msg, static_cast<size_t>(n));
        if (rip >= 0x400000ULL && rip < 0x8000000000ULL) {
            const uint8_t *code = reinterpret_cast<const uint8_t *>(static_cast<uintptr_t>(rip));
            char cbuf[128];
            int cn = std::snprintf(cbuf, sizeof(cbuf),
                "  bytes@rip: %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\n",
                code[0], code[1], code[2], code[3], code[4], code[5], code[6], code[7],
                code[8], code[9], code[10], code[11], code[12], code[13], code[14], code[15]);
            if (cn > 0) (void)write(fd, cbuf, static_cast<size_t>(cn));
        }
        if (rsp >= 0x10000ULL) {
            const uint64_t *sp = reinterpret_cast<const uint64_t *>(static_cast<uintptr_t>(rsp));
            char sbuf[512];
            int sn = 0;
            for (int i = 0; i < 8 && static_cast<size_t>(sn) + 64 < sizeof(sbuf); ++i) {
                uint64_t v = sp[i];
                uint64_t po = v >= 0x400000ULL ? (v - 0x400000ULL) : v;
                sn += std::snprintf(sbuf + sn, sizeof(sbuf) - static_cast<size_t>(sn),
                                    "  [rsp+%02d] = 0x%llx (pie_off=0x%llx)\n",
                                    i * 8, static_cast<unsigned long long>(v),
                                    static_cast<unsigned long long>(po));
            }
            if (sn > 0) (void)write(fd, sbuf, static_cast<size_t>(sn));
        }
        close(fd);
    }
    (void)sceKernelDebugOutText(0, msg);
    _exit(128 + sig);
}

static bool fefw_ps5_file_exists(const char *path) {
    struct stat st {};
    return path && stat(path, &st) == 0;
}

static bool fefw_ps5_app0_bundle_mode = false;
static const char *fefw_ps5_resolve_data_root(void);

extern "C" void fefw_ps5_install_sig_handlers(void) {
    stack_t ss{};
    ss.ss_sp = g_ps5_sigaltstack_buf;
    ss.ss_size = sizeof(g_ps5_sigaltstack_buf);
    ss.ss_flags = 0;
    int r_alt = sigaltstack(&ss, nullptr);
    struct sigaction sa{};
    sa.sa_sigaction = fefw_ps5_sig_handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    int r_segv = sigaction(SIGSEGV, &sa, nullptr);
    int r_bus  = sigaction(SIGBUS, &sa, nullptr);
    int r_ill  = sigaction(SIGILL, &sa, nullptr);
    int r_abrt = sigaction(SIGABRT, &sa, nullptr);
    int r_fpe  = sigaction(SIGFPE, &sa, nullptr);
    int r_trap = sigaction(SIGTRAP, &sa, nullptr);
    int r_sys  = sigaction(SIGSYS, &sa, nullptr);
    signal(SIGPIPE, SIG_IGN);
    char sig_log[320];
    std::snprintf(sig_log, sizeof(sig_log), "%s/logs/ps5_sig.log", fefw_ps5_resolve_data_root());
    FILE *fp = std::fopen(sig_log, "a");
    if (fp) {
        std::fprintf(fp, "sigaction rc: ALT=%d SEGV=%d BUS=%d ILL=%d ABRT=%d FPE=%d TRAP=%d SYS=%d app0_mode=%d\n",
                     r_alt, r_segv, r_bus, r_ill, r_abrt, r_fpe, r_trap, r_sys, fefw_ps5_app0_bundle_mode ? 1 : 0);
        std::fclose(fp);
    }
}

static const char *fefw_ps5_resolve_data_root(void) {
    static char buf[256];
    if (buf[0]) return buf;
    const char *fallback = "/mnt/ext1/fefw-ps5";
    FILE *fp = std::fopen("/app0/fefw_data_root.txt", "r");
    if (fp) {
        if (std::fgets(buf, sizeof(buf), fp)) {
            size_t n = std::strlen(buf);
            while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' || buf[n - 1] == '/' || buf[n - 1] == ' ')) {
                buf[--n] = '\0';
            }
        }
        std::fclose(fp);
    }
    if (buf[0] != '/') {
        /* If copied manually to USB / ShadowMount / .ffpkg without fefw_data_root.txt,
           auto-detect self-contained /app0/game/fefw.nup and keep writable saves/logs in /data/fefw-ps5 (Issue #11). */
        char probe[320];
        std::snprintf(probe, sizeof(probe), "%s/game/fefw.nup", fallback);
        if (!fefw_ps5_file_exists(probe) && fefw_ps5_file_exists("/app0/game/fefw.nup")) {
            fefw_ps5_app0_bundle_mode = true;
            std::snprintf(buf, sizeof(buf), "/data/fefw-ps5");
        } else {
            std::snprintf(buf, sizeof(buf), "%s", fallback);
        }
    } else {
        char probe[320];
        std::snprintf(probe, sizeof(probe), "%s/game/fefw.nup", buf);
        if (!fefw_ps5_file_exists(probe) && fefw_ps5_file_exists("/app0/game/fefw.nup")) {
            fefw_ps5_app0_bundle_mode = true;
        }
    }
    return buf;
}

extern "C" const char *fefw_ps5_writable_root(void) {
    return fefw_ps5_resolve_data_root();
}

static void fefw_ps5_sync_app0_ini(const char *root, const char *ini_path) {
    /* Rewrite [fs] and [nvn] shader_cache paths to read-only /app0 while keeping writable saves in <root>/saves. */
    std::string src_text;
    const char *read_src = fefw_ps5_file_exists(ini_path) ? ini_path : "/app0/ObeliskChamber.ini";
    if (!fefw_ps5_file_exists(read_src)) {
        read_src = "/app0/fefw.ini";
    }
    if (FILE *fp = std::fopen(read_src, "rb")) {
        char tmp[1024];
        size_t n = 0;
        while ((n = std::fread(tmp, 1, sizeof(tmp), fp)) > 0) {
            src_text.append(tmp, n);
        }
        std::fclose(fp);
    }

    std::string out;
    bool saw_exefs = false, saw_romfs = false, saw_save = false, saw_mods = false, saw_sc = false;
    bool in_fs = false, in_nvn = false;
    size_t pos = 0;
    while (pos < src_text.size()) {
        size_t nl = src_text.find('\n', pos);
        std::string line = (nl == std::string::npos) ? src_text.substr(pos) : src_text.substr(pos, nl - pos);
        pos = (nl == std::string::npos) ? src_text.size() : nl + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();

        std::string trimmed = line;
        while (!trimmed.empty() && (trimmed.front() == ' ' || trimmed.front() == '\t')) trimmed.erase(trimmed.begin());
        if (!trimmed.empty() && trimmed.front() == '[') {
            in_fs = (trimmed.rfind("[fs]", 0) == 0);
            in_nvn = (trimmed.rfind("[nvn]", 0) == 0);
            out += line + "\n";
            continue;
        }
        if (in_fs && trimmed.rfind("exefs", 0) == 0 && trimmed.find('=') != std::string::npos) {
            out += "exefs = /app0/game/exefs\n";
            saw_exefs = true;
            continue;
        }
        if (in_fs && trimmed.rfind("romfs", 0) == 0 && trimmed.find('=') != std::string::npos) {
            out += "romfs = /app0/game/fefw.nup\n";
            saw_romfs = true;
            continue;
        }
        if (in_fs && trimmed.rfind("save_dir", 0) == 0 && trimmed.find('=') != std::string::npos) {
            out += std::string("save_dir = ") + root + "/saves\n";
            saw_save = true;
            continue;
        }
        if (in_fs && trimmed.rfind("mods", 0) == 0 && trimmed.find('=') != std::string::npos) {
            out += std::string("mods = ") + root + "/mods\n";
            saw_mods = true;
            continue;
        }
        if (in_nvn && trimmed.rfind("shader_cache", 0) == 0 && trimmed.find('=') != std::string::npos) {
            out += "shader_cache = /app0/shader_cache/spirv\n";
            saw_sc = true;
            continue;
        }
        out += line + "\n";
    }
    if (!saw_exefs || !saw_romfs || !saw_save || !saw_mods) {
        out += "\n[fs]\n";
        if (!saw_exefs) out += "exefs = /app0/game/exefs\n";
        if (!saw_romfs) out += "romfs = /app0/game/fefw.nup\n";
        if (!saw_save)  out += std::string("save_dir = ") + root + "/saves\n";
        if (!saw_mods)  out += std::string("mods = ") + root + "/mods\n";
    }
    if (!saw_sc) {
        out += "\n[nvn]\n";
        out += "shader_cache = /app0/shader_cache/spirv\n";
        out += "push_uniforms = true\n";
    }
    if (FILE *fp = std::fopen(ini_path, "wb")) {
        (void)std::fwrite(out.data(), 1, out.size(), fp);
        std::fclose(fp);
    }
}

__attribute__((constructor(101)))
static void fefw_ps5_early_boot_init(void) {
    (void)sceSystemServiceHideSplashScreen();
    const char *root = fefw_ps5_resolve_data_root();
    char logs_d[320], saves_d[320], mods_d[320], ini_p[320], log_p[320], crash_p[320], exit_p[320], early_p[320];
    std::snprintf(logs_d, sizeof(logs_d), "%s/logs", root);
    std::snprintf(saves_d, sizeof(saves_d), "%s/saves", root);
    std::snprintf(mods_d, sizeof(mods_d), "%s/mods", root);
    (void)mkdir(root, 0777);
    (void)mkdir(logs_d, 0777);
    (void)mkdir(saves_d, 0777);
    (void)mkdir(mods_d, 0777);
    std::snprintf(ini_p, sizeof(ini_p), "%s/ObeliskChamber.ini", root);
    if (fefw_ps5_app0_bundle_mode) {
        fefw_ps5_sync_app0_ini(root, ini_p);
    }
    std::snprintf(log_p, sizeof(log_p), "%s/logs/fefw_boot.log", root);
    std::snprintf(crash_p, sizeof(crash_p), "%s/logs/ps5_crash.log", root);
    std::snprintf(exit_p, sizeof(exit_p), "%s/logs/ps5_exit.log", root);
    std::snprintf(early_p, sizeof(early_p), "%s/logs/ps5_early.log", root);
    (void)chdir(root);
    setenv("APPDATA", root, 0);
    setenv("NXRT_INI", ini_p, 0);
    setenv("NXRT_LOG", log_p, 0);
    /* PS5 RADV NAVI21 stability & Switch 2 Wave32 parity (prevents NGG-cull/uninit-VRAM GPU hangs) */
    setenv("RADV_DEBUG", "nonggc,zerovram", 0);
    setenv("RADV_PERFTEST", "cswave32,pswave32,gewave32", 0);
    g_ps5_crash_fd = open(crash_p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    fefw_ps5_install_sig_handlers();
    std::set_terminate([]() {
        const char *m = "[fefw-ps5] std::terminate() called!\n";
        char cp[320];
        std::snprintf(cp, sizeof(cp), "%s/logs/ps5_crash.log", fefw_ps5_resolve_data_root());
        int fd = open(cp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) { (void)write(fd, m, std::strlen(m)); close(fd); }
        nxrt::log_flush();
        _exit(99);
    });
    std::atexit([]() {
        const char *m = "[fefw-ps5] atexit() called (normal exit)\n";
        char ep[320];
        std::snprintf(ep, sizeof(ep), "%s/logs/ps5_exit.log", fefw_ps5_resolve_data_root());
        int fd = open(ep, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) { (void)write(fd, m, std::strlen(m)); close(fd); }
        nxrt::log_flush();
    });
    pthread_t wt;
    if (pthread_create(&wt, nullptr, fefw_ps5_exit_watcher, nullptr) == 0) {
        pthread_detach(wt);
    }
    FILE *fp = std::fopen(early_p, "w");
    if (fp) {
        std::fputs("[fefw-ps5] early constructor OK (sig handlers installed), entering main()\n", fp);
        std::fflush(fp);
        std::fclose(fp);
    }
    (void)sceKernelDebugOutText(0, "[fefw-ps5] early constructor OK\n");
}
#endif

/* ---- C / PGO / Win32 / SDL3 / ZSTD-compress symbols ---- */
extern "C" {

extern FILE *__real_fopen(const char *path, const char *mode);
FILE *__wrap_fopen(const char *path, const char *mode) {
    if (!path || !std::strchr(path, '\\')) return __real_fopen(path, mode);
    char norm[2048];
    size_t i = 0;
    while (path[i] && i + 1 < sizeof(norm)) {
        norm[i] = (path[i] == '\\') ? '/' : path[i];
        ++i;
    }
    norm[i] = '\0';
    return __real_fopen(norm, mode);
}

int __llvm_profile_write_file(void) { return 0; }
int fork(void) { errno = ENOSYS; return -1; }
long pathconf(const char *path, int name) { (void)path; (void)name; return 4096; }

void Sleep(uint32_t ms) {
    if (ms == 0) { sched_yield(); return; }
#ifdef __PROSPERO__
    sceKernelUsleep(ms * 1000u);
#endif
}

int SwitchToThread(void) { sched_yield(); return 1; }

Uint64 SDLCALL SDL_GetTicksNS(void) { return nxrt::platform::ticks_ns(); }
const char * SDLCALL SDL_GetError(void) { return ""; }
void SDLCALL SDL_free(void *mem) { std::free(mem); }
char * SDLCALL SDL_GetClipboardText(void) { char *p = (char *)std::malloc(1); if (p) p[0] = '\0'; return p; }
SDL_Keycode SDLCALL SDL_GetKeyFromScancode(SDL_Scancode sc, SDL_Keymod mod, bool key_event) {
    (void)sc; (void)mod; (void)key_event; return 0;
}
SDL_JoystickID SDLCALL SDL_AttachVirtualJoystick(const SDL_VirtualJoystickDesc *desc) { (void)desc; return 0; }
bool SDLCALL SDL_DetachVirtualJoystick(SDL_JoystickID id) { (void)id; return false; }
SDL_Joystick * SDLCALL SDL_OpenJoystick(SDL_JoystickID id) { (void)id; return nullptr; }
void SDLCALL SDL_CloseJoystick(SDL_Joystick *joy) { (void)joy; }
bool SDLCALL SDL_SetJoystickVirtualAxis(SDL_Joystick *joy, int axis, Sint16 val) { (void)joy; (void)axis; (void)val; return false; }
bool SDLCALL SDL_SetJoystickVirtualButton(SDL_Joystick *joy, int btn, bool down) { (void)joy; (void)btn; (void)down; return false; }
bool SDLCALL SDL_SendJoystickVirtualSensorData(SDL_Joystick *joy, SDL_SensorType type, Uint64 ts, const float *data, int n) {
    (void)joy; (void)type; (void)ts; (void)data; (void)n; return false;
}

size_t ZSTD_compressBound(size_t srcSize) { return srcSize + (srcSize >> 8) + 512; }
size_t ZSTD_compress(void *dst, size_t cap, const void *src, size_t srcSize, int level) {
    (void)dst; (void)cap; (void)src; (void)srcSize; (void)level;
    return static_cast<size_t>(-1);
}
ZSTD_CCtx *ZSTD_createCCtx(void) { return nullptr; }
size_t ZSTD_freeCCtx(ZSTD_CCtx *cctx) { (void)cctx; return 0; }
size_t ZSTD_compressCCtx(ZSTD_CCtx *cctx, void *dst, size_t cap, const void *src, size_t srcSize, int level) {
    (void)cctx; (void)dst; (void)cap; (void)src; (void)srcSize; (void)level;
    return static_cast<size_t>(-1);
}

}  // extern "C"

/* ---- nxrt::cpu (PS5 AMD Zen 2) ---- */
namespace nxrt::cpu {
static std::string g_game_build = "ps5-dev";

const Static &info() {
    static Static s = []() {
        Static st{};
        st.brand = "AMD Custom Zen 2 (PlayStation 5)";
        st.vendor = "AuthenticAMD";
        st.avx2 = true;
        st.fma = true;
        st.bmi2 = true;
        st.sse42 = true;
        st.popcnt = true;
        st.cx16 = true;
        return st;
    }();
    return s;
}
std::string features_text(const Static &) { return "SSE4.2, AVX, AVX2, FMA3, BMI2, CX16 (PS5 Zen 2)"; }
std::string summary_line() { return "PS5 AMD Zen 2 (8C/16T)"; }
std::string power_line() { return "PS5 Unified APU"; }
Load sample() { return {}; }
std::vector<ThreadLoad> thread_loads(size_t) { return {}; }
void set_game_build(const char *b) { g_game_build = b ? b : ""; }
const char *game_build() { return g_game_build.c_str(); }
}  // namespace nxrt::cpu

/* ---- nxrt::crash & symbols ---- */
namespace nxrt {
void crash_install(const CrashOptions &) {}
uint32_t crash_exceptions_reported() { return 0; }
std::string crash_report_path() { return "/mnt/ext1/fefw-ps5/logs/crash.log"; }
void crash_set_hint(const char *) {}

size_t symbols_load_map(const char *) { return 0; }
std::string symbols_map_path() { return {}; }
SymbolInfo symbols_lookup(uint64_t) { return {}; }
std::string symbols_describe(uint64_t addr) {
    char b[32];
    std::snprintf(b, sizeof(b), "0x%llx", static_cast<unsigned long long>(addr));
    return b;
}
}  // namespace nxrt

/* ---- nxrt::kernel::starvation_guard ---- */
namespace nxrt::kernel {
void starvation_guard_start() {}
void starvation_guard_stop() {}
}  // namespace nxrt::kernel

/* ---- nxrt::extras (PC-only DLSS / Streamline / XeSS / Win32 HDR / FFX DLL) ---- */
namespace nxrt::extras {
bool query_display_hdr(void *, DisplayHdrInfo *out) {
    if (!out) return false;
    *out = DisplayHdrInfo{};
    return false;
}
PFN_vkGetInstanceProcAddr streamline_preinit() { return nullptr; }
void streamline_shutdown() {}
void *streamline_proc(const char *) { return nullptr; }
void streamline_check_framegen(VkPhysicalDevice) {}
bool streamline_framegen_available() { return false; }
bool streamline_framegen_files() { return false; }

bool ffx_fg_wanted() { return false; }
uint32_t ffx_fg_extra_queues(uint32_t) { return 0; }
void ffx_fg_install(nxrt::gfx::Device &, uint32_t) {}
bool ffx_fg_owns_swapchain() { return false; }
bool ffx_fg_files() { return false; }

bool framegen_requested() { return false; }
bool framegen_running() { return false; }
bool framegen_vsync_paused() { return false; }
uint64_t framegen_take_sleep_ns() { return 0; }
double framegen_pace(double game_fps, bool, float) { return game_fps; }
float framegen_shown_ratio() { return 1.0f; }
void framegen_inputs(void *, VkCommandBuffer, const FramegenInputs &) {}
void framegen_hudless(VkCommandBuffer, VkImage, VkImageView, VkFormat, VkExtent2D) {}
void framegen_present_begin(VkCommandBuffer, VkExtent2D, VkExtent2D, const int *, bool, bool) {}
void framegen_present_end() {}
void framegen_swapchain_reset() {}
void framegen_shutdown(void *) {}

bool temporal_dlss_available() { return false; }
bool temporal_dlss_started() { return false; }
TemporalBackend *temporal_dlss(void *, bool) { return nullptr; }
bool temporal_xess_available() { return false; }
bool temporal_xess_ready() { return false; }
TemporalBackend *temporal_xess(void *) { return nullptr; }
void xess_instance_setup(const std::vector<VkExtensionProperties> &, std::vector<const char *> &) {}
void xess_device_setup(VkInstance, VkPhysicalDevice, const std::vector<VkExtensionProperties> &, std::vector<const char *> &, void **) {}
void xess_shutdown() {}
}  // namespace nxrt::extras

/* ---- nxrt::gfx::haptic ---- */
namespace nxrt::gfx::haptic {
const char *backend_name(Backend) { return "ps5_dualsense"; }
void configure(Mode, int, double, bool) {}
bool legacy_rumble() { return true; }
void push(uint32_t, int, float, float, float, float) {}
void shutdown() {}
Status status() { return {}; }
bool test_start() { return false; }
}  // namespace nxrt::gfx::haptic

/* ---- nxrt::gpu_capture ---- */
namespace nxrt::gpu_capture {
void preinit() {}
bool active() { return false; }
void layer_check(bool) {}
bool trigger(const std::string &, std::string *) { return false; }
}  // namespace nxrt::gpu_capture

/* ---- nxrt::play::SelfTest ---- */
namespace nxrt::play {
bool SelfTest::parse(const std::string &, std::string *) { return false; }
void SelfTest::tick(nxrt::gfx::Renderer *, nxrt::FrameLimiter *, SelfTestHost *) {}
}  // namespace nxrt::play

/* ---- nxrt::services (album + PC DLL mods) ---- */
namespace nxrt::services {
std::shared_ptr<nxrt::ipc::Service> make_screenshot_app() { return nullptr; }
}  // namespace nxrt::services

namespace nxrt::services::modapi {
bool add_runtime_edit(const char *, bool (*)(const std::string &), void (*)(const NxModFile *, void *), void *) { return false; }
bool file_edit_wanted(const std::string &) { return false; }
bool file_edit_run(const std::string &, std::vector<uint8_t> &) { return false; }
bool has_panels() { return false; }
void load_dll_mods(uint64_t, uint64_t) {}
std::string notice() { return {}; }
std::vector<PanelInfo> panels() { return {}; }
void set_codec(const ModCodec &) {}
void set_list_opener(int (*)(Ctx *, uint64_t, const NxModList *)) {}
void set_panel_visible(bool) {}
int sites_missing(const std::string &) { return 0; }
}  // namespace nxrt::services::modapi

/* ---- nxrt::tt (testtools disabled in PS5 production build) ---- */
namespace nxrt::tt {
namespace detail {
std::atomic<uint32_t> svc_every{0};
void on_svc(Ctx *) {}
}  // namespace detail
bool init() { return false; }
void shutdown() {}
bool enabled() { return false; }
bool deterministic() { return false; }
bool finished() { return false; }
void end_run(int, const char *, const std::string &) {}
void rng_fill(void *p, size_t n) { if (p && n) arc4random_buf(p, n); }
void set_exit_handler(void (*)(int)) {}
void set_key_sink(bool (*)(const char *, bool)) {}
void set_mouse_sink(void (*)(double, double)) {}
void set_screenshot_provider(bool (*)(const char *, void *), void *) {}
bool virtual_sleep(int64_t) { return false; }
bool virtual_tick(uint64_t *) { return false; }
}  // namespace nxrt::tt
