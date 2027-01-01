// SPDX-License-Identifier: GPL-2.0-or-later
#include "haumea.h"
#include "mapsettings.h"

#include <math.h>
#include <cmath>
#include <string.h>
#include <algorithm>

static MapSettings gMapSettings;

const MapSettings&
GetMapSettings(void)
{
	return gMapSettings;
}

bool
operator==(const MapSettings &a, const MapSettings &b)
{
	return a.set == b.set && a.gravity == b.gravity && a.nameTagDistance == b.nameTagDistance &&
		a.playerMarkers == b.playerMarkers && a.markerRadius == b.markerRadius &&
		a.minX == b.minX && a.minY == b.minY && a.maxX == b.maxX && a.maxY == b.maxY;
}

static float
within(float v, float low, float high)
{
	return std::isfinite(v) ? std::min(std::max(v, low), high) : low;
}

MapSettings
NormalizeMapSettings(MapSettings s)
{
	s.set &= MAP_SET_ALL;
	s.gravity = s.set & MAP_SET_GRAVITY ? within(s.gravity, -50.0f, 50.0f) : 0.0f;
	s.nameTagDistance = s.set & MAP_SET_NAMETAG_DISTANCE ? within(s.nameTagDistance, 0.0f, 10000.0f) : 0.0f;
	s.playerMarkers = s.set & MAP_SET_MARKERS ? std::min(std::max(s.playerMarkers, 0), 2) : 0;
	s.markerRadius = s.set & MAP_SET_MARKER_RADIUS ? within(s.markerRadius, 0.0f, 20000.0f) : 0.0f;
	if(s.set & MAP_SET_WORLD_BOUNDS){
		for(float *v : { &s.minX, &s.minY, &s.maxX, &s.maxY })
			*v = within(*v, -20000.0f, 20000.0f);
		if(s.minX > s.maxX) std::swap(s.minX, s.maxX);
		if(s.minY > s.maxY) std::swap(s.minY, s.maxY);
	}else
		s.minX = s.minY = s.maxX = s.maxY = 0.0f;
	return s;
}

void
SetMapSettings(const MapSettings &settings, bool undoable)
{
	MapSettings now = NormalizeMapSettings(settings);
	if(now == gMapSettings)
		return;
	if(undoable)
		UndoRecordMapSettings(gMapSettings, now);
	gMapSettings = now;
	BumpChangeSeq();
}

// The shortest number that reads back the same, as the exporter writes them.
static std::string
number(float v)
{
	char s[64];
	for(int p = 1; p <= 9; p++){
		snprintf(s, sizeof(s), "%.*f", p, v == 0.0f ? 0.0f : v);
		if(strtof(s, nil) == v)
			break;
	}
	return s;
}

static const char *markerModes[] = { "PLAYER_MARKERS_MODE_OFF", "PLAYER_MARKERS_MODE_GLOBAL",
	"PLAYER_MARKERS_MODE_STREAMED" };

void
WriteMapSettingsPawn(FILE *f, const MapSettings &s)
{
	if((s.set & ~MAP_SET_WORLD_BOUNDS) == 0)
		return;
	fputs("\t// ---- server settings ----\n", f);
	if(s.set & MAP_SET_GRAVITY)
		fprintf(f, "\tSetGravity(%s);\n", number(s.gravity).c_str());
	if(s.set & MAP_SET_HIDE_NAMETAGS)
		fputs("\tShowNameTags(false);\n", f);
	if(s.set & MAP_SET_NAMETAG_DISTANCE)
		fprintf(f, "\tSetNameTagDrawDistance(%s);\n", number(s.nameTagDistance).c_str());
	if(s.set & MAP_SET_NAMETAGS_NO_LOS)
		fputs("\tDisableNameTagLOS();\n", f);
	if(s.set & MAP_SET_MARKERS)
		fprintf(f, "\tShowPlayerMarkers(%s);\n", markerModes[s.playerMarkers]);
	if(s.set & MAP_SET_MARKER_RADIUS)
		fprintf(f, "\tLimitPlayerMarkerRadius(%s);\n", number(s.markerRadius).c_str());
	if(s.set & MAP_SET_NO_STUNT_BONUS)
		fputs("\tEnableStuntBonusForAll(false);\n", f);
	if(s.set & MAP_SET_NO_INTERIOR_ENTRANCES)
		fputs("\tDisableInteriorEnterExits();\n", f);
	if(s.set & MAP_SET_NO_OBJECT_CAMERA_COL)	// open.mp renamed it
		fputs("\t#if defined _INC_open_mp\n\tSetObjectsDefaultCameraCollision(true);\n\t#else\n"
			"\tSetObjectsDefaultCameraCol(true);\n\t#endif\n", f);
	fputc('\n', f);
}

void
WriteMapSettingsForPlayerPawn(FILE *f, const MapSettings &s)
{
	if(s.set & MAP_SET_WORLD_BOUNDS)	// largest first, x then y
		fprintf(f, "\tSetPlayerWorldBounds(playerid, %s, %s, %s, %s);\n", number(s.maxX).c_str(),
			number(s.minX).c_str(), number(s.maxY).c_str(), number(s.minY).c_str());
}

bool
ReadMapSettingCall(const std::string &name, const std::vector<std::string> &args, MapSettings *s,
	bool (*parseFloat)(const std::string&, float*), bool (*parseInt)(const std::string&, int*), bool *valid)
{
	auto value = [&](int flag, float *out){
		*valid = args.size() >= 1 && parseFloat(args[0], out);
		if(*valid) s->set |= flag;
	};
	// Set when the call's argument is `when`; the other way is the game's own.
	auto toggle = [&](int flag, bool when){
		int v = 0;
		*valid = args.size() >= 1 && parseInt(args[0], &v);
		if(*valid) s->set = (v != 0) == when ? s->set | flag : s->set & ~flag;
	};
	*valid = true;
	if(name == "SetGravity") value(MAP_SET_GRAVITY, &s->gravity);
	else if(name == "SetNameTagDrawDistance") value(MAP_SET_NAMETAG_DISTANCE, &s->nameTagDistance);
	else if(name == "LimitPlayerMarkerRadius") value(MAP_SET_MARKER_RADIUS, &s->markerRadius);
	else if(name == "ShowNameTags") toggle(MAP_SET_HIDE_NAMETAGS, false);
	else if(name == "EnableStuntBonusForAll") toggle(MAP_SET_NO_STUNT_BONUS, false);
	else if(name == "SetObjectsDefaultCameraCol" || name == "SetObjectsDefaultCameraCollision")
		toggle(MAP_SET_NO_OBJECT_CAMERA_COL, true);
	else if(name == "DisableNameTagLOS") s->set |= MAP_SET_NAMETAGS_NO_LOS;
	else if(name == "DisableInteriorEnterExits") s->set |= MAP_SET_NO_INTERIOR_ENTRANCES;
	else if(name == "ShowPlayerMarkers"){
		int mode = -1;
		for(int i = 0; args.size() >= 1 && i < 3; i++)
			if(args[0].find(markerModes[i]) != std::string::npos)
				mode = i;
		*valid = mode >= 0 || (args.size() >= 1 && parseInt(args[0], &mode) && mode >= 0 && mode <= 2);
		if(*valid){
			s->set |= MAP_SET_MARKERS;
			s->playerMarkers = mode;
		}
	}else if(name == "SetPlayerWorldBounds"){
		MapSettings b = *s;
		*valid = args.size() >= 5 && parseFloat(args[1], &b.maxX) && parseFloat(args[2], &b.minX) &&
			parseFloat(args[3], &b.maxY) && parseFloat(args[4], &b.minY);
		if(*valid){
			*s = b;
			s->set |= MAP_SET_WORLD_BOUNDS;
		}
	}else
		return false;
	return true;
}
