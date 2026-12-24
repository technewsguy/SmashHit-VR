#include "modded/modded_mesh.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace sh {
namespace {

std::uint32_t read_u32le(std::span<const std::uint8_t> d, size_t off) {
    return std::uint32_t(d[off]) | (std::uint32_t(d[off + 1]) << 8) | (std::uint32_t(d[off + 2]) << 16) |
           (std::uint32_t(d[off + 3]) << 24);
}

SegmentMesh parse_index_count_mesh(std::span<const std::uint8_t> d) {
    if (d.size() < 8) throw std::runtime_error("mesh: too small");
    const std::uint64_t vertex_count = read_u32le(d, 0);
    const std::uint64_t index_header = 4 + vertex_count * sizeof(MeshVertex);
    if (index_header + 8 > d.size()) throw std::runtime_error("mesh: vertex block exceeds file");
    const std::uint64_t index_count = read_u32le(d, static_cast<size_t>(index_header));
    // Some of these meshes carry a short trailer past the indices (a 26-byte footer, a 35-byte id
    // string): the indices themselves end where the count says, and any trailer is not mesh data.
    if (index_count % 3 != 0 || index_header + 4 + index_count * 4 > d.size())
        throw std::runtime_error("mesh: size does not match vertex/index counts");

    SegmentMesh mesh;
    mesh.vertices.resize(static_cast<size_t>(vertex_count));
    if (vertex_count)
        std::memcpy(mesh.vertices.data(), d.data() + 4, static_cast<size_t>(vertex_count) * sizeof(MeshVertex));
    if (!mesh.vertices.empty()) {
        std::copy_n(mesh.vertices[0].pos, 3, mesh.min_pos);
        std::copy_n(mesh.vertices[0].pos, 3, mesh.max_pos);
        for (const auto& v : mesh.vertices) {
            for (int c = 0; c < 3; ++c) {
                mesh.min_pos[c] = std::min(mesh.min_pos[c], v.pos[c]);
                mesh.max_pos[c] = std::max(mesh.max_pos[c], v.pos[c]);
            }
        }
    }
    mesh.indices.reserve(static_cast<size_t>(index_count));
    for (std::uint64_t p = index_header + 4; p < index_header + 4 + index_count * 4; p += 4) {
        const std::uint32_t index = read_u32le(d, static_cast<size_t>(p));
        if (index >= vertex_count) throw std::runtime_error("mesh: index out of range");
        mesh.indices.push_back(static_cast<std::uint16_t>(index));
    }
    return mesh;
}

}  // namespace

SegmentMesh parse_segment_mesh_any(std::span<const std::uint8_t> data) {
    try {
        return parse_segment_mesh(data);
    } catch (const std::exception&) {
        return parse_index_count_mesh(data);
    }
}

}  // namespace sh
