#pragma once

// Water (the original's Water, entity kind 3): a height-field sheet over a rectangle that bodies splash
// into -- the wave grid takes an impulse where a body crosses, and non-round bodies get buoyancy from
// their submerged volume plus a velocity drag. Created by segments' <water> elements.

#include "physics/entity.hpp"

#include <cstdint>
#include <vector>

namespace sh {
class Rand48;
}

namespace sh::phys {
class PhysicsWorld;
class PhysicsEvents;
class RigidBody;
}  // namespace sh::phys

namespace sh::game {

class Water : public phys::Entity {
public:
    struct Vertex {
        float pos[3];
        float normal[3];
    };

    Water() : Entity(Kind::kWater) {}

    // Water::init: half extents from the segment's size, the grid counts from its resolution (floored).
    void init(float half_x, float half_z, int cols, int rows);
    // Water::update: one wave step, vertex rebuild, then the bodies in the water volume (splash FX,
    // the wave impulse, buoyancy and drag). time_scale is Level +0x154, level_time Level +0xd8,
    // dt_global the game dt (Game +0x100).
    void update(phys::PhysicsWorld& world, phys::PhysicsEvents& events, Rand48& rng, float time_scale,
                float level_time, float dt_global);

    float half_x = 0, half_z = 0;  // +0x44, +0x48
    int cols = 256, rows = 0;      // +0x4c (256 in the constructor), +0x50
    std::vector<float> heights;    // +0x54: the current (drawn) heights
    std::vector<float> prev;       // +0x58: the previous step's heights
    std::vector<float> work;       // +0x5c: the wave velocity state (impulses land here)
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};

// The submerged volume and centroid of a body's shapes below water_y (Water::update's clipped
// tetrahedra). Returns the volume (0 when nothing is submerged).
float submerged_volume(const phys::RigidBody& body, float water_y, phys::Vec3& centroid);

}  // namespace sh::game
