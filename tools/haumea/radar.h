// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdio.h>

// The game's radar over the 3D view, drawn like CRadar (gta-reversed Radar.cpp):
// camera as player, radarNN.txd tiles, gang zones clipped to the circle.
// Clicking it opens the full map.

// Once per frame while the UI is built.
void RadarFrame(void);

// For TextDraw mode's HUD: centre and radii in pixels (an ellipse on a
// stretched screen), k pixels per unit of the 448-high screen.
struct ImDrawList;
struct ImVec2;
void DrawRadarOnCanvas(ImDrawList *dl, ImVec2 centre, ImVec2 radius, float k);

bool RadarEnabled(void);	// Show Radar
void RadarSetEnabled(bool on);
bool RadarMapOpen(void);
// tool: 0 pan (pick, move, resize), 1 draw a gang zone, 2 put a map icon.
// Centred on (x, y) when centred, else the camera.
void RadarOpenMap(int tool, bool centred = false, float x = 0.0f, float y = 0.0f);
void RadarCloseMap(void);

bool RadarLoadSetting(const char *key, const char *value);	// false: not a radar setting
void RadarSaveSettings(FILE *f);
