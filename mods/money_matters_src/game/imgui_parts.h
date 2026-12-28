// Which parts of Dear ImGui the DLL leaves out, on top of the loader's own settings. It draws in the game's ImGui context, so
// only switches that keep every struct as it is may stand here (IMGUI_DISABLE_OBSOLETE_FUNCTIONS does not: ImGuiIO gets shorter).
#pragma once
#include "imconfig_game.h"
#define IMGUI_DISABLE_FILE_FUNCTIONS                     // no reading or writing of files, no text to a console
#define IMGUI_DISABLE_DEFAULT_FONT                       // the fonts are the game's
#define IMGUI_DISABLE_DEBUG_TOOLS                        // the programmer's windows, picker and log
