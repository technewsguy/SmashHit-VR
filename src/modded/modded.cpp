#include "modded/modded.hpp"

namespace sh::modded {
namespace {

void patch(std::string& text, const std::string& from, const std::string& to) {
    if (const size_t at = text.find(from); at != std::string::npos) text.replace(at, from.size(), to);
}

}  // namespace

// Modded campaigns only (more checkpoints than the vanilla 13-button menu): lay the checkpoint buttons out
// as flat rows in reading order on desktop. Each row fills the screen width before the next starts; when
// the rows no longer fit between the logo and the bottom pills (sound/credits/score), the buttons (and the
// row spacing) shrink uniformly until they do. Vanilla campaigns keep the original arc untouched. The count
// laid out is bestCheckpoint itself: the loop draws buttons 1..bestCheckpoint and breaks on the first
// unreached checkpoint, so bestCheckpoint + 1 would leave the last row (or a lone start button) half a cell
// off centre.
void patch_checkpoint_layout(std::string& text) {
    patch(text, "\tfor i=1,levelCount do\r\n\t\tx = (i-1)*680",
          "\ttotal = math.min(levelCount, bestCheckpoint)\r\n"
          "\tcellW, cellH = 264, 225\r\n\tavailW = 1768\r\n"
          "\tlogoBot = top + 620\r\n\tpillTop = bottom - 700\r\n\tgs = 1\r\n"
          "\tlocal band1 = (pillTop - 192) - (logoBot + 192)\r\n"
          "\tlocal rows0 = math.ceil(total / 7)\r\n"
          "\tif rows0 > 1 and (rows0 - 1) * cellH > band1 then gs = math.sqrt(availW * math.max(band1, 120) / (total * cellW * cellH)) end\r\n"
          "\tcols = math.min(total, math.floor(availW / (cellW * gs)) + 1)\r\n"
          "\trows = math.ceil(total / cols)\r\n"
          "\tfor pass = 1, 4 do\r\n"
          "\t\ttopC = logoBot + 192 * gs\r\n\t\tbotC = pillTop - 192 * gs\r\n"
          "\t\tlocal need = rows > 1 and (rows - 1) * cellH * gs or 0\r\n"
          "\t\tlocal have = botC - topC\r\n"
          "\t\tif rows <= 1 or need <= have then break end\r\n"
          "\t\tlocal f = have > 0 and have / need or 0.5\r\n"
          "\t\tif f > 0.9 then f = 0.9 end\r\n\t\tgs = gs * f\r\n"
          "\t\tcols = math.min(total, math.floor(availW / (cellW * gs)) + 1)\r\n"
          "\t\trows = math.ceil(total / cols)\r\n\tend\r\n"
          "\tspacingX = cellW * gs\r\n\tspacingY = cellH * gs\r\n"
          "\tif rows > 1 then spacingY = math.min(spacingY, (botC - topC) / (rows - 1)) end\r\n"
          "\tfirstY = (topC + botC - (rows - 1) * spacingY) * 0.5\r\n"
          "\tfor i=1,levelCount do\r\n\t\tx = (i-1)*680");
    const std::string block =
        "\t\tbx = 1024 + math.sin(ang) * 1300\r\n\t\tby = 768\r\n\t\tbz = (1-math.cos(-ang)) * 2000 + 0\r\n\t\tmgSetPos(buttons[i], "
        "bx, by)\r\n\r\n\t\tmgSetZ(bz, -ang)";
    const std::string wrapped =
        "\t\tbx = 1024 + math.sin(ang) * 1300\r\n\t\tby = 768\r\n\t\tbz = (1-math.cos(-ang)) * 2000 + 0\r\n"
        "\t\tlocal slot = i - 1\r\n\t\tlocal row = math.floor(slot / cols)\r\n"
        "\t\tlocal inRow = math.max(1, math.min(cols, total - row * cols))\r\n"
        "\t\tbx = 1024 + ((slot % cols) - (inRow - 1) * 0.5) * spacingX\r\n"
        "\t\tby = firstY + row * spacingY\r\n\t\tbz = 0\r\n"
        "\t\tmgSetPos(buttons[i], bx, by)\r\n\t\tmgSetScale(buttons[i], gs, gs)\r\n\r\n\t\tmgSetZ(bz, 0)";
    patch(text, block, wrapped);
    patch(text, "mgSetPos(buttonText, bx-20, by-35)", "mgSetPos(buttonText, bx-20*gs, by-35*gs)");
    patch(text, "mgSetScale(buttonText, 1, 1)", "mgSetScale(buttonText, gs, gs)");
}

void patch_ui_script(const std::string& path, std::string& text, bool overwrite, bool modded_layout) {
    if (path == "menu/main.lua") {
        // Checkpoint numbers past the twelfth (a build with more levels than the VR one) are numbers too,
        // not the endless ";" - only the last level (levelCount-1, the endless button's) keeps it. The
        // menu lays out one button per checkpoint button the build ships (game.levelcount).
        patch(text, "cp < 12", "cp < 9999"), patch(text, "lvl < 12", "lvl < levelCount - 1"),
            patch(text, "lvl < 22", "lvl < levelCount - 1");
        // The game-over dialog's continue checkpoint: capped at the endless button (levelCount - 1), not at
        // the VR build's twelfth, so a modded campaign continues from its own checkpoint.
        patch(text, "if cp > 12 then cp = 12 end", "if cp > levelCount - 1 then cp = levelCount - 1 end");
        patch(text, "if cp == 12 then", "if cp == levelCount - 1 then");
        // bestCheckpoint centres the arc/grid on the drawn buttons: the draw loop breaks on the first
        // unreached checkpoint, so stop the scan there too. Records with data past a gap (a checkpoint
        // played out of order, another build's save) must not pull the row off centre.
        patch(text, "\t\t\tbestCheckpoint = i\r\n\t\tend", "\t\t\tbestCheckpoint = i\r\n\t\telse break end");
        patch(text, "levelCount = 13", "levelCount = tonumber(mgGet(\"game.levelcount\")) or 13");
        // Overwrite: the mode cards and button come from Android (6 modes on a bigger sheet); the VR
        // script's crops, selection loop and unscaled placement are VR sheet geometry, so retarget them.
        if (overwrite) {
            patch(text, "mgSetPos(modeMenu, centerX, centerY)",
                  "mgSetPos(modeMenu, centerX, centerY)\n\tmgSetScale(modeMenu, 0.75, 0.75)");
            patch(text, "mgSetPos(modeButton, left+50, bottom-155)",
                  "mgSetPos(modeButton, left+50, bottom-155)\n\tmgSetScale(modeButton, 0.75, 0.75)");
            patch(text, "for i=0,3 do", "for i=0,5 do");
            patch(text, "mgSetCrop(modeButton, 0, 0, 450, 100)", "mgSetCrop(modeButton, 0, 0, 580, 134)");
            patch(text, "mgSetCrop(modeButton, 0, 100, 450, 200)", "mgSetCrop(modeButton, 0, 135, 580, 268)");
            patch(text, "mgSetCrop(modeButton, 0, 200, 450, 300)", "mgSetCrop(modeButton, 0, 269, 580, 403)");
            patch(text, "else mgSetCrop(modeButton, 0, 300, 450, 400)",
                  "elseif mode == 4 then mgSetCrop(modeButton, 0, 539, 580, 673) elseif mode == 5 then "
                  "mgSetCrop(modeButton, 0, 674, 580, 808) else mgSetCrop(modeButton, 0, 404, 580, 538)");
        }
        // Modded campaigns lay out in rows (see patch_checkpoint_layout); vanilla (13 buttons, 15 campaign
        // levels with the three endless repeats) keeps the arc.
        if (modded_layout) patch_checkpoint_layout(text);
    } else if (path == "hud/main.lua") {
        // The checkpoint banner's number: past the last numbered checkpoint only the endless button
        // (levelCount - 1) keeps the endless glyph - vanilla's checkpoint 12 included.
        patch(text, "cp < 12", "cp < tonumber(mgGet(\"game.levelcount\")) - 1");
    }
}

bool crystal_doubler(const std::string& powerup_script) {
    return powerup_script.find("customPu = 2") != std::string::npos;
}

}  // namespace sh::modded
