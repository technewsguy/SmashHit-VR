#pragma once

#include "assets/apk_archive.hpp"
#include "assets/asset_decode.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace sh {

// How the Android build is layered under (or over) the VR build at run time; the runtime does in flight what
// apk-patcher used to bake into a patched APK. kAppend is apk-patcher's merge (VR plus the assets it lacks, with
// missing <room>s spliced into its levels); kVr is the VR build alone; kOverwrite takes the gameplay (levels,
// segments, rooms, obstacles, meshes, templates, the level list, the mode menu and the checkpoint buttons'
// art) from Android and the shell (menu script, HUD, shaders, sound) from VR, with Android filling whatever
// VR lacks either way.
enum class LaunchMode { kAppend, kVr, kOverwrite };

// Game assets addressed by their real names relative to assets/, e.g. "shaders/room.glsl".
// Maps to "assets/<name>.mp3" inside the APK and undoes the container formats.
class AssetPack {
public:
    explicit AssetPack(const std::filesystem::path& apk_path);
    AssetPack(const std::filesystem::path& primary_path, const std::filesystem::path& secondary_path, bool overwrite);
    AssetPack(const AssetPack&) = delete;
    AssetPack& operator=(const AssetPack&) = delete;
    AssetPack(AssetPack&&) = default;
    AssetPack& operator=(AssetPack&&) = default;

    bool contains(std::string_view name) const;
    Bytes read_raw(std::string_view name) const;     // stored bytes, still compressed/wrapped
    std::string read_text(std::string_view name) const;
    Bytes read_mesh(std::string_view name) const;     // inflated .mesh
    std::string read_segment_xml(std::string_view name) const;  // name without .gz, e.g. "segments/x/y.xml"
    Image read_texture(std::string_view name) const;  // "gfx/tiles.png" -> RGBA8

private:
    struct Found {
        const ApkArchive* archive;
        const ApkArchive::Entry* entry;
    };
    std::optional<Found> find(std::string_view name) const;
    Found found(std::string_view name) const;  // throws when neither archive has it
    std::string merged_level(std::string_view name) const;  // append mode's spliced levels/<name>.xml

    ApkArchive apk_;
    std::unique_ptr<ApkArchive> secondary_;
    bool overwrite_ = false;
    std::unordered_map<std::string, const ApkArchive::Entry*> by_name_;
    std::unordered_map<std::string, const ApkArchive::Entry*> secondary_by_name_;
    mutable std::unordered_map<std::string, std::string> merged_levels_;
};

}  // namespace sh
