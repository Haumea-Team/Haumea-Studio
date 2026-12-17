// SPDX-License-Identifier: GPL-2.0-or-later
// Multiplayer relay (mpprotocol.h): holds one map session and orders every change.
// Run by a hosting editor (File > Multiplayer) or standalone by haumea-server;
// every editor, Namaka included, joins the same way. No game or window needed.
#pragma once
#include <string>

struct MpRelayOptions
{
	int port = 7790;	// 0: the system picks (see MpRelayPort)
	const char *bindAddress = "";	// "" for every interface, IPv6 and IPv4
	std::string password;
	bool passwordIgnoresCase = false;	// the editor's six-letter codes
	std::string name = "Haumea server";	// shown to editors as the session's owner
	std::string statePath;	// "" keeps the session in memory only
	int maxClients = 32;
	// Pawn copies: each save goes to mapsDir (latest plus a dated copy) and mapOut
	// (e.g. the game server's file); every autosaveSeconds an editor is asked for one if changed.
	std::string mapsDir, mapOut;
	double autosaveSeconds = 0.0;
	// Replacing the map: allowed unless off; with an admin password, only for those who give it.
	bool allowReplace = true;
	std::string adminPassword;
	void (*log)(const char *line) = nullptr;	// "[Info] ...", "[Warning] ..."
	// haumea-server with accounts and rooms: its state folder. Empty: one room and
	// one code or password, as when an editor hosts.
	std::string stateDir;
	std::string mapOutRoom = "main";	// with rooms, the one mapOut is for
	bool logChat = true, logConnections = true;
};

bool MpRelayStart(const MpRelayOptions &options, std::string *error);
void MpRelayUpdate(void);	// non-blocking: accepts, reads, relays, writes
void MpRelayWait(double seconds);	// sleeps until a socket is ready (haumea-server)
void MpRelayStop(void);	// saves first when it has a state file
bool MpRelayRunning(void);
int MpRelayPort(void);
int MpRelayPeerCount(void);
int MpRelayElementCount(void);
bool MpRelaySave(std::string *error);	// to statePath, now
