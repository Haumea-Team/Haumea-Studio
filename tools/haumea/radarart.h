// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <memory>
#include <string>
#include <vector>

// Radar art: gang zones from objects' top-down footprints (mesh or collision),
// rasterised to a grid; same-colour cells merge into rectangles, one zone each.

enum {
	RADAR_SOURCE_ALL,	// every scripted object in the map
	RADAR_SOURCE_SELECTION,
	RADAR_SOURCE_GROUP,
};

enum {
	RADAR_SHAPE_MESH,	// every triangle seen from above
	RADAR_SHAPE_COLLISION,	// often boxes; a tree is only its trunk
};

enum {
	RADAR_COLOUR_ONE,
	RADAR_COLOUR_GROUP,
	RADAR_COLOUR_TEXTURE,	// the model's top textures, quantised
	RADAR_COLOUR_RADAR,	// roads, grass, sand... by surface
};

struct RadarArtParams {
	int source;
	char group[48];
	float cellSize;	// metres
	int shape;
	bool aboveWater;	// drop cells whose top is under water
	int colourMode;
	uint32 colour;	// 0xRRGGBB00: RADAR_COLOUR_ONE, ungrouped objects
	int numColours;	// RADAR_COLOUR_TEXTURE: quantised to this many
	int alpha;	// 0-255, every zone
	bool outline;
	uint32 outlineColour;
	bool heightShading;	// higher is lighter, in heightLevels steps
	int heightLevels;
	int zoneMode;
	char outGroup[48];
	bool replace;	// delete the zones already in outGroup
};

struct RadarArtZone {
	float minX, minY, maxX, maxY;
	float z;	// the highest surface under it
	uint32 colour;	// 0xRRGGBBAA
};

struct RadarArtResult {
	std::vector<RadarArtZone> zones;
	int objects;	// rasterised
	int skipped;	// no model or footprint
	int cells;	// filled
	int cols, rows;
	float cellSize;
};

void RadarArtDefaults(RadarArtParams *params);
bool RadarArtBuild(const RadarArtParams &params, RadarArtResult *result, std::string *error);
// The smallest cell size (to 0.1 m) needing at most maxZones zones.
bool RadarArtFitCellSize(const RadarArtParams &params, int maxZones, float *cellSize, std::string *error);
// One undo step; returns the zone count, or -1 with *error.
int RadarArtApply(const RadarArtParams &params, std::string *error);

// Thousands of rectangles, so kept as one layer per group, not gang zone
// elements. Written as gang zones tagged "// radar art", read back into a layer.
struct RadarArtLayer {
	char group[48];
	int zoneMode;
	std::vector<RadarArtZone> zones;
};
const std::vector<RadarArtLayer> &GetRadarArtLayers(void);
int CountRadarArtZones(void);
// One undo step when recordUndo.
void SetRadarArtLayers(const std::vector<RadarArtLayer> &layers, bool recordUndo);
void ClearRadarArtLayers(void);	// new or reopened map: no undo
void RestoreRadarArtLayers(const std::shared_ptr<void> &snapshot);	// undo and redo
// Gang zone stand-ins for the Pawn writer and Map Check, not in the map;
// FreeRadarArtStandIns deletes them.
void MakeRadarArtStandIns(std::vector<struct ObjectInst*> &out);
void FreeRadarArtStandIns(std::vector<struct ObjectInst*> &standIns);
bool IsRadarArtStandIn(const struct ObjectInst *inst);
void RenderRadarArtLayers(void);
void RadarArtLayersOutliner(void);
bool RadarArtLayersShownIn3D(void);
void SetRadarArtLayersShownIn3D(bool on);
void RadarArtPanel(void);

// Streamed zones (SAMP_ZONE_STREAMED) load in cells of this size: the player's
// cell and its eight neighbours. A zone belongs to the cell of its centre.
const float STREAMED_ZONE_CELL = 250.0f;
struct StreamedZoneGrid {
	float x0, y0;	// the corner of cell 0
	int cols, rows;
	int capacity;	// most zones in any 3x3 block: what a player can have loaded
};
// bounds: minX, minY, maxX, maxY per zone. One cell of margin so zones load
// before players arrive.
void GetStreamedZoneGrid(const std::vector<float> &bounds, StreamedZoneGrid *grid);
