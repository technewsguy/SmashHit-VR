#pragma once

// The mesh variant of the modded builds (Smash Hit 5+ and its SxS fork): the layout is the vanilla one
// (vertex count, 24-byte vertices, a count, then uint32 indices), but the count is the number of indices,
// not of triangles — the vanilla count times twelve bytes of indices does not fit these files.

#include "assets/segment_mesh.hpp"

namespace sh {

// parse_segment_mesh first; on its size mismatch, the modded index-count layout above.
SegmentMesh parse_segment_mesh_any(std::span<const std::uint8_t> data);

}  // namespace sh
