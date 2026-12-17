#pragma once

#include <string>
#include <vector>

// Per-model facts for the Asset Browser's filters and the agent's index: game
// file data (collision size, flags, draw distance, source), world placement
// (city, zone) and, read lazily a few hundred per frame, polygons, materials
// and texture names.

enum ModelSource { MODEL_SOURCE_GTA, MODEL_SOURCE_SAMP, MODEL_SOURCE_CUSTOM, NUM_MODEL_SOURCES };
enum ModelCity { CITY_LOS_SANTOS, CITY_SAN_FIERRO, CITY_LAS_VENTURAS, CITY_COUNTRYSIDE, CITY_INTERIORS,
	NUM_MODEL_CITIES };

struct ModelMeta
{
	bool valid;
	float width, depth, height;	// collision box in metres (X, Y, Z); 0 without collision
	bool hasCollision;
	bool twoSided;	// no backface culling
	bool isLod, hasLod;	// a far version of another model / has one
	float drawDistance;
	int source;	// ModelSource
	bool dynamic;	// object.dat: moves when hit
	bool explosive;	// object.dat "causes explosion"
	bool breakable, timed, animated, upgrade, vehicle, skin;
	bool interior;	// defined in an interior IDE
	bool building;	// under Buildings and land; static
	bool alpha;	// drawn last or additive, or without z writes
	int timeOn, timeOff;
	const char *ideFile;	// as the game file list names it, or ""
	const char *txdName;
	int placements;	// IPL placement count
	unsigned cities;	// 1 << ModelCity per city placed in
	std::vector<int> zones;	// GetMetaZoneName indices
	// -1 until ModelMetaDetailsProgress() reaches 1.
	int polygons, materials;
};

// After the world and SA-MP models load, and again if they change.
void BuildModelMeta(void);
const ModelMeta *GetModelMeta(int id);	// nil for no model

// Polygons, materials and textures: started on first need, then a few hundred
// models per ModelMetaTick (once a frame).
void RequestModelMetaDetails(void);
void ModelMetaTick(void);
float ModelMetaDetailsProgress(void);	// 0 to 1
void ReadAllModelMetaDetails(void);	// all at once (--dump-model-meta)
// Case-insensitive substring match on the model's TXD (or parents) texture names.
bool ModelHasTextureContaining(int id, const char *text);

// World placement zones: names from the game text, each in a city.
int NumMetaZones(void);
const char *GetMetaZoneName(int zone);
int GetMetaZoneCity(int zone);
const char *GetModelCityName(int city);
const char *GetModelSourceName(int source);

// The open map's objects, and every Pawn map in the workspace folder.
bool ModelInOpenMap(int id);
bool ModelInWorkspace(int id);

// --dump-model-meta: one tab-separated line per model, for the agent's index.
int DumpModelMeta(const char *path);
