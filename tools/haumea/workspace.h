// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <vector>

// The game folder (GTA SA) is only read; the workspace is the SA-MP/open.mp
// server being mapped; settings and editor data live in the config folder
// (~/.config/haumea, %APPDATA%\Haumea).

// Reads --game/--workspace, saved settings and the old drop-in layout, and
// moves <GTA>/haumea_data to the config folder once. Call first.
void InitWorkspace(void);

const char *GetSuggestedGameDir(void); // chosen/saved path even when it needs repair
const char *GetGameDir(void);	// absolute; empty until one is chosen
const char *GetWorkspaceDir(void);	// absolute; empty when none is set
const char *GetConfigDir(void);	// absolute, created on demand

// Case-corrected like the game's loader. Absolute paths pass through.
std::string GamePath(const char *relative);
bool GamePath(const char *relative, char *dst, size_t size);
// No case correction; "" without a workspace.
std::string WorkspacePath(const char *relative);
// A default folder for file dialogs: workspace/relative if it exists, else the
// workspace, else "".
std::string WorkspaceDefaultDir(const char *relative);
// Haumea never writes to the game folder.
bool IsInGameDir(const char *path);

bool CheckGameDir(const char *dir, std::string *problem);
// A server folder has gamemodes/, filterscripts/, scriptfiles/ or a server
// executable. Only a warning: any folder can be the workspace.
bool CheckWorkspaceDir(const char *dir, std::string *warning);

// The game folder is loaded once, so a change applies after a restart.
bool SetGameDir(const char *dir, std::string *problem);
void SetWorkspaceDir(const char *dir);	// nil or "" for none
const std::vector<std::string> &GetRecentWorkspaces(void);	// last opened first
// lastOpened 0 is unknown (older build). Pinned first; pinned never drop off.
struct RecentWorkspace { std::string path; long long lastOpened; bool pinned; };
std::vector<RecentWorkspace> GetRecentWorkspaceList(void);
void PinRecentWorkspace(const char *path, bool pinned);
void RemoveRecentWorkspace(const char *path);
bool GetOpenLastWorkspace(void);
void SetOpenLastWorkspace(bool open);

// --pawn-roundtrip and --no-save-settings read settings but never write them
// (settings, recent maps, window state, autosaves, workspace).
bool SettingsAreReadOnly(void);
// --background: a hidden editor an agent drives (agentbridge.cpp).
bool IsBackgroundWorker(void);
// SettingsAreReadOnly, --ui-script, or HAUMEA_TEST_XVFB=1: no update check,
// telemetry, Namaka listening or start screen, whatever the environment says.
bool IsAutomatedRun(void);

// Linux dialogs need zenity or kdialog; without either, toasts and returns
// false. Always true elsewhere.
bool FileDialogAvailable(void);
bool PickFolderDialog(char *dst, size_t size, const char *title, const char *startDir);
// extensions like "png bmp tga", filter named kind ("Images"); false when cancelled.
bool PickFileDialog(char *dst, size_t size, const char *title, const char *kind, const char *extensions);

// True while no valid game folder is known; startscreen.cpp asks for one and
// calls FinishWorkspaceSetup.
bool WorkspaceSetupNeeded(void);
void FinishWorkspaceSetup(const char *game, const char *workspace);
// Returns true when the game folder changed and a restart is needed.
bool uiWorkspaceSettings(void);
