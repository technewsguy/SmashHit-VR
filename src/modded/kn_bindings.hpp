#pragma once

// The kn* natives of a modded build (Smash Hit 2's fork): its obstacle and HUD scripts call knDbGet/knDbSet
// counters, knInclude shared Lua, and ball/streak helpers the original never had. Without them a chunk errors
// mid-tick (its multistar crystals score, then never clear). Kept apart from the stock mg* bindings: everything
// modded-build-specific lives in this file pair.

#include "script/script_host.hpp"

#include <map>
#include <string>

namespace sh::ui {
struct UiEnv;
}

namespace sh::script {

struct ScriptLevel;

// The level hosts' kn* surface, added to a LevelScript's binding map: counters shared by the level's scripts
// (ScriptLevel::db), knInclude executing an asset chunk in the calling script's state, ball/streak readers over
// the level properties, and no-op setters (no streak setter, level-score entry point or noclip of our own).
void register_kn_level_bindings(std::map<std::string, ScriptHost::Fn>& fns, ScriptLevel& level, ScriptHost& host);

// The UI hosts' kn* surface, registered on the host directly: knInclude over the UI environment's asset reader,
// counters in the script's own store, ball/streak readers over the UI properties, and no-op setters (no streak
// setter or level-score entry point of our own, as on the level hosts).
void register_kn_ui_bindings(ScriptHost& host, const ui::UiEnv& env, std::map<std::string, double>& db);

}  // namespace sh::script
