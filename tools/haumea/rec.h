// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <vector>

// SA-MP / open.mp NPC recordings (npcmodes/recordings/*.rec): an 8-byte header
// (uint32 version, int32 type), then frames of a uint32 ms timestamp plus the
// type's legacy sync block (open.mp Playback/record_manager.hpp).
// Include after haumea.h.

enum RecType {
	REC_NONE = 0,
	REC_DRIVER = 1,	// LegacyVehicleSyncData, 63 bytes
	REC_ONFOOT = 2	// LegacyOnFootSyncData, 68 bytes
};

// One frame as stored. Quaternions use the SA-MP sync convention (conjugate,
// like IPL rotations and ObjectInst::m_rotation).
struct RecFrame
{
	uint32 time;
	uint16 lr, ud, keys;
	rw::V3d pos;
	rw::Quat rot;
	rw::V3d vel;	// GTA units per 1/50 s
	uint8 health, armour;
	uint8 weaponKey;	// weapon in the low 6 bits, extra key in the top 2
	// driver
	uint16 vehicleId;
	float vehicleHealth;
	uint8 siren, gear;
	uint16 trailerId;
	uint32 extra;	// Hydra thruster angle, or the train speed's float bits
	// on foot
	uint8 specialAction;
	rw::V3d surfOffset;
	uint16 surfId;
	uint16 animId, animFlags;
};

struct RecFile
{
	char path[1024];
	uint32 version;
	int type;	// RecType
	std::vector<RecFrame> frames;
	int trailingBytes;	// truncated last frame, ignored like open.mp does
	float distance;	// route length in GTA units
};

struct RecSample
{
	int type;	// RecType
	int frame;	// last frame the server has sent
	rw::V3d pos;
	rw::Quat rot;
	rw::V3d vel;
	float health, armour;
	int weapon;
	int keys, lr, ud;
	bool onFoot;
	// Recordings name a vehicle ID, not a model; the model is whatever the NPC
	// is put in (vehicleModel stays -1).
	int vehicleId;
	int vehicleModel;
	float vehicleHealth;
	bool siren;
	int gear;
	float trainSpeed;
	// on foot
	int specialAction;
	int animId, animFlags;
};

bool RecLoad(const char *path, RecFile *rec);
float RecDuration(const RecFile &rec);	// seconds, up to the last timestamp
bool RecSampleAt(const RecFile &rec, float t, RecSample *out);	// t in seconds; false without frames
const char *RecTypeName(int type);
// Type of <name>.rec in uiRecPlayer's folder (header only), or REC_NONE.
int RecTypeOfName(const char *name);

// Viewport player: per-instance clock; the original transform is restored on
// stop. Never marks dirty or touches undo.
void RecPlayerUpdate(void);	// once per frame, before the render list is built
bool RecPlayerIsActive(ObjectInst *inst);
void RecPlayerStop(ObjectInst *inst);
void RecPlayerStopAll(void);	// before save/export, so mid-route poses aren't saved

// Object Info "Recording" section: picks a .rec into recName (no extension, as
// NPC_StartPlayback takes it) and plays it on inst. True when recName changed.
bool uiRecPlayer(ObjectInst *inst, char *recName, size_t size);
// Any path inside a server: its npcmodes/recordings becomes the default
// folder until the user picks another.
void RecSetServerHint(const char *path);
