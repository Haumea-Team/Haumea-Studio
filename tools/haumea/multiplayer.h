// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>

// Multiplayer editing: editors join a relay session (mprelay.h), run by a hosting
// editor or by haumea-server. Every map element change (objects, vehicles, SA-MP
// elements, removed or changed buildings), textdraws, area removals and radar art
// sync to all, along with each editor's view and selection.
enum MultiplayerState {
	MP_OFF,
	MP_HOSTING,
	MP_CONNECTING,	// connected or connecting, map not received yet
	MP_JOINED,
	MP_LOBBY,	// signed in to a server with rooms, picking one
};
struct MultiplayerJoinRequest
{
	std::string address;
	int port = 7790;
	int kind = 0;	// MP_LOGIN_*: 0 code/single password, 1 account, 2 invite, 3 agent token
	std::string account;
	std::string password;	// code, account password, invite code or agent token
	std::string name;	// shown to others (an account's own name wins)
	std::string room, roomPassword;	// "" for the lobby
	std::string newName, newPassword;	// invite: the account it creates
	std::string owner;	// agent's owner (servers with accounts get it from the token)
};
static const int MP_DEFAULT_PORT = 7790;

int GetMultiplayerState(void);
// port 0: the system picks (see GetMultiplayerPort). openRouterPort: UPnP forward
// (upnp.h). thisComputerOnly: loopback only, for Namaka's background workers.
bool MultiplayerHost(int port, const char *name, std::string *error, bool openRouterPort = true,
	bool thisComputerOnly = false);
// Replaces the open map with the session's, or sends ours into an empty session
// (a new haumea-server's). password: the host's code or haumea-server's password.
bool MultiplayerJoin(const char *address, int port, const char *password, const char *name, std::string *error);
bool MultiplayerJoinWith(const MultiplayerJoinRequest &join, std::string *error);
// "" returns to the lobby; a new room starts with the open map, or empty.
bool MultiplayerEnterRoom(const char *room, const char *roomPassword, bool emptyMap = false);
// Reply arrives in MultiplayerStatusJson's admin_reply.
bool MultiplayerAdmin(int op, const char *a = "", const char *b = "", const char *c = "");
// "" while being requested.
std::string MultiplayerAgentToken(void);
// For the agent bridge (local only): address, port, room, and the code when the server has no accounts.
std::string MultiplayerJoinInfoJson(void);
void MultiplayerLeave(void);
int GetMultiplayerPort(void);
const char *GetMultiplayerCode(void);	// what joining needs, while hosting
int GetMultiplayerPeerCount(void);	// others in the session
void MultiplayerUpdate(void);	// every frame: network and map changes
void MultiplayerOverlay(bool enabled);	// others' cameras and selections
void DrawMultiplayerWindow(bool *open);
std::string MultiplayerStatusJson(void);	// for the agent bridge
// Last changed by someone else: an agent rolling back its own edits leaves it alone.
bool MultiplayerChangedByOthers(const struct ObjectInst *inst);
// Overrides our camera for presence: a background worker's marker shows where it works.
void MultiplayerSetPresencePose(const rw::V3d &camera, const rw::V3d &target);
// Chat; the agent bridge reads replies.
bool MultiplayerSay(const char *text);
std::string MultiplayerChatJson(unsigned int since);
// A relay that keeps maps gets the saved file too.
void MultiplayerMapSaved(const char *path);
// Makes the map at path the session's for everyone (nil: an empty map).
bool MultiplayerLoadForEveryone(const char *path, const char *adminPassword, std::string *error);
bool MultiplayerReplacingMap(void);	// opening a map now doesn't leave the session
