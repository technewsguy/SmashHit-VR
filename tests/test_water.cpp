// Water (game/water): the submerged-volume clip, the wave impulse from a crossing body, buoyancy with
// drag, the splash cooldown, and a calm sheet that stays flat.

#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "core/rand48.hpp"
#include "game/water.hpp"
#include "physics/physics_world.hpp"
#include "physics/rigid_body.hpp"

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    std::printf("%-64s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) ++g_failures;
}

bool near(float a, float b, float eps = 1e-4f) { return std::abs(a - b) < eps; }

struct CountingEvents : sh::phys::PhysicsEvents {
    int particles = 0;
    int splash_index = -1;
    void spawn_particle(Effect, sh::phys::Vec3, sh::phys::Vec3, Rgba, int) override { ++particles; }
    int pick_sound_specific(Bank, int index) override {
        splash_index = index;
        return 1;
    }
};

sh::phys::RigidBody& box_body(sh::phys::PhysicsWorld& world, sh::phys::Vec3 pos) {
    sh::phys::RigidBody& body = world.create_body();
    const float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const sh::phys::Material mat{};
    body.add_box(m, {0.5f, 0.5f, 0.5f}, &mat, 0.0f);
    body.set_transform(pos, {0, 0, 0, 1});
    body.compute_mass_properties();
    body.compute_bounds();
    return body;
}

}  // namespace

int main() {
    // The clipped volume: a unit box half below the surface has half its volume under, centred at -0.25.
    {
        sh::phys::PhysicsWorld world;
        sh::phys::RigidBody& body = box_body(world, {0, 0, 0});
        sh::phys::Vec3 centroid;
        const float v = sh::game::submerged_volume(body, 0.0f, centroid);
        check(near(v, 0.5f, 1e-3f), "submerged volume: half of the unit box");
        check(near(centroid.y, -0.25f, 1e-2f), "submerged centroid below the surface");
        check(sh::game::submerged_volume(body, -1.0f, centroid) == 0.0f, "no volume above the water");
    }

    // A falling box crossing the sheet: wave impulse, splash, buoyancy and drag in one update.
    {
        sh::phys::PhysicsWorld world;
        sh::phys::RigidBody& body = box_body(world, {0, 0, 0});
        body.solver.linear_velocity = {0, -2.0f, 0};
        sh::game::Water water;
        water.position = {0, 0, 0};
        water.init(5.0f, 5.0f, 9, 9);
        CountingEvents events;
        sh::Rand48 rng(1);
        water.update(world, events, rng, 1.0f, 10.0f, 1.0f / 60.0f);
        // Centre cell (4,4) took pointVelY * 0.5 * 0.04 = -0.04.
        check(near(water.work[4 * 9 + 4], -0.04f, 1e-5f), "wave impulse at the centre cell");
        // inv_mass 1 (>= 0.1): the biggest splash branch, sound 3.
        check(events.splash_index == 3, "splash sound by inverse mass");
        check(events.particles == 32 + 16, "splash particle counts by inverse mass");
        check(near(body.f118, 10.0f), "splash stamps the body's cooldown");
        // Buoyancy added inv_mass * V * 10 * dt upward, then the 0.98 drag scaled the velocity.
        const float expect = (-2.0f + body.solver.inv_mass * 0.5f * 10.0f * (1.0f / 60.0f)) * 0.98f;
        check(near(body.solver.linear_velocity.y, expect, 1e-4f), "buoyancy impulse then drag");
        // The cooldown holds on the next frame.
        const int before = events.particles;
        water.update(world, events, rng, 1.0f, 10.5f, 1.0f / 60.0f);
        check(events.particles == before, "no second splash within 1 s");
    }

    // A round body (the ball) gets the wave impulse but no buoyancy or drag.
    {
        sh::phys::PhysicsWorld world;
        sh::phys::RigidBody& body = box_body(world, {0, 0, 0});
        body.round = true;
        body.solver.linear_velocity = {0, -2.0f, 0};
        sh::game::Water water;
        water.position = {0, 0, 0};
        water.init(5.0f, 5.0f, 9, 9);
        CountingEvents events;
        sh::Rand48 rng(1);
        water.update(world, events, rng, 1.0f, 10.0f, 1.0f / 60.0f);
        check(near(water.work[4 * 9 + 4], -0.04f, 1e-5f), "round body still kicks the wave");
        check(near(body.solver.linear_velocity.y, -2.0f), "round body: no buoyancy, no drag");
    }

    // Calm water stays flat and its sheet lies at the water level.
    {
        sh::phys::PhysicsWorld world;
        sh::game::Water water;
        water.position = {1, 2, 3};
        water.init(5.0f, 5.0f, 9, 9);
        CountingEvents events;
        sh::Rand48 rng(1);
        water.update(world, events, rng, 1.0f, 0.0f, 1.0f / 60.0f);
        bool flat = true;
        for (const sh::game::Water::Vertex& v : water.vertices) flat = flat && near(v.pos[1], 2.0f);
        check(flat && water.vertices.size() == 81, "calm sheet: every vertex at the water level");
        check(events.particles == 0, "calm water: no splash");
    }

    std::printf(g_failures ? "%d FAILED\n" : "all passed\n", g_failures);
    return g_failures ? 1 : 0;
}
