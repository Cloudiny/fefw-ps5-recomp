/*
 * fefw-ps5-recomp — Native PS5 libSceAudioOut sink for nxrt::audio
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Replaces Windows audio_xaudio2.cpp and audio_devices.cpp without modifying
 * third_party/upstream/. Implements Golden Rules §2.6, §13.7, §13.8:
 *   - 48 kHz 256-frame grain via libSceAudioOut on a prio-600 drain thread
 *   - Lock-free 4096-frame ring buffer adapting 240/480/1024 guest blocks
 *   - Error pacing (5333 us sleep on sceAudioOutOutput < 0) & clean pthread_create rollback
 *   - Stereo + 5.1 -> stereo downmix + master volume / mute / BoostLimiter
 */
#include "nxrt/audio_sink.h"
#include "nxrt/log.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <pthread.h>
#include <string>
#include <vector>

#ifdef __PROSPERO__
#include <ps5platform/kernel.h>
extern "C" {
extern int32_t sceAudioOutInit(void);
extern int32_t sceAudioOutOpen(int32_t user_id, int32_t type, int32_t index, uint32_t len, uint32_t freq, uint32_t param);
extern int32_t sceAudioOutSetVolume(int32_t handle, int32_t flag, int32_t *vol);
extern int32_t sceAudioOutOutput(int32_t handle, const void *ptr);
extern int32_t sceAudioOutClose(int32_t handle);
extern int32_t sceKernelUsleep(uint32_t microseconds);
extern int32_t scePthreadSetprio(pthread_t thread, int prio);
}
#endif

namespace nxrt::audio {
namespace {

constexpr const char *kTag = "audio_ps5";
constexpr uint32_t kRingCap = 4096u;
constexpr uint32_t kRingMask = kRingCap - 1u;
constexpr uint32_t kGrain = 256u;

inline int16_t clamp_s16(int32_t v) {
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return static_cast<int16_t>(v);
}

class Ps5AudioOutSink final : public AudioSink {
public:
    ~Ps5AudioOutSink() override { close(); }

    bool open(uint32_t sample_rate, uint32_t channels) override {
        close();
        sample_rate_ = sample_rate ? sample_rate : 48000u;
        channels_ = (channels == 6u) ? 6u : 2u;
        stats_.sample_rate = sample_rate_;
        wr_.store(0, std::memory_order_relaxed);
        rd_.store(0, std::memory_order_relaxed);
        started_ = false;
        running_.store(true, std::memory_order_release);

#ifdef __PROSPERO__
        if (!inited_lib_) {
            (void)sceAudioOutInit();
            inited_lib_ = true;
        }
        int32_t h = sceAudioOutOpen(
            0xFF, /* SCE_USER_SERVICE_USER_ID_SYSTEM */
            0,    /* SCE_AUDIO_OUT_PORT_TYPE_MAIN */
            0,
            kGrain,
            48000,
            1u    /* SCE_AUDIO_OUT_PARAM_FORMAT_S16_STEREO (0 = MONO, 1 = STEREO!) */
        );
        if (h < 0) {
            NXLOG_E(kTag, "sceAudioOutOpen failed: 0x%x", static_cast<unsigned>(h));
            running_.store(false, std::memory_order_release);
            return false;
        }
        sce_handle_ = h;
        int32_t vols[2] = { 32768, 32768 };
        (void)sceAudioOutSetVolume(sce_handle_, 0x3, vols);

        if (pthread_create(&drain_thread_, nullptr, &Ps5AudioOutSink::drain_entry, this) != 0) {
            NXLOG_E(kTag, "pthread_create for audio drain failed");
            running_.store(false, std::memory_order_release);
            sceAudioOutClose(sce_handle_);
            sce_handle_ = -1;
            return false;
        }
        (void)scePthreadSetprio(drain_thread_, 600);
        thread_started_ = true;
#endif
        opened_ = true;
        NXLOG_I(kTag, "opened libSceAudioOut (rate=%u ch=%u grain=%u ring=%u)",
                sample_rate_, channels_, kGrain, kRingCap);
        return true;
    }

    void close() override {
        if (!opened_) return;
        running_.store(false, std::memory_order_release);
#ifdef __PROSPERO__
        if (thread_started_) {
            pthread_join(drain_thread_, nullptr);
            thread_started_ = false;
        }
        if (sce_handle_ >= 0) {
            sceAudioOutClose(sce_handle_);
            sce_handle_ = -1;
        }
#endif
        opened_ = false;
        NXLOG_I(kTag, "%s", format_stats(name(), stats()).c_str());
    }

    uint32_t write(const int16_t *pcm, uint32_t frames) override {
        if (!opened_ || !pcm || frames == 0) return 0;
        stats_.frames_written += frames;

        const uint64_t wr = wr_.load(std::memory_order_relaxed);
        const uint64_t rd = rd_.load(std::memory_order_acquire);
        const uint32_t used = static_cast<uint32_t>(wr - rd);
        const uint32_t avail = (used < kRingCap) ? (kRingCap - used) : 0u;
        const uint32_t accept = std::min(frames, avail);

        const float vol = effective_volume();
        const float gain = std::min(vol, 1.0f);

        for (uint32_t i = 0; i < accept; ++i) {
            int32_t l = 0, r = 0;
            if (channels_ == 6u) {
                const int16_t *f = pcm + i * 6u;
                /* FL, FR, FC, LFE, BL, BR -> stereo downmix */
                l = static_cast<int32_t>(f[0]) + (static_cast<int32_t>(f[2]) * 707) / 1000 +
                    (static_cast<int32_t>(f[4]) * 707) / 1000;
                r = static_cast<int32_t>(f[1]) + (static_cast<int32_t>(f[2]) * 707) / 1000 +
                    (static_cast<int32_t>(f[5]) * 707) / 1000;
            } else {
                l = pcm[i * 2u + 0u];
                r = pcm[i * 2u + 1u];
            }
            if (gain != 1.0f) {
                l = static_cast<int32_t>(static_cast<float>(l) * gain);
                r = static_cast<int32_t>(static_cast<float>(r) * gain);
            }
            const uint32_t idx = static_cast<uint32_t>((wr + i) & kRingMask);
            ring_[idx * 2u + 0u] = clamp_s16(l);
            ring_[idx * 2u + 1u] = clamp_s16(r);
        }

        wr_.store(wr + accept, std::memory_order_release);
        stats_.frames_accepted += accept;
        stats_.frames_dropped += (frames - accept);

        const uint32_t q_after = used + accept;
        if (q_after > stats_.queued_peak_frames) stats_.queued_peak_frames = q_after;
        if (accept > 0) started_ = true;
        return accept;
    }

    uint32_t queued_frames() override {
        const uint64_t wr = wr_.load(std::memory_order_acquire);
        const uint64_t rd = rd_.load(std::memory_order_acquire);
        return (wr >= rd) ? static_cast<uint32_t>(wr - rd) : 0u;
    }

    bool has_device_clock() const override { return true; }
    const char *name() const override { return "ps5_audioout"; }

    SinkStats stats() override {
        SinkStats s = stats_;
        s.underruns = underruns_.load(std::memory_order_relaxed);
        return s;
    }

private:
#ifdef __PROSPERO__
    static void *drain_entry(void *arg) {
        static_cast<Ps5AudioOutSink *>(arg)->drain_loop();
        return nullptr;
    }

    void drain_loop() {
        alignas(64) int16_t grains[2][kGrain * 2u];
        uint32_t gidx = 0;
        while (running_.load(std::memory_order_acquire)) {
            int16_t *grain = grains[gidx & 1u];
            ++gidx;
            const uint64_t rd = rd_.load(std::memory_order_relaxed);
            const uint64_t wr = wr_.load(std::memory_order_acquire);
            const uint32_t avail = (wr >= rd) ? static_cast<uint32_t>(wr - rd) : 0u;
            if (avail >= kGrain) {
                for (uint32_t i = 0; i < kGrain; ++i) {
                    const uint32_t idx = static_cast<uint32_t>((rd + i) & kRingMask);
                    grain[i * 2u + 0u] = ring_[idx * 2u + 0u];
                    grain[i * 2u + 1u] = ring_[idx * 2u + 1u];
                }
                rd_.store(rd + kGrain, std::memory_order_release);
            } else {
                std::memset(grain, 0, sizeof(grains[0]));
                if (started_) {
                    underruns_.fetch_add(1, std::memory_order_relaxed);
                }
            }
            int32_t rc = sceAudioOutOutput(sce_handle_, grain);
            if (rc < 0) {
                /* Golden Rule §13.7: pace errors at 5333 us so prio-600 thread never spins. */
                sceKernelUsleep(5333u);
            }
        }
    }
#endif

    int16_t ring_[kRingCap * 2u] = {};
    std::atomic<uint64_t> wr_{0};
    std::atomic<uint64_t> rd_{0};
    std::atomic<uint64_t> underruns_{0};
    std::atomic<bool> running_{false};
    SinkStats stats_{};
    uint32_t sample_rate_ = 48000u;
    uint32_t channels_ = 2u;
    bool opened_ = false;
    bool started_ = false;
#ifdef __PROSPERO__
    int32_t sce_handle_ = -1;
    pthread_t drain_thread_{};
    bool thread_started_ = false;
    static inline bool inited_lib_ = false;
#endif
};

}  // namespace

std::shared_ptr<AudioSink> make_xaudio2_sink() {
    return std::make_shared<Ps5AudioOutSink>();
}

std::vector<OutputDevice> list_output_devices() {
    OutputDevice d;
    d.id = L"ps5-hdmi";
    d.name = "PlayStation 5 HDMI Audio";
    d.is_default = true;
    return { d };
}

std::wstring default_output_id() {
    return L"ps5-hdmi";
}

}  // namespace nxrt::audio
