// The VR aiming reticle (tools/play/reticle.hpp): clear outside and in its gaps, red on its lines.
// test_reticle <out.png> also writes the image, for a look.
#include <cstdio>
#include <fstream>

#include "play/reticle.hpp"

using namespace sh;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL: %s\n", what), ++failures;
}

int main(int argc, char** argv) {
    const Image img = play::make_reticle(512);
    auto alpha = [&](int x, int y) { return img.pixels[(static_cast<size_t>(y) * 512 + x) * 4 + 3]; };
    check(img.width == 512 && img.height == 512 && img.pixels.size() == 512u * 512u * 4u, "size");
    check(alpha(0, 0) == 0 && alpha(511, 511) == 0 && alpha(511, 0) == 0, "corners clear");
    check(alpha(256 + 120, 256 - 120) == 0, "clear between the rings and the crosshair");
    check(alpha(256, 256 + 250) == 255 && alpha(256, 256 + 240) == 255, "outer ring where the vertical arm meets it");
    check(alpha(256 + 230, 256) == 255, "thick arm meets the outer ring");
    check(alpha(256, 256) == 255, "centre line");
    check(alpha(256 + 100, 256 + 100) == 0, "clear inside the inner ring");
    const int ring = static_cast<int>(256 + 0.73f * 254 * 0.7071f);
    check(alpha(ring, ring) == 255, "inner ring segment");
    check(img.pixels[0] == 235 && img.pixels[1] == 32 && img.pixels[2] == 26, "red even where clear (no dark fringes)");
    // The head-locked placement (reticle_placement): straight ahead is the centre, a turned aim lands where it
    // points in the eye, and an aim behind or far outside the eye shows nothing. Edge tangents of 1 are a 45-degree
    // half-FOV; the reticle's tangent radius is the GUI plane's 64 units at 10 m (64 * 0.004 / 10).
    const float tr = 64.0f * 0.004f / 10.0f;
    auto near = [](float a, float b) { return std::abs(a - b) < 1e-5f; };
    const play::ReticlePlacement centre = play::reticle_placement({0, 0, -1}, 1, 1, 1, 1, tr);
    check(centre.visible && near(centre.cx, 0) && near(centre.cy, 0) && near(centre.hx, tr) && near(centre.hy, tr),
          "straight ahead: centred, plane-sized");
    const float s30 = 0.5f, c30 = 0.8660254f;  // 30 degrees to the right and up
    const play::ReticlePlacement turned = play::reticle_placement({s30, s30, -c30}, 1, 1, 1, 1, tr);
    check(turned.visible && near(turned.cx, 0.5773503f) && near(turned.cy, 0.5773503f), "30 degrees right and up in NDC");
    const play::ReticlePlacement left = play::reticle_placement({-s30, 0, -c30}, 2, 1, 1, 1, tr);
    check(left.visible && near(left.cx, -0.2886751f) && near(left.hx, tr / 1.5f), "left uses the left tangent");
    check(!play::reticle_placement({0, 0, 1}, 1, 1, 1, 1, tr).visible, "aiming behind: hidden");
    check(!play::reticle_placement({0.99f, 0, -0.14f}, 1, 1, 1, 1, tr).visible, "aiming past the side: hidden");
    check(!play::reticle_placement({0.9f, 0, -0.4359f}, 1, 1, 1, 1, tr).visible, "aiming outside the eye: hidden");
    if (argc > 1) {
        const Bytes png = encode_png(img);
        std::ofstream(argv[1], std::ios::binary).write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
        std::printf("wrote %s\n", argv[1]);
    }
    std::printf(failures ? "%d failure(s)\n" : "reticle OK\n", failures);
    return failures ? 1 : 0;
}
