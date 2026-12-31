// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

// Client Screens (Game > Client Screens): what a script shows on a player's
// screen with one call: dialogs (ShowPlayerDialog), GTA menus (CreateMenu),
// game text (GameTextForPlayer), chat messages (SendClientMessage) and chat
// bubbles (SetPlayerChatBubble). Each is designed with a preview laid out by
// the client's own rules, checked against its limits, and becomes Pawn. They
// are kept in the config folder, so they are there again after a restart.

void DrawClientScreensWindow(bool *open);
