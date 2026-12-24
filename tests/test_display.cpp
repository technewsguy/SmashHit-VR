// The game's Display (game/display): the field of view -- the original's wide/narrow target, and the
// sh_play --pov override of it.

#include <cmath>
#include <cstdio>

#include "core/rand48.hpp"
#include "game/display.hpp"

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    std::printf("%-64s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) ++g_failures;
}

bool near(float a, float b, float eps = 1e-4f) { return std::abs(a - b) < eps; }

sh::game::DisplayInput input() {
    sh::game::DisplayInput in;
    in.game_state = 3;
    in.level_camera = {0, 1, 0};
    return in;
}

}  // namespace

int main() {
    sh::Rand48 rng;
    sh::game::Display display(rng);
    display.set_geometry(1280, 720);

    display.update(input());
    check(near(display.fov_target, 90.0f) && near(display.main_view.fov, 90.0f), "wide field of view by default: 90");
    check(near(display.main_view.projection.m[0], 1.0f), "90 degrees across: horizontal focal length 1");

    display.wide_fov = false;
    display.update(input());
    check(near(display.fov_target, 60.0f) && near(display.main_view.fov, 60.0f), "narrow field of view: 60");

    sh::game::DisplayInput pov = input();
    pov.pov = 120.0f;
    display.update(pov);
    check(near(display.fov_target, 120.0f) && near(display.main_view.fov, 120.0f), "--pov overrides the target");
    const float tan60 = std::tan(120.0f * 3.1415927f / 360.0f);
    check(near(display.main_view.projection.m[0], 1.0f / tan60), "--pov 120: horizontal focal length 1/tan(60)");

    display.update(input());
    check(near(display.main_view.fov, 60.0f), "no --pov: back to the wide/narrow target");

    // The flat viewport modes (QiViewport::updateProjection's other cases).
    {
        sh::game::Viewport v;
        v.init(0, 0, 200, 100);
        v.set_mode_pixel(0.0f, 0.0f);
        const float* p = v.projection.m;
        check(near(p[0], 0.01f) && near(p[5], -0.02f) && near(p[10], 1.0f) && near(p[12], -1.0f) && near(p[13], 1.0f) &&
                  near(p[15], 1.0f),
              "pixel mode: 2/W, -2/H, z passthrough");
        v.set_mode_pixel_flipped(0.0f, 0.0f);
        check(near(p[5], 0.02f) && near(p[13], -1.0f), "pixel-flipped mode: +2/H, y flipped");
        v.set_mode_ortho();
        check(near(p[0], 1.0f) && near(p[5], 1.0f) && near(p[10], 1.0f), "ortho mode: identity");
        v.set_mode_2d(100.0f, 0.0f, 10.0f);
        check(near(p[0], 0.02f) && near(p[5], 0.04f) && near(p[10], -0.1f), "2D mode: 1/halfW, aspect, -1/(far-near)");
    }

    // setGeometry's extra viewports: the GUI viewport in its 2048x1536 layout square, the pixel and ortho ones.
    check(display.gui_view.mode == sh::game::Viewport::kPixel, "GUI viewport starts in pixel mode");
    check(near(display.gui_view.modelview.m[0], 1280.0f / 2048.0f) && near(display.gui_view.modelview.m[13], -120.0f),
          "GUI viewport: scale W/2048, letterbox offset");
    check(near(display.pixel_view.modelview.m[5], 2.0f * 720.0f / 1536.0f), "pixel viewport: scale 2H/1536");
    check(display.ortho_view.mode == sh::game::Viewport::kOrtho && near(display.ortho_view.projection.m[0], 1.0f),
          "ortho viewport: identity projection");

    // worldToGui: the point straight ahead lands at the GUI layout's centre.
    display.update(input());
    const sh::phys::Vec3 gui = display.world_to_gui({-0.0325f, 1.0f, -5.0f});
    check(near(gui.x, 1024.0f, 1.0f) && near(gui.y, 768.0f, 1.0f), "worldToGui: screen centre maps to (1024, 768)");

    // Game state 4: its own camera, copied whole (no eye split).
    {
        sh::game::DisplayInput own = input();
        own.game_state = 4;
        own.own_camera = {5, 6, 7};
        own.own_rotation = {0, 0, 0, 1};
        display.update(own);
        check(near(display.position.x, 5.0f) && near(display.position.y, 6.0f) && near(display.position.z, 7.0f),
              "state 4: position from its own camera, no eye offset");
    }

    std::printf(g_failures ? "%d FAILED\n" : "all passed\n", g_failures);
    return g_failures ? 1 : 0;
}
