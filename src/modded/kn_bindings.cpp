#include "modded/kn_bindings.hpp"

#include "core/qi_string.hpp"
#include "script/level_script.hpp"
#include "ui/ui_script.hpp"

#include <cstdlib>

namespace sh::script {

void register_kn_level_bindings(std::map<std::string, ScriptHost::Fn>& fns, ScriptLevel& level, ScriptHost& host) {
    fns["knDbGet"] = [&level](const ScriptArgs& a, ScriptRet& r) {
        const auto it = level.db.find(a.as_string(0));
        r.add_float(it == level.db.end() ? 0.0f : static_cast<float>(it->second));
    };
    fns["knDbSet"] = [&level](const ScriptArgs& a, ScriptRet&) { level.db[a.as_string(0)] = a.as_float(1); };
    fns["knDbHas"] = [&level](const ScriptArgs& a, ScriptRet& r) { r.add_bool(level.db.contains(a.as_string(0))); };
    fns["knInclude"] = [&level, &host](const ScriptArgs& a, ScriptRet&) {
        if (level.read_asset) {
            if (const auto text = level.read_asset(a.as_string(0))) host.load(a.as_string(0), *text);
        }
    };
    fns["knGetBalls"] = [&level](const ScriptArgs&, ScriptRet& r) {
        r.add_float(to_float(level.get_property ? level.get_property("level.ballcount") : std::string()));
    };
    fns["knGetStreak"] = [&level](const ScriptArgs&, ScriptRet& r) {
        std::string v = level.get_property ? level.get_property("level.streak") : std::string();
        if (v.empty() && level.get_property) v = level.get_property("player.streak");
        r.add_float(to_float(v));
    };
    fns["knSetStreak"] = [](const ScriptArgs&, ScriptRet&) {};     // no streak setter of our own (yet)
    fns["knLevelAddScore"] = [](const ScriptArgs&, ScriptRet&) {};  // no level-score entry point of our own (yet)
    fns["knSetNoclip"] = [](const ScriptArgs&, ScriptRet&) {};     // no noclip of our own
}

void register_kn_ui_bindings(ScriptHost& host, const ui::UiEnv& env, std::map<std::string, double>& db) {
    const auto reg = [&host](const char* name, ScriptHost::Fn fn) { host.register_function(name, std::move(fn)); };
    reg("knInclude", [&env, &host](const ScriptArgs& a, ScriptRet&) {
        if (env.read_text) {
            if (const auto text = env.read_text(a.as_string(0))) host.load(a.as_string(0), *text);
        }
    });
    reg("knDbGet", [&db](const ScriptArgs& a, ScriptRet& r) {
        const auto it = db.find(a.as_string(0));
        r.add_float(it == db.end() ? 0.0f : static_cast<float>(it->second));
    });
    reg("knDbSet", [&db](const ScriptArgs& a, ScriptRet&) { db[a.as_string(0)] = a.as_float(1); });
    reg("knDbHas", [&db](const ScriptArgs& a, ScriptRet& r) { r.add_bool(db.contains(a.as_string(0))); });
    reg("knGetBalls", [&env](const ScriptArgs&, ScriptRet& r) {
        r.add_float(env.get_property ? std::strtof(env.get_property("level.ballcount").c_str(), nullptr) : 0.0f);
    });
    reg("knGetStreak", [&env](const ScriptArgs&, ScriptRet& r) {
        r.add_float(env.get_property ? std::strtof(env.get_property("level.streak").c_str(), nullptr) : 0.0f);
    });
    reg("knSetStreak", [](const ScriptArgs&, ScriptRet&) {});      // no streak setter of our own (yet)
    reg("knLevelAddScore", [](const ScriptArgs&, ScriptRet&) {});  // no level-score entry point of our own (yet)
    reg("knSetNoclip", [](const ScriptArgs&, ScriptRet&) {});
}

}  // namespace sh::script
