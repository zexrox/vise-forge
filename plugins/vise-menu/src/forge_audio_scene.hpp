// Script-thread-only vehicle discovery. The worker receives copied values,
// never a native call interface, trainer object or game pointer.
#pragma once

#include "forge_audio_session.hpp"
#include "vehicle_handling.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>

namespace vise_menu::sound {
using Clock = std::chrono::steady_clock;
constexpr std::size_t audible = 2;
constexpr std::size_t history = 6;
struct Owner {
    vise::NativeHandle handle{};
    std::uint64_t model{};
    bool operator==(const Owner&) const noexcept = default;
};
struct Source {
    Owner owner{};
    vf_engine::Reading state{};
    float distance2{};
    bool occupied{};
};
struct Scene {
    std::array<Source, audible> sources{};
    std::size_t count{};
    Clock::time_point sampled{};

    bool contains(Owner owner) const noexcept {
        for (std::size_t i = 0; i < count; ++i)
            if (sources[i].owner == owner) return true;
        return false;
    }
    void insert(Source src) noexcept {
        if (contains(src.owner)) return;
        // A stopped car cannot take a channel away from a running one, unless
        // the player is in its seat about to start the engine.
        auto priority = [](const Source& s) {
            return s.occupied ? -1.f : s.distance2 + (s.state.running ? 0.f : 4096.f);
        };
        std::size_t at = 0;
        while (at < count && priority(src) >= priority(sources[at])) ++at;
        if (at == audible) return;
        if (count < audible) ++count;
        for (auto i = count - 1; i > at; --i) sources[i] = sources[i-1];
        sources[at] = src;
    }
};

class Telemetry {
public:
    explicit Telemetry(const vise_host_api_v1* api) { inv_.bind(api); }

    template<class T, class... A> std::optional<T> read(std::uint64_t hash, A... args) const noexcept {
        vise::NativeCall call{};
        using Inv = vise::game::NativeInvoker;
        constexpr auto slots = std::is_same_v<T,vise::Vec3> || std::is_same_v<T,vise::NativeHandle> ? 2u : 1u;
        if (!(Inv::push_arg(call, args) && ...) ||
            !inv_.call_raw(hash, call) || call.ctx.return_count < slots) return std::nullopt;
        return Inv::read_return<T>(call);
    }

    Scene sample(const Recipes& recipes, vise::NativeHandle spawned, Clock::time_point now) {
        using namespace natives::hash;
        Scene scene{};
        const auto game = read<std::uint32_t>(vise::natives::MISC::GET_GAME_TIMER);
        if (!game || !*game) return scene;
        if (*game != timer_) {
            if (*game - timer_ > 500u) previous_ = {};
            timer_ = *game;
            moved_ = now;
        }
        // Do not renew a stale pose merely because script callbacks continue
        // to arrive over a paused game or during a save change.
        scene.sampled = moved_;
        if (now - moved_ >= std::chrono::milliseconds(180)) return scene;
        const auto player = read<vise::NativeHandle>(PLAYER_PED_ID);
        if (!player || !player->valid() || read<bool>(IS_ENTITY_DEAD, *player).value_or(true)) return scene;
        const auto current = read<vise::NativeHandle>(GET_VEHICLE_PED_IS_USING, *player, false);
        if (!current) return scene;

        // Keep only the identity for a few missed reads. A missed read never
        // authorizes audio or a new identity. A real negative result retires it.
        std::array<Tracked,history> next{};
        std::array<vise::NativeHandle,history+2> seen{};
        std::size_t count = 0, tried = 0;
        auto observe = [&](vise::NativeHandle h) {
            if (!h.valid() || count == history) return;
            for (std::size_t i = 0; i < tried; ++i)
                if (seen[i] == h) return;
            seen[tried++] = h;
            Tracked prior{};
            for (const auto& entry : previous_)
                if (entry.owner.handle == h) { prior = entry; break; }
            // A new seat/spawn event can establish a fresh owner. An old
            // pending owner must expire even if the next read would succeed.
            if (prior.missing && timer_ - prior.confirmed > 180u) {
                if (h != *current && !(spawned != last_spawn_ && spawned == h)) return;
                prior = {};
            }
            const auto retry = [&] {
                if (prior.owner.model && prior.missing < 3 && timer_ - prior.confirmed <= 180u) {
                    ++prior.missing;
                    next[count++] = prior;
                }
            };
            const auto live = read<bool>(DOES_ENTITY_EXIST,h);
            if (!live) return retry();
            if (!*live) return;
            const auto key = read<std::uint64_t>(GET_ENTITY_MODEL,h);
            if (!key) return retry();
            if ((prior.owner.model && prior.owner.model != *key) || !recipes.contains(*key)) return;
            const auto dead = read<bool>(IS_ENTITY_DEAD,h);
            if (!dead) return retry();
            if (!*dead) next[count++] = {{h,*key},timer_,0};
        };
        observe(*current);
        if (spawned != last_spawn_) observe(spawned);
        last_spawn_ = spawned;
        for (const auto& prior : previous_) observe(prior.owner.handle);
        previous_ = next;
        if (!count || std::none_of(next.begin(),next.begin()+count,[](const auto& t){ return !t.missing; })) return scene;

        const auto camera = read<vise::Vec3>(GET_GAMEPLAY_CAM_COORD);
        const auto orientation = read<vise::Vec3>(GET_GAMEPLAY_CAM_ROT, std::int32_t{2});
        if (!camera || !orientation || !std::isfinite(orientation->z)) return scene;
        for (std::size_t i = 0; i < count; ++i) {
            if (next[i].missing) continue;
            const auto h = next[i].owner.handle;
            const auto pos = read<vise::Vec3>(GET_ENTITY_COORDS,h,true);
            if (!pos) continue;
            const auto dx = camera->x - pos->x, dy = camera->y - pos->y, dz = camera->z - pos->z;
            const float distance2 = dx*dx + dy*dy + dz*dz;
            if (!std::isfinite(distance2) || distance2 > 48.f * 48.f) continue;
            const auto yaw = read<float>(GET_ENTITY_HEADING,h);
            const auto speed = read<float>(GET_ENTITY_SPEED,h);
            const auto on = read<bool>(vise::natives::VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING,h);
            // Verified in title 1.0.2.1: despite the inherited name, this
            // getter returns average engine RPM, and -1 for no engine data.
            const auto rpm = read<float>(GET_VEHICLE_ENVEFF_SCALE,h);
            if (!yaw || !std::isfinite(*yaw) || !speed || !(*speed >= 0 && *speed <= 500) ||
                !on || !rpm || (*on && !(*rpm >= 0 && *rpm <= 30000))) continue;

            Source src{next[i].owner,{},distance2,h == *current};
            auto& out = src.state;
            out.time_ms = timer_;
            out.running = *on;
            out.rpm = *on ? *rpm : 0;
            out.speed_mps = *speed;
            if (src.occupied) {
                out.throttle = input(h, kVehicleInputThrottle, -1.f);
                out.brake = input(h, kVehicleInputBrake, 0.f);
            }
            // The camera is in world coordinates. The DSP offsets intake and
            // exhaust from the car origin in its own (right, forward) frame.
            const auto c = std::cos(*yaw), s = std::sin(*yaw);
            out.right = c*dx + s*dy;
            out.forward = -s*dx + c*dy;
            out.height = dz;
            out.yaw = orientation->z - *yaw;
            out.interior = src.occupied && distance2 < 1.65f*1.65f;
            scene.insert(src);
        }
        return scene;
    }

private:
    float input(vise::NativeHandle h, std::uint64_t control, float unavailable) const {
        float value{};
        const auto ok = read<bool>(natives::hash::TRY_GET_VEHICLE_CONTROL_INPUT_VALUE,h,control,&value);
        return ok.value_or(false) && value >= 0 && value <= 1 ? value : unavailable;
    }
    struct Tracked {
        Owner owner{};
        std::uint32_t confirmed{};
        unsigned missing{};
    };
    std::array<Tracked,history> previous_{};
    vise::NativeHandle last_spawn_{};
    natives::Invoker inv_;
    std::uint32_t timer_{};
    Clock::time_point moved_{};
};
} // namespace vise_menu::sound
