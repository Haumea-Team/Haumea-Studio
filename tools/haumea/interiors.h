// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// The game's interiors from its IPL entry/exit markers.
void InteriorsWindow(bool *open);

#include <string>
#include <vector>
// (rw::V3d: include haumea.h first.)
// For Namaka: indexes of interiors whose id, name or GXT key contain filter
// (all for "").
struct GameInteriorInfo {
	int index, id;
	std::string key, name;
	rw::V3d pos;
	float angle;
};
std::vector<GameInteriorInfo> FindGameInteriors(const char *filter);
// Like a click in the panel: camera behind its spawn point, interior shown.
bool GoToGameInterior(int index);
// SetPlayerInterior, SetPlayerPos, SetPlayerFacingAngle.
std::string GameInteriorPawn(int index);
