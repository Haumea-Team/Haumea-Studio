// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdio.h>
#include <string>

// Checks GitHub Releases for this channel, shows a banner (never a modal),
// downloads and verifies in the background, installs at next start (only the
// manifest's files). The previous version is kept for Help > Roll back.

// --update-check / --update-install / --update-rollback (for tests, no window):
// the exit code, or -1 when none is given.
int UpdaterCommandLine(int argc, char **argv);

// At startup, before any window: install a staged update and relaunch (no return then).
void UpdaterInstallStaged(void);

// After the window is up, when allowed.
void UpdaterCheckForUpdate(void);
void UpdaterCheckNow(void);
// Every frame: banner and What's new.
void UpdaterDrawGui(void);
// Something to show, and the same text and buttons in the caller's layout (start screen).
bool UpdaterHasNews(void);
void UpdaterDrawInline(void);
// What's new was toggled: draw the notes body in the caller's layout.
bool UpdaterWhatsNewRequested(void);
void UpdaterDrawWhatsNewInline(void);
void UpdaterHelpMenuItems(void);
void UpdaterPreferences(void);

// settings.cfg: true when the key was the updater's.
bool UpdaterParseSetting(const char *key, const char *value);
void UpdaterWriteSettings(FILE *f);

// The way updates are fetched (curl on Linux/macOS, WinHTTP on Windows).
// Blocks: call from a worker thread.
bool HttpDownload(const std::string &url, const std::string &outPath, std::string *error);
