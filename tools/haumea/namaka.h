// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

// Namaka, Haumea's agent companion: a Python MCP server installed from the
// bundled wheel/wheelhouse (<install>/namaka/) into <config>/namaka/venv, which
// editor updates never move. namaka.cpp.

// Not the legacy haumea-agent-alpha/.venv-agent (still works, never updated).
bool NamakaInstalled(void);
// PEP 440 compare (1.0.0.100 > 1.0.0.99), ignoring a +local label.
bool NamakaUpdateAvailable(void);
// After an editor update, when installed and outdated: reinstalls in the
// background into a fresh venv, swapped in only on success. Waits behind a
// running Install/Repair.
void NamakaUpdateAfterEditorUpdate(void);

// Installed, "Let Namaka connect" on, and not a test or script run. The bridge
// then opens NamakaDefaultSocketPath() (agentbridge.cpp).
bool NamakaShouldListen(void);
bool NamakaListenEnabled(void);	// on by default
void SetNamakaListenEnabled(bool on);	// from the next start
// ~/.cache/haumea-agent.sock, haumea_ipc's default too, so MCP clients need no
// env; HAUMEA_NAMAKA_SOCKET overrides (tests). Creates ~/.cache (0700) if missing.
std::string NamakaDefaultSocketPath(void);
void NamakaListenSwitch(void);	// for Preferences too

void DrawNamakaWindow(bool *open);
