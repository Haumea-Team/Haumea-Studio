// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>

// The user's shell on a PTY (ConPTY on Windows), parsed by libvterm. Agnostic
// of what runs in it. Keeps running while the panel is closed; ends with the editor.

// Call every frame, open or not. folder: where a new shell starts, "" for home.
void DrawTerminalWindow(bool *open, const char *folder);

// One line per row (UI scripts).
std::string TerminalScreenText(void);
