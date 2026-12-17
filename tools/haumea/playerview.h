// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Player view: elements as a player at the camera would see them (editor-only,
// off by default). Native objects show within their draw distance (the
// model's if 0). Streamer objects stream within STREAMER_OBJECT_SD (300 if 0),
// nearest 1000 at most, and only in their world and interior. Area-limited
// items show only while the camera is inside. Vehicles and actors stream
// within 200 m, up to the client's 700 vehicles and 50 actors.

struct ObjectInst;

extern bool gPlayerView;
extern int gPlayerViewWorld;	// the player's virtual world

// Once per frame before BuildRenderList, with the camera's position.
void PlayerViewUpdate(void);
// For the renderer: hidden or not, and whether shown by the player view's own
// distance rules (so editor culling is skipped).
bool PlayerViewHides(const ObjectInst *inst);
bool PlayerViewShows(const ObjectInst *inst);

struct PlayerViewStats
{
	int objectsVisible, objectsStreamed, objectsInRange;
	int vehiclesStreamed, actorsStreamed;
	int otherWorld;	// hidden by virtual world or interior
	int outsideArea;	// area-limited, camera outside
	bool streamer;
};
const PlayerViewStats &GetPlayerViewStats(void);
