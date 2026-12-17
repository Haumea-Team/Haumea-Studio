// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

// Workspaces, their maps and the game folder; at launch and File > Switch Workspace.

// Not for tests, scripts, the agent, --open, or with auto-open of the last workspace.
bool StartScreenWantedAtLaunch(void);
void ShowStartScreen(void);
bool StartScreenOpen(void);
// Inside an ImGui frame. Before the game loads it is the setup window
// (Continue loads the game); after, a modal over the editor.
void DrawStartScreen(bool gameLoaded);

// Explorer, Finder or xdg-open.
void OpenInFileManager(const std::string &path);
