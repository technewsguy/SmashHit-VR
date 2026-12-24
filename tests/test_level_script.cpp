// mgBodyDecal: the obstacle script's draw() records world-space sprites for the decal pass.
// Synthetic scripts only; no game data.

#include "script/level_script.hpp"

#include "core/rand48.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    std::printf("%-64s %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_failures;
}

bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

struct Harness {
    sh::Rand48 rng{0};
    sh::script::ScriptLevel level;
    sh::phys::World world;
    sh::phys::RigidBody body{world};
    sh::script::ObstacleState state;
    std::string chunk;

    Harness() { body.set_transform({1, 2, 3}, {0, 0, 0, 1}); }

    auto reader() {
        return [this](const std::string& path) -> std::optional<std::string> {
            if (path == "test") return chunk;
            return std::string();
        };
    }

    // The draw() under test: one good decal (on the body) and one with a null body.
    void use_boss_draw() {
        chunk = "function draw()\n  mgBodyDecal(" + std::to_string(level.handles.add(&body)) +
                ", 17, 2.5, 2.5, 0, 0, 0.8, 0, 0, 0)\n  mgBodyDecal(0, 6, 1, 1, 0, 0, 0, 0, 0, 0)\nend\n";
    }
};

void test_body_decal() {
    Harness h;
    h.use_boss_draw();
    sh::script::ScriptObstacle ob;
    ob.id = &ob;
    ob.state = &h.state;
    sh::script::LevelScript script(h.rng, {}, false, 0, &h.level, ob);
    if (!script.load("test", h.reader(), false)) check(false, "script loads");
    script.draw();
    check(h.state.decals.size() == 1, "draw records one decal (null body ignored)");
    if (h.state.decals.empty()) return;
    const sh::script::BodyDecal& d = h.state.decals.front();
    check(d.cell == 17, "decal cell kept");
    check(near(d.size[0], 2.5f) && near(d.size[1], 2.5f), "decal size kept");
    check(near(d.pos.x, 1.0f) && near(d.pos.y, 2.0f) && near(d.pos.z, 3.8f), "decal at body * local");
    check(near(d.rot.x, 0.0f) && near(d.rot.y, 0.0f) && near(d.rot.z, 0.0f) && near(d.rot.w, 1.0f),
          "decal orientation follows the body");
}

void test_body_decal_rotated() {
    Harness h;
    h.body.set_transform({0, 0, 0}, sh::phys::axis_angle({0, 0, 1}, 1.5707964f));
    h.use_boss_draw();
    sh::script::ScriptObstacle ob;
    ob.id = &ob;
    ob.state = &h.state;
    sh::script::LevelScript script(h.rng, {}, false, 0, &h.level, ob);
    if (!script.load("test", h.reader(), false)) check(false, "rotated script loads");
    script.draw();
    check(h.state.decals.size() == 1, "rotated body records one decal");
    if (h.state.decals.empty()) return;
    // Local (0, 0, 0.8) is on the rotation axis: position unchanged.
    const sh::script::BodyDecal& d = h.state.decals.front();
    check(near(d.pos.x, 0.0f) && near(d.pos.y, 0.0f) && near(d.pos.z, 0.8f), "decal position rotates with the body");
}

void test_no_draw_no_decals() {
    Harness h;
    h.chunk = "function tick() end\n";
    sh::script::ScriptObstacle ob;
    ob.id = &ob;
    ob.state = &h.state;
    sh::script::LevelScript script(h.rng, {}, false, 0, &h.level, ob);
    auto read = [&h](const std::string& path) -> std::optional<std::string> {
        if (path == "test") return h.chunk;
        return std::string();
    };
    if (!script.load("test", read, false)) check(false, "script without draw loads");
    script.draw();
    check(h.state.decals.empty(), "no draw() means no decals");
}

void test_button_up() {
    // mgIsButtonUp(b) is true while the button is not down; mgIsButtonUp(b, true) only on the release frame.
    struct Case {
        bool down, was_down, edge, expect_decal;
    };
    const Case cases[] = {{false, false, false, true},  {false, false, true, false}, {false, true, true, true},
                          {true, true, false, false},   {true, false, true, false}};
    for (const Case& c : cases) {
        Harness h;
        std::unique_ptr<sh::phys::ButtonEntity> button;
        h.level.create_button =
            [&button](sh::phys::Vec3, std::vector<sh::phys::Entity*>* /*list*/, const void* /*owner*/) {
                button = std::make_unique<sh::phys::ButtonEntity>();
                return button.get();
            };
        const std::string body = std::to_string(h.level.handles.add(&h.body));
        h.chunk = "b = 0\nfunction init() b = mgCreateButton(0, 0, 0) end\nfunction tick()\n  if mgIsButtonUp(b" +
                  std::string(c.edge ? ", true" : "") + ") then mgBodyDecal(" + body +
                  ", 1, 1, 1, 0, 0, 0, 0, 0, 0) end\nend\n";
        sh::script::ScriptObstacle ob;
        ob.id = &ob;
        ob.state = &h.state;
        sh::script::LevelScript script(h.rng, {}, false, 0, &h.level, ob);
        if (!script.load("test", h.reader(), false) || !button) {
            check(false, "button script loads and creates a button");
            continue;
        }
        button->down = c.down;
        button->was_down = c.was_down;
        script.tick(0);
        char what[96];
        std::snprintf(what, sizeof what, "mgIsButtonUp(down=%d was=%d edge=%d)", c.down, c.was_down, c.edge);
        check((h.state.decals.size() == 1) == c.expect_decal, what);
        check(script.stub_calls().count("mgIsButtonUp") == 0, "mgIsButtonUp is not a stub");
    }
}

void test_power_up() {
    Harness h;
    std::string type;
    sh::phys::Vec3 pos{};
    std::vector<sh::phys::Entity*>* list = nullptr;
    const void* owner = nullptr;
    int calls = 0;
    h.level.create_powerup = [&](const std::string& t, sh::phys::Vec3 p, std::vector<sh::phys::Entity*>* l,
                                 const void* o) {
        type = t, pos = p, list = l, owner = o, ++calls;
    };
    h.chunk = "function tick() mgPowerUp(\"balls\", 1, 2, 3) end\n";
    std::vector<sh::phys::Entity*> entities;
    sh::script::ScriptObstacle ob;
    ob.id = &ob;
    ob.entities = &entities;
    ob.state = &h.state;
    sh::script::LevelScript script(h.rng, {}, false, 0, &h.level, ob);
    if (!script.load("test", h.reader(), false)) check(false, "powerup script loads");
    script.tick(0);
    check(calls == 1, "mgPowerUp calls create_powerup once");
    check(type == "balls", "mgPowerUp type from the first argument");
    check(near(pos.x, 1.0f) && near(pos.y, 2.0f) && near(pos.z, 3.0f), "mgPowerUp position from x, y, z");
    check(list == &entities && owner == &ob, "mgPowerUp owned by the script's obstacle");
    check(script.stub_calls().count("mgPowerUp") == 0, "mgPowerUp is not a stub");
}

void test_multistar_kn() {
    // A modded build's crystal: mgScore, then its knDb* achievement counter, then mgClear. The kn* calls must
    // not error mid-tick, or the crystal never clears and its balls are never awarded.
    Harness h;
    h.level.time = 42.0f;
    int clears = 0;
    h.level.on_clear = [&clears](sh::script::ObstacleState&, const void*) { ++clears; };
    h.level.read_asset = [&h](const std::string& path) -> std::optional<std::string> {
        if (path == "shared.lua") return std::string("function broken() return true end\n");
        if (path == "test") return h.chunk;
        return std::string();
    };
    h.chunk =
        "function tick()\n"
        "  knInclude(\"shared.lua\")\n"
        "  if broken() then\n"
        "    mgScore(10, 0, 0, 0)\n"
        "    knDbSet(\"acCheck.multiStar\", tonumber(knDbGet(\"acCheck.multiStar\")) + 1)\n"
        "    mgClear()\n"
        "  end\n"
        "end\n";
    sh::script::ScriptObstacle ob;
    ob.id = &ob;
    ob.state = &h.state;
    sh::script::LevelScript script(h.rng, {}, false, 0, &h.level, ob);
    if (!script.load("test", h.level.read_asset, false)) {
        check(false, "multistar script loads");
        return;
    }
    script.tick(0);
    check(h.state.score == 10, "multistar crystal scores its balls");
    check(h.state.cleared == 42.0f && clears == 1, "multistar crystal clears after the knDb* counter");
    check(h.level.db["acCheck.multiStar"] == 1.0, "knDb* counter kept the broken multistar");
}

}  // namespace

int main() {
    test_body_decal();
    test_body_decal_rotated();
    test_no_draw_no_decals();
    test_button_up();
    test_power_up();
    test_multistar_kn();
    if (g_failures) std::printf("%d FAILED\n", g_failures);
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
