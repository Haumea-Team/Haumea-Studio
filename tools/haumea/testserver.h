// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <vector>

// Test in game: a private open.mp server under Haumea's config folder, set up
// from the workspace server or a package (folder, Linux .tar.gz, Windows .zip).
// The user's own server is never written to.

// Exports the map (unsaved changes included), writes and compiles a test
// gamemode, then starts the server, or reloads it if running.
void TestServerRunMap(int pawnFormat);
void TestServerStop(void);
void TestServerRestart(void);
bool TestServerIsRunning(void);
// SA-MP client via the game folder's wine prefix (native on Windows).
void TestServerLaunchGame(void);

// Per frame: reads server and compiler output, keeps /tp's camera file.
void TestServerUpdate(void);
// Call once on quit.
void TestServerShutdown(void);

// For the agent: state ("idle", "compiling", "running"), status line, compiler
// diagnostics ("file:line: text") and the log's last lines (all if logLines is 0).
struct TestServerReport {
	std::string state, status, source;
	std::vector<std::string> compiler, log;
	int port;
};
void TestServerGetReport(TestServerReport *report, int logLines);

// The panel and the Preferences section.
void TestServerWindow(bool *open, int pawnFormat);
void TestServerPreferences(void);
