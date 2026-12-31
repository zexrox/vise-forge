#pragma once

#include <array>
#include <cmath>

namespace vise_menu::inspection {

// Reproducible, model-independent test-camera framing. This table is never
// consulted by the compiler, the electrical controllers or the lamp renderer.
struct Frame {
    const char* label;
    float x, y, z, aim_x, aim_y, aim_z, fov;
};

inline constexpr std::array views{
    Frame{"Inspect front", 0.f, 6.4f, .8f, 0.f, 0.f, .1f, 23.f},
    Frame{"Inspect rear", 0.f, -6.4f, .8f, 0.f, 0.f, .1f, 23.f},
    Frame{"Inspect left", -6.8f, 0.f, .8f, 0.f, 0.f, .3f, 32.f},
    Frame{"Inspect right", 6.8f, 0.f, .8f, 0.f, 0.f, .3f, 32.f},
    Frame{"Inspect left front", -3.2f, 4.65f, .85f, -.3f, 1.65f, .15f, 22.f},
    Frame{"Inspect right front", 3.2f, 4.65f, .85f, .3f, 1.65f, .15f, 22.f},
    Frame{"Inspect left rear", -3.2f, -4.65f, .85f, -.3f, -1.65f, .15f, 22.f},
    Frame{"Inspect right rear", 3.2f, -4.65f, .85f, .3f, -1.65f, .15f, 22.f},
    Frame{"Inspect left mirror", -2.55f, 2.64f, .78f, -.9f, .55f, .57f, 23.f},
    Frame{"Inspect right mirror", 2.55f, 2.64f, .78f, .9f, .55f, .57f, 23.f},
    Frame{"Inspect left glass", -4.55f, .2f, .78f, 0.f, -.1f, .6f, 32.f},
    Frame{"Inspect right glass", 4.55f, .2f, .78f, 0.f, -.1f, .6f, 32.f},
    Frame{"Inspect windscreen", 0.f, 4.65f, 1.85f, 0.f, 0.f, .45f, 28.f},
    Frame{"Inspect back glass", 0.f, -4.65f, 1.85f, 0.f, 0.f, .45f, 28.f},
    Frame{"Inspect front optics", 0.f, 4.9f, .29f, 0.f, 0.f, .29f, 24.f},
    Frame{"Inspect rear optics", 0.f, -4.9f, .35f, 0.f, 0.f, .35f, 24.f},
    Frame{"Inspect left headlamp", -.68f, 4.4f, .39f, -.68f, 0.f, .21f, 15.f},
    Frame{"Inspect right headlamp", .68f, 4.4f, .39f, .68f, 0.f, .21f, 15.f},
    Frame{"Inspect left taillamp", -.68f, -4.4f, .39f, -.68f, 0.f, .31f, 15.f},
    Frame{"Inspect right taillamp", .68f, -4.4f, .39f, .68f, 0.f, .31f, 15.f},
    Frame{"Inspect road", 0.f, -3.4f, 4.f, 0.f, 9.5f, 0.f, 50.f},
    Frame{"Inspect reverse road", 0.f, 3.4f, 4.f, 0.f, -9.5f, 0.f, 50.f},
    Frame{"Inspect near", -5.3f, 8.3f, 1.5f, 0.f, 0.f, .35f, 28.f},
    Frame{"Inspect medium", -13.1f, 20.5f, 3.7f, 0.f, 0.f, .35f, 28.f},
    Frame{"Inspect far", -32.f, 50.f, 9.f, 0.f, 0.f, .35f, 28.f},
#ifdef VISE_FORGE_TEST_CUES
    Frame{"Inspect gauges", -.355f, .145f, .705f, -.355f, .76f, .44f, 62.f},
    Frame{"Inspect instruments", -.35f, .02f, .66f, -.35f, .80f, .43f, 65.f},
    Frame{"Inspect left hinge", -3.25f, 2.85f, .94f, -1.25f, .47f, .54f, 37.f},
    Frame{"Inspect right hinge", 3.25f, 2.85f, .94f, 1.25f, .47f, .54f, 37.f},
#endif
    Frame{"Inspect driver", -.35f, -.25f, .85f, -.35f, 1.1f, .50f, 68.f}
};

template<class Vec>
bool place(const Frame& view, Vec origin, float heading, Vec& eye, Vec& rotation) noexcept {
    if (!std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z) ||
        !std::isfinite(heading)) return false;
    const auto c = std::cos(heading), s = std::sin(heading);
    const auto dx = view.aim_x - view.x, dy = view.aim_y - view.y;
    const auto dz = view.aim_z - view.z;
    eye = {origin.x + c*view.x - s*view.y, origin.y + s*view.x + c*view.y, origin.z + view.z};
    rotation = {std::atan2(dz, std::hypot(dx, dy)), 0.f,
                std::atan2(-c*dx+s*dy, s*dx+c*dy)};
    return true;
}

} // namespace vise_menu::inspection
