#include "game/water.hpp"

#include "core/rand48.hpp"
#include "physics/physics_world.hpp"
#include "physics/qi_rotate.hpp"
#include "physics/rigid_body.hpp"

#include <algorithm>
#include <cmath>

namespace sh::game {

namespace {

// One polyhedron triangle clipped to the part below y = water_y; its tetrahedra against ref accumulate
// into volume and the volume-weighted centroid numerator (the original's ComputeVolume walk).
void clip_triangle_volume(phys::Vec3 a, phys::Vec3 b, phys::Vec3 c, float water_y, phys::Vec3 ref, float& volume,
                          phys::Vec3& centroid_num) {
    phys::Vec3 poly[4];
    int n = 0;
    const phys::Vec3 in[3] = {a, b, c};
    for (int i = 0; i < 3; ++i) {
        const phys::Vec3 p = in[i], q = in[(i + 1) % 3];
        const bool pin = p.y <= water_y, qin = q.y <= water_y;
        if (pin) poly[n++] = p;
        if (pin != qin) {
            const float t = (water_y - p.y) / (q.y - p.y);
            poly[n++] = p + (q - p) * t;
        }
    }
    for (int i = 1; i + 1 < n; ++i) {
        const phys::Vec3 u = poly[0] - ref, v = poly[i] - ref, w = poly[i + 1] - ref;
        const float tv = phys::dot(u, phys::cross(v, w)) / 6.0f;
        volume += tv;
        centroid_num += (poly[0] + poly[i] + poly[i + 1] + ref) * (tv * 0.25f);
    }
}

}  // namespace

float submerged_volume(const phys::RigidBody& body, float water_y, phys::Vec3& centroid) {
    float volume = 0.0f;
    phys::Vec3 num{0, 0, 0};
    const phys::Vec3 ref = body.solver.position;
    for (const std::unique_ptr<phys::BodyShape>& shape : body.shapes) {
        const phys::Polyhedron& poly = shape->poly;
        for (size_t t = 0; t + 2 < poly.triangles.size(); t += 3) {
            const auto world = [&](std::int16_t idx) {
                return phys::qi_transform(body.position, body.rotation, poly.vertices[idx].position);
            };
            const std::int16_t i0 = poly.triangles[t], i1 = poly.triangles[t + 1], i2 = poly.triangles[t + 2];
            if (i0 < 0 || i1 < 0 || i2 < 0) continue;
            clip_triangle_volume(world(i0), world(i1), world(i2), water_y, ref, volume, num);
        }
    }
    if (volume == 0.0f) {
        centroid = ref;
        return 0.0f;
    }
    centroid = num * (1.0f / volume);
    return volume < 0.0f ? -volume : volume;
}

void Water::init(float hx, float hz, int c, int r) {
    half_x = hx, half_z = hz, cols = c, rows = r;
    const size_t n = cols > 0 && rows > 0 ? static_cast<size_t>(cols) * static_cast<size_t>(rows) : 0;
    heights.assign(n, 0.0f);
    prev.assign(n, 0.0f);
    work.assign(n, 0.0f);
    vertices.resize(n);
    indices.clear();
    for (int row = 0; row + 1 < rows; ++row)
        for (int col = 0; col + 1 < cols; ++col) {
            const std::uint32_t a = static_cast<std::uint32_t>(row * cols + col);
            const std::uint32_t b = a + static_cast<std::uint32_t>(cols);
            indices.push_back(a);
            indices.push_back(a + 1);
            indices.push_back(b + 1);
            indices.push_back(a);
            indices.push_back(b + 1);
            indices.push_back(b);
        }
}

void Water::update(phys::PhysicsWorld& world, phys::PhysicsEvents& events, Rand48& rng, float time_scale,
                   float level_time, float dt_global) {
    bounds_min = {position.x - half_x, position.y - 2.0f, position.z - half_z};
    bounds_max = {position.x + half_x, position.y, position.z + half_z};
    if (cols < 2 || rows < 2 || heights.size() != static_cast<size_t>(cols) * static_cast<size_t>(rows)) return;

    // The borders: the side columns of the current and work grids, and the first/last rows, held at zero
    // (the literal at DAT_00151e08).
    for (int row = 0; row < rows; ++row) {
        const size_t l = static_cast<size_t>(row * cols), rgt = l + static_cast<size_t>(cols - 1);
        heights[l] = heights[rgt] = 0.0f;
        work[l] = work[rgt] = 0.0f;
    }
    for (int col = 0; col < cols; ++col) {
        const size_t t = static_cast<size_t>(col), b = static_cast<size_t>((rows - 1) * cols + col);
        heights[t] = heights[b] = 0.0f;
        work[t] = work[b] = 0.0f;
    }

    float dt = time_scale;
    if (dt >= 1.0f) dt = 1.0f;
    const float* P = prev.data();
    for (int row = 1; row + 1 < rows; ++row)
        for (int col = 1; col + 1 < cols; ++col) {
            const size_t i = static_cast<size_t>(row * cols + col);
            const float avg = (P[i - 1] + P[i + 1] + P[i - static_cast<size_t>(cols)] +
                               P[i + static_cast<size_t>(cols)]) *
                              0.25f;
            float v = work[i] + (avg - P[i]) * 0.5f * dt;
            v = (v - P[i] * 0.05f) * 0.99f;
            work[i] = v;
            heights[i] += v * dt;
        }
    prev = heights;

    // The drawn sheet (positions are world axis-aligned; the entity rotation is not applied).
    const float step_x = (2.0f * half_x) / static_cast<float>(cols - 1);
    const float step_z = (2.0f * half_z) / static_cast<float>(rows - 1);
    for (int row = 0; row < rows; ++row)
        for (int col = 0; col < cols; ++col) {
            const size_t i = static_cast<size_t>(row * cols + col);
            const int l = col > 0 ? col - 1 : col, rgt = col + 1 < cols ? col + 1 : col;
            const int u = row > 0 ? row - 1 : row, d = row + 1 < rows ? row + 1 : row;
            Vertex& v = vertices[i];
            v.pos[0] = position.x - half_x + step_x * static_cast<float>(col);
            v.pos[1] = position.y + heights[i];
            v.pos[2] = position.z + half_z - step_z * static_cast<float>(row);
            v.normal[0] = (heights[static_cast<size_t>(row * cols + rgt)] - heights[static_cast<size_t>(row * cols + l)]) * 3.0f;
            v.normal[1] = 1.0f;
            v.normal[2] = (heights[static_cast<size_t>(d * cols + col)] - heights[static_cast<size_t>(u * cols + col)]) * 3.0f;
        }

    // The bodies in the volume (the original's Physics::collect over the water's box).
    std::vector<phys::RigidBody*> bodies;
    world.collect(&bodies, nullptr, {position.x - half_x, position.y - 10.0f, position.z - half_z},
                  {position.x + half_x, position.y, position.z + half_z}, 0x7f, nullptr);
    const phys::PhysicsEvents::Rgba white{1.0f, 1.0f, 1.0f, 1.0f};
    for (phys::RigidBody* body : bodies) {
        // The centre and submersion read the body's AABB corners -- the union of its shapes' bounds
        // (the body's own stored max corner is its last shape's min, per Body::computeBounds).
        phys::Vec3 bmin{1e30f, 1e30f, 1e30f}, bmax{-1e30f, -1e30f, -1e30f};
        for (const std::unique_ptr<phys::BodyShape>& s : body->shapes) {
            bmin = {std::min(bmin.x, s->bounds_min.x), std::min(bmin.y, s->bounds_min.y),
                    std::min(bmin.z, s->bounds_min.z)};
            bmax = {std::max(bmax.x, s->bounds_max.x), std::max(bmax.y, s->bounds_max.y),
                    std::max(bmax.z, s->bounds_max.z)};
        }
        const float cx = (bmin.x + bmax.x) * 0.5f;
        const float cz = (bmin.z + bmax.z) * 0.5f;
        const bool submerged = position.y >= bmin.y && bmax.y > position.y;
        const float point_vy = body->point_velocity({cx, body->solver.position.y, cz}).y;

        if (submerged && level_time > body->f118 + 1.0f) {
            // Splash FX by inverse mass (the thresholds are the .so literals 0.1, 0.05, 0.01): the light
            // bodies make the biggest splash. The originals are this water's own two particle systems;
            // the bubbles/ambient systems stand in here.
            const float inv_mass = body->solver.inv_mass;
            int sound = 0, n1 = 8, n2 = 4;
            if (inv_mass >= 0.1f) sound = 3, n1 = 32, n2 = 16;
            else if (inv_mass >= 0.05f) sound = 2, n1 = 24, n2 = 12;
            else if (inv_mass < 0.01f) sound = 1, n1 = 16, n2 = 8;
            if (const int id = events.pick_sound_specific(phys::PhysicsEvents::Bank::kWaterSplash, sound))
                events.play_sound(id, {cx, position.y, cz}, 1.0f, 1.0f);
            for (int i = 0; i < n1; ++i) {
                const phys::Vec3 p{cx + rng.rnd(-1.0f, 1.0f), position.y + rng.rnd(-1.0f, 1.0f),
                                   cz + rng.rnd(-1.0f, 1.0f)};
                const phys::Vec3 v{rng.rnd(-1.0f, 1.0f), rng.rnd(-1.0f, 1.0f) + 1.5f - point_vy * 0.4f,
                                   rng.rnd(-1.0f, 1.0f)};
                events.spawn_particle(phys::PhysicsEvents::Effect::kBubbles, p, v, white, -1);
            }
            for (int i = 0; i < n2; ++i) {
                const phys::Vec3 p{cx + rng.rnd(-1.0f, 1.0f), position.y + rng.rnd(-1.0f, 1.0f),
                                   cz + rng.rnd(-1.0f, 1.0f)};
                const phys::Vec3 v{rng.rnd(-1.0f, 1.0f), rng.rnd(-1.0f, 1.0f) + 1.2f, rng.rnd(-1.0f, 1.0f)};
                events.spawn_particle(phys::PhysicsEvents::Effect::kAmbient, p, v, white, -1);
            }
            body->f118 = level_time;
        }

        // The wave impulse at the body's centre cell (always, clamped to +-0.16).
        const float fx = (cx - position.x + half_x) / (2.0f * half_x);
        const float fz = (half_z - (cz - position.z)) / (2.0f * half_z);
        const int ix = static_cast<int>(static_cast<float>(cols - 1) * fx);
        const int iz = static_cast<int>(static_cast<float>(rows - 1) * fz);
        const int idx = iz * cols + ix;
        if (idx > 0 && idx < cols * rows && half_x != 0.0f && half_z != 0.0f) {
            float v = work[static_cast<size_t>(idx)] * 0.5f + point_vy * 0.5f * 0.04f;
            if (v > 0.16f) v = 0.16f;
            if (v < -0.16f) v = -0.16f;
            work[static_cast<size_t>(idx)] = v;
        }

        // Buoyancy and drag (not for round bodies: the ball's +0x46 flag skips this whole branch).
        if (body->round) continue;
        phys::Vec3 centroid;
        const float volume = submerged_volume(*body, position.y, centroid);
        if (!(volume > 1e-6f)) continue;
        const phys::Vec3 point = body->position * 0.7f + centroid * 0.3f;
        body->solver.apply_impulse(point, {0.0f, body->solver.inv_mass * volume * 10.0f * dt_global, 0.0f});
        const float drag = time_scale == 1.0f ? 0.98f : std::pow(0.98f, time_scale);
        body->solver.linear_velocity = body->solver.linear_velocity * drag;
        body->solver.angular_velocity = body->solver.angular_velocity * drag;
    }
}

}  // namespace sh::game
