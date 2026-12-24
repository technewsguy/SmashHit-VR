#pragma once

// Everything the tool patches into a modded build's UI scripts: the flat checkpoint grid of a campaign with
// more checkpoints than the vanilla menu's arc, checkpoint numbers past the twelfth, and the Android mode
// menu's crops in overwrite. The vanilla scripts pass through untouched.

#include <string>

namespace sh::modded {

// Flat rows in reading order for the checkpoint buttons (see the definition for the shrinking rule).
void patch_checkpoint_layout(std::string& text);

// The menu/main.lua and hud/main.lua adjustments of a modded campaign (overwrite is the launch mode).
void patch_ui_script(const std::string& path, std::string& text, bool overwrite, bool modded_layout);

// A modded powerup/main.lua whose custom power-up is the crystal doubler (customPu = 2: while the homing
// timer runs, balls gained from a pickup are gained twice more - see powerup/main.lua's examplePowerups).
bool crystal_doubler(const std::string& powerup_script);

}  // namespace sh::modded
