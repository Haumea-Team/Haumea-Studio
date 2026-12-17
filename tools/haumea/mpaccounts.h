// SPDX-License-Identifier: GPL-2.0-or-later
// haumea-server's accounts, invites, room settings and identity (used by
// mprelay.cpp with a state folder). Shared multiplayer core: haumea-server owns
// it, Haumea keeps a copy.
//
// In the state folder:
//   accounts.txt   name, role, password salt and key (Argon2id, as the handshake uses)
//   invites.txt    invite id, role, secret's salt and key, uses left, expiry, creator
//   identity.key   server Ed25519 key: editors remember it, exposing a MITM
//   secret.key     seeds made-up salts for unknown names (hides which accounts exist)
//   rooms/<room>.meta  lock, roles and agent permissions
#pragma once
#include "mpprotocol.h"

#include <map>
#include <string>
#include <vector>

enum MpRole {
	MP_ROLE_NONE = 0,
	MP_ROLE_VIEWER,	// looks and chats
	MP_ROLE_BUILDER,	// edits, saves
	MP_ROLE_ADMIN,	// invites, sets lower roles, kicks, makes/locks rooms, loads maps
	MP_ROLE_OWNER,	// everything, admins too
};
const char *MpRoleName(int role);	// "viewer"... "" for none
int MpParseRole(const std::string &name);	// MP_ROLE_NONE if invalid

struct MpAccount
{
	std::string name;
	int role = MP_ROLE_NONE;
	uint8_t salt[MP_SALT_LEN] = {}, key[MP_KEY_LEN] = {};
};

struct MpInvite
{
	std::string id;	// sent in the clear; the secret after the dash proves it
	int role = MP_ROLE_BUILDER;
	uint8_t salt[MP_SALT_LEN] = {}, key[MP_KEY_LEN] = {};
	int uses = 1;
	long long expires = 0;	// unix time; 0 never
	std::string by;
};

struct MpRoomSettings
{
	bool locked = false;
	uint8_t lockSalt[MP_SALT_LEN] = {}, lockKey[MP_KEY_LEN] = {};
	std::map<std::string, int> roles;	// per-room role, overriding the account's
	int agentRole = MP_ROLE_BUILDER;	// max for agents here; MP_ROLE_NONE keeps them out
};

class MpAccounts
{
public:
	bool open(const std::string &folder, std::string *error);
	bool isOpen(void) const { return !mFolder.empty(); }
	const std::string &folder(void) const { return mFolder; }
	// Picks up edits from haumea-server's commands while running.
	void reloadIfChanged(void);

	const MpAccount *find(const std::string &name) const;
	bool nameTaken(const std::string &name) const;
	static bool validName(const std::string &name);
	bool create(const std::string &name, const std::string &password, int role, std::string *error);
	bool setRole(const std::string &name, int role);
	bool setPassword(const std::string &name, const std::string &password);
	bool remove(const std::string &name);
	std::vector<MpAccount> all(void) const;

	// Returns "ID-SECRET", shown once.
	std::string invite(int role, int uses, int days, const std::string &by);
	const MpInvite *findInvite(const std::string &id) const;
	void useInvite(const std::string &id);

	// Stable fake salt for names without an account.
	void madeUpSalt(const std::string &name, uint8_t salt[MP_SALT_LEN]) const;

	const uint8_t *identityPublic(void) const { return mIdentityPublic; }
	void sign(const std::string &message, uint8_t signature[64]) const;

	MpRoomSettings room(const std::string &room) const;
	bool saveRoom(const std::string &room, const MpRoomSettings &settings);
	void forgetRoom(const std::string &room);
	std::string roomsFolder(void) const { return mFolder + "/rooms"; }

private:
	bool load(std::string *error);
	bool saveAccounts(void);
	bool saveInvites(void);
	long long stamps(void) const;

	std::string mFolder;
	std::vector<MpAccount> mAccounts;
	std::vector<MpInvite> mInvites;
	uint8_t mSecret[32] = {};
	uint8_t mIdentitySecret[64] = {}, mIdentityPublic[32] = {};
	long long mLoaded = 0;	// file mtimes when last read
};

// Short hex of the identity key, as people compare it.
std::string MpFingerprint(const uint8_t publicKey[32]);
