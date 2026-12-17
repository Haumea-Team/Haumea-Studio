// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdio.h>
#include <string>

// Keycast: overlay of keys and mouse buttons received (for tutorials and
// recordings) plus Namaka's actions. While a text field has focus only
// shortcut chords show, so typed text never lands in a recording.

// text: already translated, no "Namaka:" prefix. A call with the same key (or
// text, if no key) within 1.5 s replaces that line and restarts its fade.
void KeycastAgentAction(const char *text, const char *key = nullptr);

// Once per frame while building the UI: reads input and draws.
void KeycastFrame(void);

bool KeycastEnabled(void);
void KeycastSetEnabled(bool on);

// Lines currently shown, as drawn (UI scripts).
std::string KeycastShownText(void);

bool KeycastLoadSetting(const char *key, const char *value);	// false: not a keycast setting
void KeycastSaveSettings(FILE *f);
bool KeycastPreferences(void);	// Preferences > General; true when a setting changed
