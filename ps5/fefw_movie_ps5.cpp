/*
 * fefw-ps5-recomp — Native PS5 movie:: HLE bridge for nxrt::media
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Replaces Windows Media Foundation (src/media/movie_mf.cpp) without modifying
 * third_party/upstream/. WebM/VP9/AV1 playback routes through ps5/port_video_ps5.c
 * + ps5/port_movie_webm_ps5.c + libdav1d (Golden Rule §6).
 */
#include "nxrt/movie.h"
#include "nxrt/log.h"

// [ps5-dav1d] ps5-kit ships STOCK dav1d (pthread threading); unlike the upstream patched
// dav1d (third_party/dav1d/src/win32/thread.c) it does not define the nxrt thread-hook
// symbol. Define it here so movie_vdec.cpp (built with NXRT_HAVE_DAV1D=1) links; stock
// dav1d simply never calls the hook, so it decodes AV1 via its own pthreads.
extern "C" void (*dav1d_nxrt_thread_hook)(int) = nullptr;

namespace nxrt::media {
namespace {

constexpr const char *kTag = "movie_ps5";
MovieStats g_stats{};

}  // namespace

bool install_movie_hle() {
    NXLOG_I(kTag, "PS5 movie HLE bridge ready (delegating WebM/VP9/AV1 to port_video_ps5 + movie_vdec)");
    return true;
}

const char *const *movie_import_names(size_t *count) {
    static const char *const kEmpty[] = { nullptr };
    if (count) *count = 0;
    return kEmpty;
}

MovieStats movie_stats() {
    return g_stats;
}

}  // namespace nxrt::media
