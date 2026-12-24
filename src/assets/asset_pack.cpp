#include "assets/asset_pack.hpp"

#include <stdexcept>

namespace sh {

namespace {
constexpr std::string_view kPrefix = "assets/";

// The gameplay an overwrite takes from Android (everything else stays VR's shell, the menu and the HUD
// included). The menu exceptions are the game-mode selection menu (its cards and button), which is gameplay,
// and the checkpoint buttons' xml/textures, the shared button art included: a build with per-checkpoint button
// art would otherwise show VR's shared blue buttons for the first checkpoints and its own colours only from
// button14 on, and the start button (button1's start.png) and the checkpoints past its last per-checkpoint
// texture (their xmls name the shared button.png) would keep VR's art too.
bool is_gameplay(std::string_view name) {
    if (name.ends_with(".mtx")) name.remove_suffix(4);  // read_texture looks names up with the container suffix
    if (name.starts_with("segments/menu/")) return false;  // the menu backdrop mesh is menu, not gameplay
    if (name == "game.xml" || name == "templates.xml" || name == "materials.xml") return true;
    // The menu music (classic included) and the sprite sheet (the power-ups' icons) are the Android build's too.
    for (std::string_view file : {"menu/mode_menu.xml", "menu/mode_menu.png", "menu/mode_menu_select.png",
                                  "menu/modebutton.xml", "menu/modebutton.png", "menu/button.png",
                                  "menu/start.png", "menu/endless.png", "music/menu.ogg",
                                  "music/menu_training.ogg", "music/menu_expert.ogg", "music/menu_zen.ogg",
                                  "music/menu_vs.ogg", "gfx/sprites.png"})
        if (name == file) return true;
    if (name.starts_with("menu/button")) {  // menu/button<N>.xml|png (not button_select / button_pole)
        const std::string_view rest = name.substr(11);
        size_t digits = 0;
        while (digits < rest.size() && rest[digits] >= '0' && rest[digits] <= '9') ++digits;
        if (digits > 0 && (rest.substr(digits) == ".xml" || rest.substr(digits) == ".png")) return true;
    }
    for (std::string_view dir : {"levels/", "segments/", "rooms/", "obstacles/", "meshes/", "powerup/"})
        if (name.starts_with(dir)) return true;
    return false;
}

std::string room_type_of(std::string_view element) {
    const size_t at = element.find("type=\"");
    if (at == std::string_view::npos) return {};
    const size_t end = element.find('"', at + 6);
    return end == std::string_view::npos ? std::string() : std::string(element.substr(at + 6, end - at - 6));
}

// The <room .../> elements on one line (a level file keeps one room per line), with their offsets.
struct RoomSpan {
    size_t begin, end;  // the element itself, end past '/>'
    std::string type;
};

std::vector<RoomSpan> room_spans(std::string_view line) {
    std::vector<RoomSpan> out;
    for (size_t at = line.find("<room"); at != std::string_view::npos;) {
        const size_t end = line.find("/>", at);
        if (end == std::string_view::npos) break;
        // <room\b: the next character is whitespace, '/' or '>' (not a longer element name).
        const char next = at + 5 < line.size() ? line[at + 5] : '\0';
        if (next == ' ' || next == '\t' || next == '/' || next == '>' || next == '\r' || next == '\n')
            out.push_back({at, end + 2, room_type_of(line.substr(at, end + 2 - at))});
        at = line.find("<room", end + 2);
    }
    return out;
}

// apk-patcher's merge_level_xml: insert into the VR text any <room> entries present only in the Android version.
// Safe only when the VR rooms are a subsequence of the Android rooms (same order, unchanged); anything else
// keeps the VR text (nullopt).
std::optional<std::string> merge_level_xml(const std::string& vr_text, const std::string& android_text) {
    // Lines by any of CRLF / CR / LF (the level files mix them; apk-patcher's splitlines takes all three).
    std::vector<std::string> vr_lines;
    for (size_t at = 0; at < vr_text.size();) {
        size_t end = at;
        while (end < vr_text.size() && vr_text[end] != '\r' && vr_text[end] != '\n') ++end;
        if (end < vr_text.size() && vr_text[end] == '\r' && end + 1 < vr_text.size() && vr_text[end + 1] == '\n') ++end;
        if (end < vr_text.size()) ++end;
        vr_lines.push_back(vr_text.substr(at, end - at));
        at = end;
    }
    std::vector<size_t> vr_room_idx;
    std::vector<std::string> vr_types;
    for (size_t i = 0; i < vr_lines.size(); ++i) {
        const auto spans = room_spans(vr_lines[i]);
        if (!spans.empty()) vr_room_idx.push_back(i), vr_types.push_back(spans.front().type);
    }
    if (vr_room_idx.empty()) return std::nullopt;
    // Android rooms in order, anywhere in its text (its <room> lines keep the same shape).
    std::vector<std::string> android_types, android_elements;
    for (size_t at = android_text.find("<room"); at != std::string::npos;) {
        const size_t end = android_text.find("/>", at);
        if (end == std::string::npos) break;
        const char next = at + 5 < android_text.size() ? android_text[at + 5] : '\0';
        if (next == ' ' || next == '\t' || next == '/' || next == '>')
            android_elements.push_back(android_text.substr(at, end + 2 - at)),
                android_types.push_back(room_type_of(android_elements.back()));
        at = android_text.find("<room", end + 2);
    }
    if (android_types.empty()) return std::nullopt;
    const auto in_vr = [&](const std::string& t) {
        for (const std::string& v : vr_types)
            if (v == t) return true;
        return false;
    };
    std::vector<std::string> filtered;
    for (const std::string& t : android_types)
        if (in_vr(t)) filtered.push_back(t);
    if (filtered != vr_types) return std::nullopt;  // VR rooms are not a subsequence of Android's: unsafe
    bool any_missing = false;
    for (const std::string& t : android_types)
        if (!in_vr(t)) any_missing = true;
    if (!any_missing) return vr_text;
    const std::string& first = vr_lines[vr_room_idx.front()];
    const size_t content = first.find_first_not_of(" \t");
    const std::string indent = first.substr(0, content);
    std::string eol = "\n";
    if (first.ends_with("\r\n"))
        eol = "\r\n";
    else if (first.ends_with('\r'))
        eol = "\r";
    std::string merged;
    for (size_t i = 0; i < vr_room_idx.front(); ++i) merged += vr_lines[i];
    size_t next_vr = 0;
    for (size_t i = 0; i < android_types.size(); ++i) {
        if (in_vr(android_types[i])) {
            merged += vr_lines[vr_room_idx[next_vr++]];
        } else {
            merged += indent + android_elements[i] + eol;
        }
    }
    for (size_t i = vr_room_idx.back() + 1; i < vr_lines.size(); ++i) merged += vr_lines[i];
    return merged;
}

void index_into(const ApkArchive& archive, std::unordered_map<std::string, const ApkArchive::Entry*>& by_name) {
    for (const auto& e : archive.entries()) {
        if (!e.name.starts_with(kPrefix)) continue;
        by_name.emplace(strip_fake_suffix(e.name).substr(kPrefix.size()), &e);
    }
}
}  // namespace

AssetPack::AssetPack(const std::filesystem::path& apk_path) : apk_(apk_path) { index_into(apk_, by_name_); }

AssetPack::AssetPack(const std::filesystem::path& primary_path, const std::filesystem::path& secondary_path,
                     bool overwrite)
    : apk_(primary_path), secondary_(std::make_unique<ApkArchive>(secondary_path)), overwrite_(overwrite) {
    index_into(apk_, by_name_);
    index_into(*secondary_, secondary_by_name_);
}

std::optional<AssetPack::Found> AssetPack::find(std::string_view name) const {
    const auto lookup = [](const std::unordered_map<std::string, const ApkArchive::Entry*>& m, std::string_view n) {
        const auto it = m.find(std::string(n));
        return it == m.end() ? nullptr : it->second;
    };
    const ApkArchive::Entry* primary = lookup(by_name_, name);
    const ApkArchive::Entry* secondary = secondary_ ? lookup(secondary_by_name_, name) : nullptr;
    if (overwrite_ && is_gameplay(name) && secondary) return Found{secondary_.get(), secondary};
    // The HUD is the VR shell's even in overwrite (a modded build's HUD script expects its own native side):
    // only the gameplay behind it (segments, checkpoints, the power-ups' world sprites) comes from Android.
    // Button 13 is the endless button in the VR shell, but a numbered checkpoint button in a build with more
    // than 13 buttons (its button14 exists): there the Android button13 wins, or checkpoint 12 draws the
    // endless art underneath its number.
    if (secondary && secondary_by_name_.contains("menu/button14.xml")) {
        std::string_view base = name;
        if (base.ends_with(".mtx")) base.remove_suffix(4);
        if (base == "menu/button13.xml" || base == "menu/button13.png") return Found{secondary_.get(), secondary};
    }
    if (primary) return Found{&apk_, primary};
    if (secondary) return Found{secondary_.get(), secondary};
    return std::nullopt;
}

AssetPack::Found AssetPack::found(std::string_view name) const {
    if (const auto f = find(name)) return *f;
    // read_* callers expect an exception for a missing asset, like before.
    throw std::runtime_error("asset not found: " + std::string(name));
}

bool AssetPack::contains(std::string_view name) const { return find(name).has_value(); }

Bytes AssetPack::read_raw(std::string_view name) const {
    const Found f = found(name);
    return f.archive->read(*f.entry);
}

std::string AssetPack::merged_level(std::string_view name) const {
    const std::string key(name);
    if (const auto it = merged_levels_.find(key); it != merged_levels_.end()) return it->second;
    const Bytes vr_bytes = apk_.read(*by_name_.at(key));  // append mode: the VR level is the base text
    std::string result(vr_bytes.begin(), vr_bytes.end());
    if (secondary_) {
        if (const auto it = secondary_by_name_.find(key); it != secondary_by_name_.end()) {
            const Bytes b = secondary_->read(*it->second);
            if (const auto merged = merge_level_xml(result, std::string(b.begin(), b.end()))) result = *merged;
        }
    }
    merged_levels_.emplace(key, result);
    return result;
}

std::string AssetPack::read_text(std::string_view name) const {
    // Append mode splices the missing rooms into levels both builds have, like apk-patcher; the merged text is
    // cached (a level is read once at load, then kept by the caller).
    if (secondary_ && !overwrite_ && name.starts_with("levels/") && name.ends_with(".xml") &&
        by_name_.contains(std::string(name)) && secondary_by_name_.contains(std::string(name)))
        return merged_level(name);
    const Bytes b = read_raw(name);
    return std::string(b.begin(), b.end());
}

Bytes AssetPack::read_mesh(std::string_view name) const { return inflate_zlib(read_raw(name)); }

std::string AssetPack::read_segment_xml(std::string_view name) const {
    // Segment XML is stored gzipped in the vanilla builds; some modded builds (Smash Hit 5+) keep many
    // segments plain. A missing segment makes the room scripts loop forever building from nothing, so the
    // plain form must load too (the layered find() still prefers the Android copy in overwrite).
    if (contains(name)) {
        const Bytes b = read_raw(name);
        if (b.size() >= 2 && b[0] == 0x1f && b[1] == 0x8b) {  // gzipped content under the plain name
            const Bytes out = gunzip(b);
            return std::string(out.begin(), out.end());
        }
        return std::string(b.begin(), b.end());
    }
    const Bytes b = gunzip(read_raw(std::string(name) + ".gz"));
    return std::string(b.begin(), b.end());
}

Image AssetPack::read_texture(std::string_view name) const {
    // A bare-name texture is a plain PNG stored at GUI size, where a container holds the half-resolution image
    // the UI right-sizes by doubling; halving the bare form keeps one size convention for both.
    const auto load_bare = [](const Found& f) {
        Image img = decode_mtx_rgba(f.archive->read(*f.entry));
        // A container entry already holds the half-resolution image; only a bare PNG (stored at GUI size)
        // halves, to the same convention (a container under the layered gameplay name must not shrink again).
        if (f.entry->name.find(".mtx") == std::string::npos && img.width >= 2 && img.height >= 2 && img.channels == 4) {  // odd sizes halve by floor (5+'s 294x345 buttons)
            Image half{img.width / 2, img.height / 2, 4, Bytes(size_t(img.width / 2) * size_t(img.height / 2) * 4)};
            for (int y = 0; y < half.height; ++y)
                for (int x = 0; x < half.width; ++x)
                    for (int c = 0; c < 4; ++c) {
                        int sum = 0;
                        for (int dy = 0; dy < 2; ++dy)
                            for (int dx = 0; dx < 2; ++dx)
                                sum += img.pixels[(size_t(2 * y + dy) * img.width + 2 * x + dx) * 4 + c];
                        half.pixels[(size_t(y) * half.width + x) * 4 + c] = static_cast<std::uint8_t>(sum / 4);
                    }
            return half;
        }
        return img;
    };
    // Overwrite gameplay takes the layered entry first, container or bare PNG alike.
    if (overwrite_ && is_gameplay(name)) {
        if (const auto f = find(name)) return load_bare(*f);
    }
    if (const auto f = find(std::string(name) + ".mtx")) return decode_mtx_rgba(f->archive->read(*f->entry));
    if (const auto f = find(name)) return load_bare(*f);
    return decode_mtx_rgba(read_raw(name));  // throws "asset not found" like before
}

}  // namespace sh
