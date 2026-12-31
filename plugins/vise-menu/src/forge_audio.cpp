#include "forge_audio.hpp"
#include "forge_audio_mixer.hpp"
#include "forge_profile.hpp"

#include <atomic>
#include <cstdio>
#include <mutex>
#include <thread>
#include <mmsystem.h>

namespace vise_menu::sound {
namespace {
using namespace std::chrono_literals;

// Shared PCM endpoint. WinMM signals completion via an event, never a
// callback into a module that might be unloading.
class Output {
    struct Buffer {
        std::array<short, vf_engine::frames * 2> data{};
        WAVEHDR header{};
    };
    std::array<Buffer,4> ring_{};
    HWAVEOUT device_{};
    std::size_t index_ = 0;
public:
    Output() = default;
    Output(const Output&) = delete;
    Output& operator=(const Output&) = delete;
    ~Output() { close(); }

    bool open(HANDLE event) noexcept {
        if (device_) return true;
        WAVEFORMATEX format{WAVE_FORMAT_PCM,2,48000,48000*4,4,16,0};
        HWAVEOUT device{};
        if (waveOutOpen(&device,WAVE_MAPPER,&format,reinterpret_cast<DWORD_PTR>(event),
                        0,CALLBACK_EVENT) != MMSYSERR_NOERROR) return false;
        device_ = device;
        for (auto& b : ring_) {
            b.header = {};
            b.header.lpData = reinterpret_cast<char*>(b.data.data());
            b.header.dwBufferLength = sizeof(b.data);
            if (waveOutPrepareHeader(device_,&b.header,sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
                close();
                return false;
            }
        }
        return true;
    }

    bool full() const noexcept {
        return device_ && (ring_[index_].header.dwFlags & WHDR_INQUEUE) != 0;
    }
    bool write(const vf_engine::Block& samples) noexcept {
        auto& b = ring_[index_];
        for (std::size_t i=0; i<samples.size(); ++i)
            b.data[i] = static_cast<short>(std::lround(32767.f * std::clamp(samples[i],-1.f,1.f)));
        if (waveOutWrite(device_,&b.header,sizeof(WAVEHDR)) != MMSYSERR_NOERROR) return false;
        index_ = (index_+1) % ring_.size();
        return true;
    }
    void close() noexcept {
        if (!device_) return;
        waveOutReset(device_);
        for (auto& b : ring_) {
            if (b.header.dwFlags & WHDR_PREPARED)
                waveOutUnprepareHeader(device_,&b.header,sizeof(WAVEHDR));
        }
        waveOutClose(device_);
        device_ = {};
        index_ = 0;
    }
};

struct Event {
    HANDLE value = CreateEventW(nullptr,FALSE,FALSE,nullptr);
    Event() { require(value != nullptr,"cannot allocate audio event"); }
    Event(const Event&) = delete;
    ~Event() { CloseHandle(value); }
};
} // namespace

struct Runtime::State {
    const Recipes recipes;
    const vise::Host host;
    Telemetry telemetry;
    const bool trace;
    Clock::time_point next{}, report{};
    bool had_targets = false, warned = false;
    std::atomic<bool> failed{false};
    std::atomic<std::uint64_t> blocks{0};
    std::atomic<unsigned> rms{0}, cost_us{0}, stalls{0};
    std::mutex guard;
    Scene latest;
    Event wake;
    std::jthread worker;

    State(const vise_host_api_v1* api, Recipes verified)
        : recipes(std::move(verified)), host(api), telemetry(api),
          trace(environment(L"VISE_FORGE_ENGINE_TRACE")==L"1"),
          worker([this](std::stop_token stop) { run(stop); }) {}

    ~State() {
        worker.request_stop();
        SetEvent(wake.value);
        worker.join();
    }
    void submit(Scene sample) {
        {
            std::lock_guard lock(guard);
            latest = sample;
        }
        SetEvent(wake.value);
    }

    void run(std::stop_token stop) noexcept {
        try {
            Mixer mixer(recipes);
            Output endpoint;
            vf_engine::Block block;
            Clock::time_point retry{}, last_written{};
            while (!stop.stop_requested()) {
                Scene current;
                {
                    std::lock_guard lock(guard);
                    current = latest;
                }
                const auto now = Clock::now();
                if (!current.count || now - current.sampled >= 180ms) {
                    mixer.clear();
                    endpoint.close();
                    last_written = {};
                    WaitForSingleObject(wake.value,INFINITE);
                    continue;
                }
                if (now < retry || endpoint.full()) {
                    if (last_written != Clock::time_point{} && now - last_written > 500ms) {
                        endpoint.close();
                        last_written = {};
                        failed.store(true);
                        retry = now + 2s;
                    }
                    WaitForSingleObject(wake.value,20);
                    continue;
                }
                if (!mixer.render(current,block)) {
                    endpoint.close();
                    last_written = {};
                    WaitForSingleObject(wake.value,10);
                    continue;
                }
                if (!endpoint.open(wake.value) || !endpoint.write(block)) {
                    failed.store(true);
                    endpoint.close();
                    last_written = {};
                    retry = now + 2s;
                    continue;
                }
                const auto finished = Clock::now();
                if (last_written != Clock::time_point{} && finished - last_written > 40ms)
                    ++stalls;
                last_written = finished;
                failed.store(false);
                if (trace) {
                    ++blocks;
                    double power = 0;
                    for (const auto v : block) power += v*v;
                    rms.store(static_cast<unsigned>(std::sqrt(power/block.size())*32767));
                    cost_us.store(static_cast<unsigned>(
                        std::chrono::duration_cast<std::chrono::microseconds>(finished-now).count()));
                }
            }
        } catch (...) {
            failed.store(true);
        }
    }

    void log_scene(const Scene& scene, Clock::time_point now) {
        if (!trace || (had_targets == (scene.count != 0) && (!scene.count || now < report))) return;
        report = now + 500ms;
        char line[320]{};
        if (!scene.count) {
            std::snprintf(line,sizeof(line),"[forge-audio] inactive blocks=%llu stalls=%u",
                          static_cast<unsigned long long>(blocks.load()),stalls.load());
            host.log(VISE_LOG_INFO,line);
        }
        for (std::size_t i = 0; i < scene.count; ++i) {
            const auto& src = scene.sources[i];
            const auto& r = src.state;
            std::snprintf(line,sizeof(line),
                "[forge-audio] %s t=%u on=%d rpm=%.1f mps=%.2f gas=%.2f brake=%.2f "
                "in_car=%d cabin=%d distance=%.2f channels=%zu blocks=%llu mix_rms=%u cost_us=%u stalls=%u",
                recipes.at(src.owner.model).id.c_str(),r.time_ms,r.running,r.rpm,r.speed_mps,
                r.throttle,r.brake,src.occupied,r.interior,std::sqrt(src.distance2),scene.count,
                static_cast<unsigned long long>(blocks.load()),rms.load(),cost_us.load(),stalls.load());
            host.log(VISE_LOG_INFO,line);
        }
    }

    const char* tick(bool active, vise::NativeHandle spawned) {
        const auto now = Clock::now();
        if (now < next && (active || !had_targets)) return nullptr;
        const auto scene = active ? telemetry.sample(recipes,spawned,now) : Scene{};
        if (scene.count || had_targets) submit(scene);
        log_scene(scene,now);
        had_targets = scene.count != 0;
        next = now + (had_targets ? 24ms : 100ms);
        const auto lost = failed.load();
        if (lost != warned) {
            warned = lost;
            const auto* message = lost ?
                "Engine audio interrupted. Check Windows output or restart with native sound." :
                "Engine audio resumed.";
            host.log(lost ? VISE_LOG_WARN : VISE_LOG_INFO,message);
            return message;
        }
        return nullptr;
    }
};

std::unique_ptr<Runtime> Runtime::create(const vise_host_api_v1* api) {
    const auto digest = environment(L"VISE_FORGE_ENGINE_SHA256");
    if (digest.empty()) return {};
    const std::filesystem::path resources = environment(L"VISE_FORGE_SESSION_RESOURCES");
    auto presets = load(forge_index::profile_root(resources),resources,digest);
    vise::Host(api).log(VISE_LOG_INFO,
        "[forge-audio] verified engine recipes=" + std::to_string(presets.size()));
    return std::unique_ptr<Runtime>(new Runtime(std::make_unique<State>(api,std::move(presets))));
}

Runtime::Runtime(std::unique_ptr<State> state) noexcept : state_(std::move(state)) {}
Runtime::~Runtime() = default;

const char* Runtime::tick(bool active, vise::NativeHandle spawned) noexcept {
    try {
        return state_->tick(active,spawned);
    } catch (...) {
        state_->failed.store(true);
        return nullptr;
    }
}
} // namespace vise_menu::sound
