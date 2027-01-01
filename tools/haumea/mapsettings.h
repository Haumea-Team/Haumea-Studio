// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdio.h>
#include <string>
#include <vector>

// What a map sets for the whole server: written at the top of its
// _CreateObjects (the world bounds in _ShowForPlayer), only what is set.
enum MapSettingFlag {
	MAP_SET_GRAVITY = 1,	// SetGravity
	MAP_SET_NAMETAG_DISTANCE = 2,	// SetNameTagDrawDistance
	MAP_SET_HIDE_NAMETAGS = 4,	// ShowNameTags(false)
	MAP_SET_NAMETAGS_NO_LOS = 8,	// DisableNameTagLOS
	MAP_SET_MARKERS = 16,	// ShowPlayerMarkers
	MAP_SET_MARKER_RADIUS = 32,	// LimitPlayerMarkerRadius
	MAP_SET_NO_STUNT_BONUS = 64,	// EnableStuntBonusForAll(false)
	MAP_SET_NO_INTERIOR_ENTRANCES = 128,	// DisableInteriorEnterExits
	MAP_SET_NO_OBJECT_CAMERA_COL = 256,	// SetObjectsDefaultCameraCol(true)
	MAP_SET_WORLD_BOUNDS = 512,	// SetPlayerWorldBounds
	MAP_SET_ALL = 1023
};

struct MapSettings
{
	int set;	// MapSettingFlag bits; a value below counts only with its bit
	float gravity;
	float nameTagDistance;
	int playerMarkers;	// PLAYER_MARKERS_MODE: 0 off, 1 global, 2 streamed
	float markerRadius;
	float minX, minY, maxX, maxY;	// the world bounds
};

const MapSettings &GetMapSettings(void);
bool operator==(const MapSettings &a, const MapSettings &b);
// Unset values zeroed, numbers in range and the bounds the right way round.
MapSettings NormalizeMapSettings(MapSettings settings);
// Undoable when asked; the undo step itself passes false.
void SetMapSettings(const MapSettings &settings, bool undoable);

void WriteMapSettingsPawn(FILE *f, const MapSettings &settings);
void WriteMapSettingsForPlayerPawn(FILE *f, const MapSettings &settings);

// Import: a call of one of those natives. True when `name` is one of them;
// *valid is whether its arguments were read.
bool ReadMapSettingCall(const std::string &name, const std::vector<std::string> &args, MapSettings *settings,
	bool (*parseFloat)(const std::string&, float*), bool (*parseInt)(const std::string&, int*), bool *valid);
