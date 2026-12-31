// The colors of the player's choice, from the mod Dark Mode to all of our mods. FROZEN: never change or move a field, new ones go at the end and are read only
// when size says they are there. No ImGui, no imports, no files: plain numbers that the look of a menu (t7_look.h) reads in each frame.
//
// Dark Mode owns one Palette, for as long as the game runs, and hands its address out through t7keys::Mod::palette. It changes it only on the game's main
// thread, between two frames, so a whole frame has one look. Without Dark Mode there is no Palette: then the look has its own dark gray.
#pragma once
#include <cstdint>
namespace t7 {
struct Palette {
    uint32_t size;                     // sizeof(Palette) of the one who made it
    uint32_t serial;                   // one more with each change: who keeps something worked out of these colors does that anew when it differs
    uint32_t on;                       // 0: the player switched Dark Mode off. Take your own dark gray, as if it was not there
    // All colors as IM_COL32 (red in the lowest byte), solid. Every text color below is at least 4.5 to 1 on top, bottom, raised and hover
    uint32_t top, bottom;              // the sheet of a window, from its upper to its lower edge. The same two for a single color
    uint32_t raised, hover;            // buttons, fields and rows, and the same under the mouse
    uint32_t line;                     // borders and rules
    uint32_t text, dim;                // words, and small or less important words
    uint32_t accent, on_accent;        // what is picked or switched on, and the words on it
    uint32_t good, warn, bad;          // green, amber and red words that suit the sheet
};
// A window with colors of its own that Dark Mode must leave alone (all that t7_look.h draws) says so: ImGui::GetWindowDrawList()->Flags |= kOwnColors right after
// Begin, also for tooltips and popups. Its child windows follow it. The game's Dear ImGui clears the flag in each frame and never looks at it
constexpr int kOwnColors = 1 << 27;
}  // namespace t7
