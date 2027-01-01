// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Client Screens, an editor of its own beside Map, TextDraws and Code: what a
// script shows on a player's screen with one call: dialogs (ShowPlayerDialog),
// GTA menus (CreateMenu), game text (GameTextForPlayer), chat messages
// (SendClientMessage) and chat bubbles (SetPlayerChatBubble). Each is designed
// with a preview laid out by the client's own rules, checked against its
// limits, and becomes Pawn. They are kept in the config folder, so they are
// there again after a restart.

enum ClientScreensCommand
{
	CLIENT_SCREENS_ADD,	// + the kind, below ClientScreenKinds()
	CLIENT_SCREENS_DUPLICATE = 100,
	CLIENT_SCREENS_REMOVE,
	CLIENT_SCREENS_UNDO,
	CLIENT_SCREENS_REDO,
	CLIENT_SCREENS_COPY_PAWN,
	CLIENT_SCREENS_SAVE_PAWN,	// asks where
};

int ClientScreenKinds(void);
const char *ClientScreenKindName(int kind);	// in English, for _()
bool ClientScreensCan(int command);
void ClientScreensDo(int command);

// The whole page, under the ribbon.
void DrawClientScreens(void);
// Saves what isn't yet: outside the editor and before quitting.
void ClientScreensFlush(void);
