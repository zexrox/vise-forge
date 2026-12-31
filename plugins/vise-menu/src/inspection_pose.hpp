#pragma once

// A one-shot, read-only sample for the existing private inspection menu.
// Keep the two clocks separate. The renderer can trail the simulation.
// Uses only named SDK operations, with no pool walks or per-tick sampling.
#include <vise_game.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace vise_menu::inspection {

struct JointGroup {
    const char* action;
    const char* id;
    std::array<const char*, 8> names;
};

#ifdef VISE_FORGE_TEST_CUES
inline constexpr std::array<JointGroup, 9> joint_groups{{
#else
inline constexpr std::array<JointGroup, 6> joint_groups{{
#endif
    {"Sample window LF","lf",{"chassis","door_dside_f","doorcard_dside_f","window_lf_mover","window_lf",
                              "mirror_l","indicator_lm","indicator_lm1"}},
    {"Sample window RF","rf",{"chassis","door_pside_f","doorcard_pside_f","window_rf_mover","window_rf",
                              "mirror_r","indicator_rm","indicator_rm1"}},
    {"Sample window LR","lr",{"chassis","door_dside_r","doorcard_dside_r","window_lr_mover","window_lr"}},
    {"Sample window RR","rr",{"chassis","door_pside_r","doorcard_pside_r","window_rr_mover","window_rr"}},
    {"Sample lid lights","lid",{"chassis","boot","windscreen_r","taillight_l","taillight_r",
                                "taillight_m","brakelight_m","brakelight_m1"}},
    {"Sample front lights","front",{"chassis","bonnet","headlight_l","headlight_r",
                                    "drlight_lf","drlight_rf","indicator_lf","indicator_rf"}},
#ifdef VISE_FORGE_TEST_CUES
    {"Sample mirror LF","ml",{"chassis","door_dside_f","mirror_l","mirrorglass_l","indicator_lm",
                              "indicator_lm1","doorcard_dside_f","doorlight_lf"}},
    {"Sample mirror RF","mr",{"chassis","door_pside_f","mirror_r","mirrorglass_r","indicator_rm",
                              "indicator_rm1","doorcard_pside_f","doorlight_rf"}},
    {"Sample rear lamps","re",{"chassis","brakelight_l","brakelight_r","brakelight_m","brakelight_m1",
                               "indicator_lr","indicator_rr","taillight_l"}},
#endif
}};

struct JointPose {
    const char* name{};
    std::int32_t index{};
    vise::Vec3 position{}, rotation{}, drawn{}, angles{};
};

template<class Report>
bool sample_joints(vise::Host host, vise::NativeHandle vehicle, const JointGroup& group, Report report) {
    if (!vehicle.valid() || !host.has_natives()) return false;
    using namespace vise::natives::ENTITY;
    const auto read = [&](std::uint64_t op, vise::NativeCall& request, std::uint32_t cells) {
        // The live host exposes a fixed result buffer. Offline hosts can
        // report the exact number of cells instead.
        return host.invoke_native(op, request) == VISE_OK &&
               request.ctx.return_count >= cells && request.ctx.return_count <= VISE_NATIVE_MAX_RETURNS;
    };
    vise::NativeCall begin{}, end{};
    if (!read(vise::natives::MISC::GET_FRAME_COUNT, begin, 1)) return false;
    std::array<JointPose, 8> samples{};
    std::size_t count = 0;
    for (auto name : group.names) {
        if (!name) break;
        vise::NativeCall index{};
        index.push_handle(vehicle);
        index.push_u32(vise::game::joaat32(name));
        if (!read(GET_ENTITY_BONE_INDEX_BY_NAME, index, 1)) return false;
        const auto id = index.return_i32();
        if (id < 0) continue;
        // A shared index is a single physical joint. A second spelling
        // cannot prove there is another independently moving part.
        bool seen = false;
        for (std::size_t i = 0; i < count; ++i) seen |= samples[i].index == id;
        if (seen) continue;
        const auto vector = [&](std::uint64_t op, bool rotation, vise::Vec3& out) {
            vise::NativeCall request{};
            request.push_handle(vehicle);
            request.push_i32(id);
            if (rotation) {
                request.push_bool(false);
                request.push_i32(0);
            }
            if (!read(op, request, 2)) return false;
            out = request.return_vec3();
            return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
        };
        auto& item = samples[count++];
        item.name = name;
        item.index = id;
        if (!vector(GET_WORLD_POSITION_OF_ENTITY_BONE, false, item.position) ||
            !vector(_GET_WORLD_ROTATION_OF_ENTITY_BONE, true, item.rotation) ||
            !vector(_GET_LAST_DRAWN_POSITION_OF_ENTITY_BONE, false, item.drawn) ||
            !vector(_GET_LAST_DRAWN_ROTATION_OF_ENTITY_BONE, true, item.angles)) return false;
    }
    if (!count || !read(vise::natives::MISC::GET_FRAME_COUNT, end, 1) || begin.return_u32() != end.return_u32())
        return false;
    for (std::size_t i = 0; i < count; ++i) report(begin.return_u32(), samples[i]);
    return true;
}

inline bool format_pose(char (&line)[512], std::uint32_t frame, const JointGroup& group, const JointPose& p) {
    const int n = std::snprintf(line, sizeof(line),
        "[vise-menu] QA joint frame=%u group=%s name=%s index=%d "
        "pos=%.6f,%.6f,%.6f rot=%.6f,%.6f,%.6f draw=%.6f,%.6f,%.6f angles=%.6f,%.6f,%.6f",
        frame, group.id, p.name, p.index, p.position.x,p.position.y,p.position.z,
        p.rotation.x,p.rotation.y,p.rotation.z,p.drawn.x,p.drawn.y,p.drawn.z,p.angles.x,p.angles.y,p.angles.z);
    return n > 0 && static_cast<std::size_t>(n) < sizeof(line);
}

} // namespace vise_menu::inspection
