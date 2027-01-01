// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>

// Autosaves that keep only what changed since the map was last written whole.
// A ".changes" file in the autosave folder names its base, a copy of that
// whole map (its .pwn and .xml) in the "base" folder next to it.

// The scene is what pawnPath and its .xml hold: just opened, or just written.
// Without an .xml that belongs to it there is no base, and the next autosave
// is a whole one.
void AutosaveSetBase(const char *pawnPath);
void AutosaveClearBase(void);

// Writes what changed since the base. False when there is no base to build on
// or it couldn't be written: write the whole map instead.
bool AutosaveWriteChanges(const std::string &path, int *numChanged);

bool IsAutosaveChanges(const std::string &path);
// The whole map a .changes file stands for, written as pawnPath and its .xml.
bool AutosaveRebuild(const std::string &path, const std::string &pawnPath, std::string *error);
// Removes the copies in the base folder no .changes file in dir needs.
void AutosaveRemoveUnusedBases(const std::string &dir);
