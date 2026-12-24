// The UI script layer's interaction rules: canvas transforms, GuiBox picking with the hover handed over
// at the end of each frame, modal boxes and <outside> commands, radio groups, and canvas dragging with its rubber band
// and coasting. Synthetic scripts and UI files; no game data.

#include "core/rand48.hpp"
#include "ui/ui_script.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

using sh::ui::GuiState;
using sh::ui::UiBatch;
using sh::ui::UiEnv;
using sh::ui::UiPointer;
using sh::ui::UiScript;

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    std::printf("%-64s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) ++g_failures;
}

bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

struct Harness {
    std::map<std::string, std::string> files;
    std::vector<std::string> commands;
    GuiState gui;
    sh::Rand48 rng;
    bool flat_menu = false;
    float shake = 0;
    int player_mode = -1;
    std::unique_ptr<UiScript> script;

    void start(const std::string& path) {
        UiEnv env;
        env.flat_menu = flat_menu;
        env.read_text = [this](const std::string& p) -> std::optional<std::string> {
            auto it = files.find(p);
            if (it == files.end()) return std::nullopt;
            return it->second;
        };
        env.texture_size = [](const std::string& p, int& w, int& h) {
            if (p != "ui/t.png" && p != "ui/s.png") return false;
            w = 200, h = 100;
            return true;
        };
        env.command = [this](const std::string& c) { commands.push_back(c); };
        env.camera_shake = &shake;
        env.set_player_mode = [this](int m) { player_mode = m; };
        env.world_to_gui = [](float x, float y, float) { return std::pair<float, float>{x * 2, y * 2}; };
        script = std::make_unique<UiScript>(rng, std::move(env), gui);
        if (!script->load(path)) std::printf("load failed: %s\n", path.c_str());
    }
    // One frame as the game runs it: tick, draw, then GuiBox::tick.
    const std::vector<UiBatch>& frame(const UiPointer& p) {
        script->tick(1.0f / 60.0f, {}, p);
        const std::vector<UiBatch>& b = script->draw();
        gui.end_frame(p.released);
        return b;
    }
};

UiPointer at(float x, float y, bool down = false, bool pressed = false, bool released = false) {
    UiPointer p;
    p.x = x, p.y = y, p.down = down, p.pressed = pressed, p.released = released;
    return p;
}

void test_picking() {
    Harness h;
    h.files["ui/box.xml"] =
        "<ui texture=\"t.png\" selected=\"s.png\">"
        "<rect id=\"a\" coords=\"0 0 100 100\" cmd=\"hitA\"/>"
        "<rect id=\"b\" group=\"1\" coords=\"100 0 150 100\" cmd=\"hitB ; script:fromB\"/>"
        "<rect id=\"c\" group=\"1\" selected=\"true\" coords=\"150 0 200 100\" cmd=\"hitC\"/>"
        "<outside cmd=\"out\"/></ui>";
    h.files["ui/modal.xml"] = "<ui texture=\"t.png\"><rect coords=\"0 0 200 100\" cmd=\"m\"/><outside cmd=\"mout\"/></ui>";
    h.files["ui/main.lua"] = R"(
function init()
  c = mgCreateCanvas(1000, 500)
  mgSetOrigo(c, "center")
  mgSetPos(c, 1024, 768)
  mgSetScale(c, 2, 2)
  u = mgCreateUi("box.xml")
  mgSetPos(u, 100, 100)
  m = mgCreateUi("modal.xml")
  mgSetPos(m, 1500, 100)
end
function draw()
  mgPushCanvas(c)
  mgDraw(u)
  mgPopCanvas()
  mgDraw(m)
end
function handleCommand(cmd)
  mgCommand("script " .. cmd)
  if cmd == "modal" then mgSetUiModal(m, true) end
end
)";
    h.start("ui/main.lua");

    // The UI inside the canvas: canvas-local (100, 100) lands at 1024 + (100 - 500) * 2 = 224, 768 + (100 - 250) * 2.
    const std::vector<UiBatch>& b = h.frame(at(300, 500));
    check(!b.empty() && b[0].texture == "ui/t.png" && near(b[0].vertices[0].x, 224) && near(b[0].vertices[0].y, 468) &&
              near(b[0].vertices[1].x, 624) && near(b[0].vertices[2].y, 668),
          "canvas transform: origin, scale, position");
    // The radio group's selected rect draws its highlight without a hover.
    bool radio_drawn = false;
    for (const UiBatch& x : b)
        if (x.texture == "ui/s.png" && near(x.vertices[0].x, 224 + 300) && near(x.vertices[0].u, 0.75f)) radio_drawn = true;
    check(radio_drawn, "radio group: selected rect highlighted");
    check(h.gui.hover != nullptr, "the rect under the pointer becomes the hover");

    // A press on the hovered rect selects it; the next tick runs its command.
    h.frame(at(300, 500, true, true));
    check(h.commands.empty(), "a selection waits for the next tick");
    h.frame(at(300, 500, true));
    check(h.commands.size() == 1 && h.commands[0] == "hitA", "selection runs as a game command");
    h.frame(at(300, 500, false, false, true));
    check(h.gui.hover == nullptr, "release clears the hover");

    // Rect b: two commands, one for the script; it becomes its group's selected rect.
    h.commands.clear();
    const float bx = 224 + 250, by = 520;  // inside rect b (texels 100..150 -> 424..524)
    h.frame(at(bx, by));
    h.frame(at(bx, by, true, true));
    h.frame(at(bx, by, true));
    check(h.commands.size() == 2 && h.commands[0] == "hitB" && h.commands[1] == "script fromB",
          "';' commands, 'script:' to handleCommand");
    const std::vector<UiBatch>& b2 = h.frame(at(1900, 1300, false, false, true));
    bool c_drawn = false, b_drawn = false;
    for (const UiBatch& x : b2)
        if (x.texture == "ui/s.png") {
            if (near(x.vertices[0].u, 0.75f)) c_drawn = true;
            if (near(x.vertices[0].u, 0.5f)) b_drawn = true;
        }
    check(b_drawn && !c_drawn, "selecting b moves the radio selection from c");

    // A press away from every rect selects the <outside> command of each box that takes input.
    h.commands.clear();
    h.frame(at(1900, 1300, true, true));
    h.frame(at(1900, 1300, true));
    check(h.commands.size() == 1 && h.commands[0] == "out", "outside command (first box with one)");

    // With a modal box, the others take no input: their rects are not picked and their outside is silent.
    h.frame(at(1900, 1300, false, false, true));
    h.script->handle_command("modal");
    h.commands.clear();
    h.frame(at(300, 500));
    check(h.gui.hover == nullptr, "modal: other boxes are not picked");
    h.frame(at(300, 500, true, true));
    h.frame(at(300, 500, true));
    bool only_mout = !h.commands.empty();
    for (const std::string& c : h.commands)
        if (c != "mout" && c.rfind("script", 0) != 0) only_mout = false;
    check(only_mout, "modal: a press elsewhere reaches only the modal box's outside");
}

// Overlapping boxes: the pointer inside both rects picks the one whose centre is nearest, not the first drawn
// (the modded checkpoint rows overlap, and hovering cp8 used to highlight cp3).
void test_overlapping_picking() {
    Harness h;
    h.files["ui/box.xml"] =
        "<ui texture=\"t.png\"><rect coords=\"0 0 200 100\" cmd=\"hitA\"/></ui>";
    h.files["ui/box2.xml"] =
        "<ui texture=\"t.png\"><rect coords=\"0 0 200 100\" cmd=\"hitB\"/></ui>";
    h.files["ui/main.lua"] = R"(
function init()
  a = mgCreateUi("box.xml")
  mgSetPos(a, 0, 0)
  b = mgCreateUi("box2.xml")
  mgSetPos(b, 100, 0)
end
function draw()
  mgDraw(a)
  mgDraw(b)
end
)";
    h.start("ui/main.lua");
    // (180, 50) is inside a (0..200) and b (100..300); b's centre (200, 50) is nearest, so b selects even
    // though a was drawn first and also contains the point.
    h.frame(at(180, 50));
    h.frame(at(180, 50, true, true));
    h.frame(at(180, 50, true));
    check(h.commands.size() == 1 && h.commands[0] == "hitB", "overlap: nearest centre wins over first drawn");
    // (20, 50) is inside a only (b's rect starts at 100, minus the pick margin).
    h.commands.clear();
    h.frame(at(20, 50));
    h.frame(at(20, 50, true, true));
    h.frame(at(20, 50, true));
    check(h.commands.size() == 1 && h.commands[0] == "hitA", "overlap: left box still picks at its own centre");
}

void test_drag() {
    Harness h;
    h.files["ui/main.lua"] = R"(
function init()
  lc = mgCreateCanvas(4000, 1536)
  mgSetCanvasWindow(lc, 0, 0, 2048, 1536)
  mgSetCanvasMovable(lc, "x")
end
function draw()
  local x, y = mgGetPos(lc)
  mgCommand(string.format("%.6f %.6f", x, y))
end
)";
    h.start("ui/main.lua");
    auto pos = [&](float& x, float& y) {
        x = y = -9999;
        if (!h.commands.empty()) std::sscanf(h.commands.back().c_str(), "%f %f", &x, &y);
    };
    float x, y;
    h.frame(at(1000, 700, true, true));  // grab
    h.frame(at(900, 650, true));         // 100 left (and 50 up: movable "x" only)
    pos(x, y);
    check(near(x, -100) && near(y, 0), "drag follows the pointer along x");
    h.frame(at(1100, 700, true));  // 100 right of the press: past the right edge (0), half of it given
    pos(x, y);
    check(near(x, 50), "rubber band past the window edge");
    h.frame(at(1100, 700, false, false, true));  // release: the drag ends, nothing moves this tick
    pos(x, y);
    check(near(x, 50), "release ends the drag");
    // Coasting: velocity -20 * 0.8 + 150 * 0.2 = 14; p = 64, clamped 0, to 64 * 0.7 = 44.8.
    h.frame(at(1100, 700));
    pos(x, y);
    check(near(x, 44.8f), "coasts with its velocity and settles back inside");
    for (int i = 0; i < 300; ++i) h.frame(at(1100, 700));
    pos(x, y);
    check(std::fabs(x) < 0.01f, "comes to rest at the edge");
}

}  // namespace

void test_menu_turn() {
    // A card turned by mgSetZ narrows by the angle's cosine (the VR menu carousel); on a flat menu it faces
    // forward instead (the phone original's facing checkpoint cards).
    const char* script = R"(
function init()
  img = mgCreateImage("t.png")
  mgSetOrigo(img, "center")
  mgSetPos(img, 1000, 500)
end
function draw()
  mgSetZ(0, 1.2)
  mgDraw(img)
end
)";
    Harness h;
    h.files["ui/main.lua"] = script;
    h.start("ui/main.lua");
    const std::vector<UiBatch>& b = h.frame(at(0, 0));
    const float narrowed = 100.0f * std::cos(1.2f);
    check(!b.empty() && b[0].texture == "ui/t.png", "turned card draws");
    check(near(b[0].vertices[0].x, 1000.0f - narrowed) && near(b[0].vertices[1].x, 1000.0f + narrowed),
          "mgSetZ angle narrows the card");
    Harness f;
    f.flat_menu = true;
    f.files["ui/main.lua"] = script;
    f.start("ui/main.lua");
    const std::vector<UiBatch>& fb = f.frame(at(0, 0));
    check(!fb.empty() && near(fb[0].vertices[0].x, 900.0f) && near(fb[0].vertices[1].x, 1100.0f) &&
              near(fb[0].vertices[0].y, 450.0f) && near(fb[0].vertices[2].y, 550.0f),
          "flat_menu: a turned card faces forward");

    // VR carousel: bx = 1024 + sin(ang)*1300 with mgSetZ((1-cos)*2000, -ang). Flat unwrap moves each card by
    // 1300*(ang-sin(ang)) so equal angle steps stay equally spaced on screen.
    const char* carousel = R"(
function init()
  a = mgCreateImage("t.png")
  b = mgCreateImage("t.png")
  mgSetOrigo(a, "center")
  mgSetOrigo(b, "center")
end
function draw()
  local ang0, ang1 = -0.4, -0.2
  mgSetPos(a, 1024 + math.sin(ang0) * 1300, 768)
  mgSetZ((1 - math.cos(-ang0)) * 2000, -ang0)
  mgDraw(a)
  mgSetPos(b, 1024 + math.sin(ang1) * 1300, 768)
  mgSetZ((1 - math.cos(-ang1)) * 2000, -ang1)
  mgDraw(b)
end
)";
    Harness c;
    c.flat_menu = true;
    c.files["ui/main.lua"] = carousel;
    c.start("ui/main.lua");
    const std::vector<UiBatch>& cb = c.frame(at(0, 0));
    // Same texture merges into one batch: two quads → 12 verts (6 per card).
    check(!cb.empty() && cb[0].vertices.size() >= 12, "flat_menu carousel draws two cards");
    const float mid0 = 0.5f * (cb[0].vertices[0].x + cb[0].vertices[1].x);
    const float mid1 = 0.5f * (cb[0].vertices[6].x + cb[0].vertices[7].x);
    check(near(mid0, 1024.0f + (-0.4f) * 1300.0f) && near(mid1, 1024.0f + (-0.2f) * 1300.0f) &&
              near(mid1 - mid0, 0.2f * 1300.0f),
          "flat_menu: carousel cards sit on equal steps");

    // The same carousel without flat_menu (the VR menu): cards stay at their sin(angle) arc positions,
    // so the steps compress towards the sides, and each card narrows by its turn's cosine.
    Harness v;
    v.files["ui/main.lua"] = carousel;
    v.start("ui/main.lua");
    const std::vector<UiBatch>& vb = v.frame(at(0, 0));
    check(!vb.empty() && vb[0].vertices.size() >= 12, "VR carousel draws two cards");
    const float vmid0 = 0.5f * (vb[0].vertices[0].x + vb[0].vertices[1].x);
    const float vmid1 = 0.5f * (vb[0].vertices[6].x + vb[0].vertices[7].x);
    check(near(vmid0, 1024.0f + std::sin(-0.4f) * 1300.0f) && near(vmid1, 1024.0f + std::sin(-0.2f) * 1300.0f) &&
              near(vb[0].vertices[1].x - vb[0].vertices[0].x, 200.0f * std::cos(0.4f)),
          "VR menu: carousel cards keep arc spacing and foreshorten");
    // True depth: card a (left of centre, ang -0.4, mgSetZ((1-cos)*2000, 0.4)) sits bz toward the viewer, its
    // outer edge closer to the viewer than its inner edge (the cylinder wraps around the eye).
    const float bz = (1.0f - std::cos(0.4f)) * 2000.0f;
    check(near(vb[0].vertices[0].z, bz + 100.0f * std::sin(0.4f)) && near(vb[0].vertices[1].z, bz - 100.0f * std::sin(0.4f)),
          "VR menu: mgSetZ depth and turn put the card on the cylinder in 3D");
    // The centre card of the same carousel (ang 0 would draw at z 0); card a's centre depth is bz.
    check(near(0.5f * (vb[0].vertices[0].z + vb[0].vertices[1].z), bz), "VR menu: card centre depth is bz");
}

void test_depth_picking() {
    // A UI box lifted straight toward the viewer by mgSetZ(500, 0): its vertices keep their GUI x/y at z = 500,
    // and picking projects the rect onto the z = 0 plane from the eye (1024, 768, 2500), so the rect the eye
    // sees is 2500 / (2500 - 500) = 1.25x about that centre: [900,1100] x [450,550] becomes
    // [869,1119] x [370.5,495.5] on the plane. A pointer there (outside the raw rect) must hover.
    Harness h;
    h.files["ui/box.xml"] = "<ui texture=\"t.png\"><rect id=\"a\" coords=\"0 0 200 100\" cmd=\"hit\"/></ui>";
    h.files["ui/main.lua"] = R"(
function init()
  u = mgCreateUi("box.xml")
  mgSetPos(u, 900, 450)
end
function draw()
  mgSetZ(500, 0)
  mgDraw(u)
end
)";
    h.start("ui/main.lua");
    const std::vector<UiBatch>& b = h.frame(at(880, 400));
    check(!b.empty() && near(b[0].vertices[0].z, 500.0f) && near(b[0].vertices[0].x, 900.0f) &&
              near(b[0].vertices[0].y, 450.0f),
          "depth: mgSetZ(500, 0) carries z to the vertices, x/y unchanged");
    check(h.gui.hover != nullptr, "depth picking: rect is picked where the eye sees it projected");
}

void test_fullscreen_color() {
    // mgFullScreenColor (the pause dim, the pain flash) is a head-locked batch: it carries only a colour
    // and must not merge with the GUI-plane batches around it.
    Harness h;
    h.files["ui/main.lua"] = R"(
function init()
  img = mgCreateImage("t.png")
  mgSetPos(img, 100, 100)
end
function draw()
  mgDraw(img)
  mgFullScreenColor(1, 0, 0, 0.5)
  mgFullScreenColor(0, 0, 0, 0)
  mgDraw(img)
end
)";
    h.start("ui/main.lua");
    const std::vector<UiBatch>& b = h.frame(at(0, 0));
    int image_batches = 0, full_batches = 0;
    for (const UiBatch& x : b) {
        if (x.fullscreen) {
            ++full_batches;
            check(x.vertices.size() == 6, "fullscreen batch carries its own vertices");
            check(near(x.vertices[0].color[0], 1.0f) && near(x.vertices[0].color[3], 0.5f),
                  "fullscreen batch keeps the mgFullScreenColor colour");
        } else if (x.texture == "ui/t.png") {
            ++image_batches;
        }
    }
    check(full_batches == 1, "one fullscreen batch (zero alpha draws nothing)");
    check(image_batches == 2, "image batches around it stay separate");
}

void test_misc_bindings() {
    Harness h;
    h.files["ui/main.lua"] = R"(
function init()
  im = mgCreateImage("t.png")
  mgSetScale(im, 4, 4)
end
function draw()
  local x, y = mgGetCheckpointPos(6)
  mgCommand("cp" .. tostring(x) .. "," .. tostring(y))
  mgCameraShake(1.5)
  mgCameraShake(0.5)
  mgSetMode(3)
  local gx, gy = mgGetScreenCoord(10, 20, 0)
  mgCommand("g" .. tostring(gx) .. "," .. tostring(gy))
  mgCommand("sel" .. tostring(mgGetUiSelectionCount(0)) .. ":" .. mgGetUiSelectionInfo(0))
  mgDrawBorder(im)
  mgDrawMenuGrid()
end
)";
    h.start("ui/main.lua");
    const std::vector<UiBatch>& batches = h.frame(at(0, 0));
    check(near(h.shake, 1.5f), "mgCameraShake raises the shake (and never lowers it)");
    check(h.player_mode == 3, "mgSetMode sets the player mode");
    bool saw_cp = false, saw_gui = false, saw_sel = false;
    for (const std::string& c : h.commands) {
        if (c == "cp220,900") saw_cp = true;
        if (c == "g20,40") saw_gui = true;
        if (c == "sel0:") saw_sel = true;
    }
    check(saw_cp, "mgGetCheckpointPos(6) = (220, 900)");
    check(saw_gui, "mgGetScreenCoord goes through worldToGui");
    check(saw_sel, "mgGetUiSelectionCount/Info of a null handle");
    int border_verts = 0;
    bool saw_grid = false;
    for (const UiBatch& b : batches) {
        if (b.texture == "ui/t.png") border_verts += static_cast<int>(b.vertices.size());
        if (b.menu_grid) saw_grid = true;
    }
    // The 200x100 image at scale 4 tiles every 50x25 local units: 4 x 4 tiles, 6 vertices each.
    check(border_verts == 96, "mgDrawBorder tiles the texture over the bounds");
    check(saw_grid, "mgDrawMenuGrid marks a menu-grid batch");
}

int main() {
    test_picking();
    test_overlapping_picking();
    test_drag();
    test_menu_turn();
    test_depth_picking();
    test_fullscreen_color();
    test_misc_bindings();
    if (g_failures) std::printf("%d FAILED\n", g_failures);
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
