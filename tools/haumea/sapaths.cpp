// SPDX-License-Identifier: GPL-2.0-or-later
#include "haumea.h"
#include "modloader.h"
#include "sapaths.h"
#include "workspace.h"
#include "i18n.h"
#include <cctype>
#include <cfloat>
#include <cstdlib>
#include <cmath>
#include <ctime>
#include <cstring>
#include <string>
#include <stdio.h>
#include <vector>
#include <algorithm>
#include <sys/stat.h>

bool ReadCdImageEntryByLogicalPath(const char *logicalPath, std::vector<uint8> &data,
                                   char *outSourcePath, size_t outSourcePathSize);
bool ReadCdImageEntryByLogicalPathMinSize(const char *logicalPath, size_t minSize,
                                          std::vector<uint8> &data,
                                          char *outSourcePath, size_t outSourcePathSize);

namespace SAPaths {

static const int NUM_PATH_AREAS = 64;
static const int NUM_DYNAMIC_LINK_SLOTS = 16*12;
static const float PATH_POS_SCALE = 1.0f/8.0f;
static const float PATH_WIDTH_SCALE = 1.0f/16.0f;
static const float NAVI_POS_SCALE = 1.0f/8.0f;
static const float NAVI_WIDTH_SCALE = 1.0f/16.0f;
static const float PATH_DRAW_DIST = 300.0f;
static const float NODE_DRAW_RADIUS = 0.9f;
static const float LANE_WIDTH = 5.0f;
static const float AREA_SIZE = 750.0f;
static const size_t MAX_LENIENT_IMG_OVERREAD_BYTES = 2048;
static const float PREVIEW_PI = 3.14159265358979323846f;
static const float PREVIEW_PED_Z_OFFSET = 1.08f;
static const float PREVIEW_CAR_Z_OFFSET = 0.50f;
static const int PREVIEW_POP_GROUP_COUNT = 18;
static const int PREVIEW_POP_ZONE_COUNT = 20;
static const int PREVIEW_POP_DAYSETS = 2;
static const int PREVIEW_POP_TIMESLOTS = 12;
static const int PREVIEW_CAR_GROUP_OTHER_COUNT = 18;
static const int PREVIEW_CAR_GROUP_GANG_BASE = 18;
static const int PREVIEW_CAR_GROUP_DEALERS = 28;
static const int PREVIEW_TRAFFIC_CURVE_SAMPLES = 24;
static const float PREVIEW_TRAFFIC_SPEED_MULTIPLIER = 3.0f;

struct NodeAddress {
	uint16 areaId;
	uint16 nodeId;

	bool isValid(void) const {
		return areaId != 0xFFFF && nodeId != 0xFFFF;
	}
};

struct CarPathLinkAddress {
	uint16 raw;

	bool isValid(void) const {
		return raw != 0xFFFF;
	}
	uint16 areaId(void) const { return raw >> 10; }
	uint16 nodeId(void) const { return raw & 0x03FF; }
};

struct DiskNode {
	uint32 next;
	uint32 prev;
	int16 x, y, z;
	int16 totalDistFromOrigin;
	int16 baseLinkId;
	uint16 areaId;
	uint16 nodeId;
	uint8 pathWidth;
	uint8 floodFill;
	uint8 flags0;
	uint8 flags1;
	uint8 flags2;
	uint8 flags3;
};

struct DiskCarPathLink {
	int16 x, y;
	uint16 attachedAreaId;
	uint16 attachedNodeId;
	int8 dirX, dirY;
	int8 pathWidth;
	uint8 laneFlags;
	uint16 flags;
};

static_assert(sizeof(NodeAddress) == 4, "NodeAddress size mismatch");
static_assert(sizeof(CarPathLinkAddress) == 2, "CarPathLinkAddress size mismatch");
static_assert(sizeof(DiskNode) == 28, "DiskNode size mismatch");
static_assert(sizeof(DiskCarPathLink) == 14, "DiskCarPathLink size mismatch");

static int getNaviOppositeLanes(const DiskCarPathLink &link);
static int getNaviSameLanes(const DiskCarPathLink &link);

struct Node {
	DiskNode raw;
	uint16 ownerAreaId;
	uint32 index;

	int numLinks(void) const { return raw.flags0 & 0x0F; }
	void setNumLinks(int n) { raw.flags0 = (raw.flags0 & 0xF0) | (n & 0x0F); }

	bool onDeadEnd(void) const { return (raw.flags0 & 0x10) != 0; }
	void setOnDeadEnd(bool b) { raw.flags0 = b ? raw.flags0 | 0x10 : raw.flags0 & ~0x10; }

	bool isSwitchedOff(void) const { return (raw.flags0 & 0x20) != 0; }
	void setSwitchedOff(bool b) { raw.flags0 = b ? raw.flags0 | 0x20 : raw.flags0 & ~0x20; }

	bool roadBlocks(void) const { return (raw.flags0 & 0x40) != 0; }
	void setRoadBlocks(bool b) { raw.flags0 = b ? raw.flags0 | 0x40 : raw.flags0 & ~0x40; }

	bool waterNode(void) const { return (raw.flags0 & 0x80) != 0; }
	void setWaterNode(bool b) { raw.flags0 = b ? raw.flags0 | 0x80 : raw.flags0 & ~0x80; }

	bool switchedOffOriginal(void) const { return (raw.flags1 & 0x01) != 0; }
	void setSwitchedOffOriginal(bool b) { raw.flags1 = b ? raw.flags1 | 0x01 : raw.flags1 & ~0x01; }

	bool dontWander(void) const { return (raw.flags1 & 0x04) != 0; }
	void setDontWander(bool b) { raw.flags1 = b ? raw.flags1 | 0x04 : raw.flags1 & ~0x04; }

	bool notHighway(void) const { return (raw.flags1 & 0x10) != 0; }
	void setNotHighway(bool b) { raw.flags1 = b ? raw.flags1 | 0x10 : raw.flags1 & ~0x10; }

	bool highway(void) const { return (raw.flags1 & 0x20) != 0; }
	void setHighway(bool b) { raw.flags1 = b ? raw.flags1 | 0x20 : raw.flags1 & ~0x20; }

	int spawnProbability(void) const { return raw.flags2 & 0x0F; }
	void setSpawnProbability(int n) { raw.flags2 = (raw.flags2 & 0xF0) | (n & 0x0F); }

	int behaviourType(void) const { return (raw.flags2 >> 4) & 0x0F; }
	void setBehaviourType(int n) { raw.flags2 = (raw.flags2 & 0x0F) | ((n & 0x0F) << 4); }

	float x(void) const { return raw.x * PATH_POS_SCALE; }
	float y(void) const { return raw.y * PATH_POS_SCALE; }
	float z(void) const { return raw.z * PATH_POS_SCALE; }
	void setPosition(float px, float py, float pz) {
		raw.x = (int16)(px / PATH_POS_SCALE);
		raw.y = (int16)(py / PATH_POS_SCALE);
		raw.z = (int16)(pz / PATH_POS_SCALE);
	}

	float width(void) const { return raw.pathWidth * PATH_WIDTH_SCALE; }
	void setWidth(float w) { raw.pathWidth = (uint8)clamp((int)(w / PATH_WIDTH_SCALE + 0.5f), 0, 255); }

	NodeAddress address(void) const { return { raw.areaId, raw.nodeId }; }
};

struct AreaData {
	bool loaded;
	bool dirty;
	char logicalPath[256];
	char sourcePath[1024];
	uint32 numNodes;
	uint32 numVehicleNodes;
	uint32 numPedNodes;
	uint32 numCarPathLinks;
	uint32 numAddresses;
	std::vector<Node> nodes;
	std::vector<DiskCarPathLink> naviNodes;
	std::vector<NodeAddress> nodeLinks;
	std::vector<CarPathLinkAddress> naviLinks;
	std::vector<uint8> linkLengths;
	std::vector<uint8> intersections;
};

enum LoadSourceMode
{
	LOAD_SOURCE_AUTO = 0,
	LOAD_SOURCE_IMG,
	LOAD_SOURCE_LOOSE,
};

enum ActiveLoadSource
{
	ACTIVE_LOAD_SOURCE_NONE = 0,
	ACTIVE_LOAD_SOURCE_IMG,
	ACTIVE_LOAD_SOURCE_LOOSE,
};

static AreaData gAreas[NUM_PATH_AREAS];
// Undo for node edits: every edit bumps gNodesEditSerial; UpdateNodesUndo
// diffs the areas against this copy of them once the edit is finished.
static AreaData gUndoBaseline[NUM_PATH_AREAS];
static bool gUndoBaselineValid;
static uint32 gNodesEditSerial, gNodesRecordedSerial;
static bool gAreaFromSession[NUM_PATH_AREAS];	// multiplayer: taken from the session
static bool gAreaCustom[NUM_PATH_AREAS];	// not the game's any more: saved edits, or read from a folder
static bool gLoadAttempted;
static bool gLoadSucceeded;
static bool gLoadFailed;
static LoadSourceMode gLoadSourceMode = LOAD_SOURCE_AUTO;
static ActiveLoadSource gActiveLoadSource = ACTIVE_LOAD_SOURCE_NONE;
static char gActiveLoadSourceDetail[256];
static bool gUsedLenientImgRead;
static int gLastLoadFailureArea = -1;
static char gLastLoadFailurePath[1024];
static char gLastLoadFailureReason[128];
static char gFolderSourceDir[1024];
static int gSelectedLinkIndex = -1;

Node *hoveredNode;
Node *selectedNode;
static bool gBlockedCrossAreaNodeMove;
static bool gBlockedCrossAreaNaviMove;

static const rw::RGBA red = { 255, 0, 0, 255 };
static const rw::RGBA green = { 0, 255, 0, 255 };
static const rw::RGBA cyan = { 0, 255, 255, 255 };
static const rw::RGBA magenta = { 255, 0, 255, 255 };
static const rw::RGBA yellow = { 255, 255, 0, 255 };
static const rw::RGBA white = { 255, 255, 255, 255 };

enum PreviewZonePopulationType
{
	PREVIEW_ZONE_BUSINESS = 0,
	PREVIEW_ZONE_DESERT,
	PREVIEW_ZONE_ENTERTAINMENT,
	PREVIEW_ZONE_COUNTRYSIDE,
	PREVIEW_ZONE_RESIDENTIAL_RICH,
	PREVIEW_ZONE_RESIDENTIAL_AVERAGE,
	PREVIEW_ZONE_RESIDENTIAL_POOR,
	PREVIEW_ZONE_GANGLAND,
	PREVIEW_ZONE_BEACH,
	PREVIEW_ZONE_SHOPPING,
	PREVIEW_ZONE_PARK,
	PREVIEW_ZONE_INDUSTRY,
	PREVIEW_ZONE_ENTERTAINMENT_BUSY,
	PREVIEW_ZONE_SHOPPING_BUSY,
	PREVIEW_ZONE_SHOPPING_POSH,
	PREVIEW_ZONE_RESIDENTIAL_RICH_SECLUDED,
	PREVIEW_ZONE_AIRPORT,
	PREVIEW_ZONE_GOLF_CLUB,
	PREVIEW_ZONE_OUT_OF_TOWN_FACTORY,
	PREVIEW_ZONE_AIRPORT_RUNWAY,
};

enum PreviewPedRace
{
	PREVIEW_RACE_DEFAULT = 0,
	PREVIEW_RACE_BLACK = 1,
	PREVIEW_RACE_WHITE = 2,
	PREVIEW_RACE_ORIENTAL = 3,
	PREVIEW_RACE_HISPANIC = 4,
};

enum
{
	PREVIEW_HAS_ROT = 1,
	PREVIEW_HAS_TRANS = 2,
	PREVIEW_HAS_SCALE = 4
};

struct IfpChunkHeader {
	char ident[4];
	uint32 size;
};

struct PreviewAnimKeyFrame {
	rw::Quat rotation;
	float time;
	rw::V3d translation;
};

struct PreviewAnimNode {
	char name[24];
	int nodeId;
	int type;
	std::vector<PreviewAnimKeyFrame> keyFrames;
};

struct PreviewAnimation {
	float duration;
	std::vector<PreviewAnimNode> nodes;
};

struct PreviewAnimGroupDef {
	char groupName[32];
	char ifpFile[32];
	char walkAnim[32];
};

struct PreviewPedDef {
	char modelName[32];
	char txdName[32];
	char animGroup[32];
	uint8 race;
};

struct PreviewVehicleDef {
	char modelName[32];
	char txdName[32];
	char type[16];
	bool heavy;
	std::vector<uint32> colorPairs;
};

struct PreviewPopcycleSlot {
	uint8 maxPeds;
	uint8 maxCars;
	uint8 percDealers;
	uint8 percGang;
	uint8 percCops;
	uint8 percOther;
	uint8 groupPerc[PREVIEW_POP_GROUP_COUNT];
};

struct PreviewPedGroup {
	std::vector<std::string> modelNames;
};

struct PreviewCarGroup {
	std::vector<std::string> modelNames;
};

struct PreviewZoneBox {
	char label[16];
	float minx, miny, minz;
	float maxx, maxy, maxz;
	float area;
	int level;
};

struct PreviewZoneState {
	char label[16];
	int popType;
	uint8 raceMask;
	bool noCops;
	uint8 dealerStrength;
	uint8 gangStrength[10];
};

struct PreviewWalkCycle {
	bool attempted;
	bool loaded;
	char failureReason[128];
	char groupName[32];
	char ifpFile[32];
	char walkAnim[32];
	PreviewAnimation animation;
};

struct PreviewPedAssets {
	bool attempted;
	bool loaded;
	char failureReason[128];
	char modelName[32];
	char txdName[32];
	char animGroup[32];
	int walkCycleIndex;
	rw::TexDictionary *txd;
	rw::Clump *clump;
	std::vector<rw::Matrix> baseLocalMatrices;
	std::vector<PreviewAnimNode> tracksByNode;
	float animationDuration;
};

struct PreviewWalker {
	bool active;
	rw::Clump *clump;
	NodeAddress previous;
	NodeAddress current;
	NodeAddress target;
	uint8 direction;
	float segmentT;
	float speed;
	float animTime;
	uint32 seed;
	int assetIndex;
	rw::V3d fromPos;
	rw::V3d toPos;
};

struct PreviewVehicleAssets {
	bool attempted;
	bool loaded;
	char failureReason[128];
	char modelName[32];
	char txdName[32];
	bool heavy;
	rw::TexDictionary *txd;
	rw::Clump *clump;
	std::vector<uint8> materialColorRoles;
};

struct PreviewTrafficCar {
	bool active;
	bool heavy;
	rw::Clump *clump;
	uint8 colorIndices[4];
	std::vector<uint8> materialColorRoles;
	uint32 stableId;
	NodeAddress previous;
	NodeAddress current;
	NodeAddress target;
	CarPathLinkAddress currentLinkAddr;
	CarPathLinkAddress nextLinkAddr;
	bool currentSameDirection;
	bool nextSameDirection;
	int currentLaneIndex;
	int currentLaneCount;
	int nextLaneIndex;
	int nextLaneCount;
	float distanceOnCurve;
	float speed;
	float preferredSpawnDistance;
	uint32 seed;
	int assetIndex;
	rw::V3d curveP0;
	rw::V3d curveP1;
	rw::V3d curveP2;
	float curveLength;
	float curveSampleDistances[PREVIEW_TRAFFIC_CURVE_SAMPLES + 1];
	bool hasLastRenderedPos;
	rw::V3d lastRenderedPos;
	rw::V3d lastMotionDir;
	bool traverseReversed;
};

struct PreviewParkedCar {
	bool active;
	bool heavy;
	rw::Clump *clump;
	uint8 colorIndices[4];
	std::vector<uint8> materialColorRoles;
	uint32 stableId;
	uint32 seed;
	int assetIndex;
	NodeAddress current;
	NodeAddress target;
	CarPathLinkAddress naviAddr;
	bool sameDirection;
	float sideSign;
	float preferredSpawnDistance;
	rw::V3d pos;
	rw::V3d forward;
};

static bool gPreviewMetadataAttempted;
static bool gPreviewMetadataLoaded;
static char gPreviewMetadataFailureReason[128];
static std::vector<PreviewAnimGroupDef> gPreviewAnimGroups;
static std::vector<PreviewPedDef> gPreviewPedDefs;
static bool gPreviewVehicleMetadataAttempted;
static bool gPreviewVehicleMetadataLoaded;
static char gPreviewVehicleMetadataFailureReason[128];
static bool gPreviewVehicleColorsAttempted;
static bool gPreviewVehicleColorsLoaded;
static char gPreviewVehicleColorsFailureReason[128];
static CRGBA gPreviewVehicleColourTable[128];
static std::vector<PreviewVehicleDef> gPreviewVehicleDefs;
static std::vector<PreviewWalkCycle> gPreviewWalkCycles;
static std::vector<PreviewPedAssets> gPreviewPedAssetCache;
static std::vector<PreviewWalker> gPreviewWalkers;
static bool gPreviewPopulationAttempted;
static bool gPreviewPopulationLoaded;
static char gPreviewPopulationFailureReason[128];
static bool gPreviewVehiclePopulationAttempted;
static bool gPreviewVehiclePopulationLoaded;
static char gPreviewVehiclePopulationFailureReason[128];
static PreviewPopcycleSlot gPreviewPopcycle[PREVIEW_POP_ZONE_COUNT][PREVIEW_POP_DAYSETS][PREVIEW_POP_TIMESLOTS];
static std::vector<PreviewPedGroup> gPreviewPedGroups;
static std::vector<PreviewCarGroup> gPreviewCarGroups;
static std::vector<PreviewZoneBox> gPreviewInfoZones;
static std::vector<PreviewZoneBox> gPreviewMapZones;
static std::vector<PreviewZoneState> gPreviewZoneStates;
static std::vector<PreviewVehicleAssets> gPreviewVehicleAssetCache;
static std::vector<PreviewTrafficCar> gPreviewTrafficCars;
static std::vector<PreviewParkedCar> gPreviewParkedCars;
static uint32 gPreviewTrafficLastSeenChangeSeq;
static bool gPreviewTrafficLastFreezeRoutes;
static float gPreviewTrafficLightTimeMs;
static uint32 gPreviewParkedLastSeenChangeSeq;

static bool loadLogicalPathData(const char *logicalPath, std::vector<uint8> &data);
static PreviewZoneState *findPreviewZoneState(const char *label);

// The zones' population types, races, gang and dealer strengths and no-cops
// flags, as the game sets them when it starts: the INITIAL mission of the
// user's data/script/main.scm (mission 1). Its SET_ZONE_* commands are an
// opcode, a short-string zone label (type 9, 8 bytes) and small integer
// arguments, read in file order so later ones win, as in the game. A missing
// or unreadable script leaves the zones' defaults, and the log says so.
// What applyPreviewZoneSettingsFromScm read: settings applied, or -1 when it
// fell back to the defaults; and why.
static int gPreviewZoneSettingsApplied = -1;
static const char *gPreviewZoneSettingsSource = "not read";

static void
applyPreviewZoneSettingsFromScm(void)
{
	gPreviewZoneSettingsApplied = -1;
	std::vector<uint8> scm;
	if(!loadLogicalPathData("data/script/main.scm", scm) || scm.size() < 64){
		log("Traffic preview: no data/script/main.scm; zones keep their default population\n");
		gPreviewZoneSettingsSource = "no main.scm";
		return;
	}
	const uint8 *b = scm.data();
	size_t size = scm.size();
	// Segments: each starts with a jump (02 00 01 <int32 next>).
	auto next = [&](size_t at, size_t *out){
		if(at + 7 > size || b[at] != 0x02 || b[at+1] != 0x00 || b[at+2] != 0x01)
			return false;
		int32 to;
		memcpy(&to, b + at + 3, 4);
		if(to <= (int32)at || (size_t)to >= size)
			return false;
		*out = (size_t)to;
		return true;
	};
	size_t models, missions;
	uint16 numMissions = 0;
	int32 firstMission = 0, secondMission = 0;	// INITIAL: mission 1
	if(next(0, &models) && next(models, &missions) && missions + 20 + 8 <= size){
		memcpy(&numMissions, b + missions + 16, 2);
		if(numMissions >= 2 && missions + 20 + 4*2 <= size){
			memcpy(&firstMission, b + missions + 20 + 4, 4);
			// INITIAL ends where the next mission starts, or at the end.
			if(numMissions >= 3 && missions + 20 + 4*3 <= size)
				memcpy(&secondMission, b + missions + 20 + 8, 4);
			else
				secondMission = (int32)size;
		}
	}
	if(firstMission <= 0 || secondMission <= firstMission || (size_t)secondMission > size){
		log("Traffic preview: data/script/main.scm has no INITIAL mission where expected (modded?); "
			"zones keep their default population\n");
		gPreviewZoneSettingsSource = "no INITIAL mission";
		return;
	}

	auto readInt = [&](size_t &at, int *out){
		if(at + 2 > size) return false;
		switch(b[at]){
		case 0x04: *out = (int8)b[at+1]; at += 2; return true;
		case 0x05: { int16 v; if(at + 3 > size) return false; memcpy(&v, b+at+1, 2); *out = v; at += 3; return true; }
		case 0x01: { int32 v; if(at + 5 > size) return false; memcpy(&v, b+at+1, 4); *out = v; at += 5; return true; }
		}
		return false;	// a variable or anything else: not a start-up constant
	};
	int applied = 0;
	for(size_t at = (size_t)firstMission; at + 11 < (size_t)secondMission; at++){
		uint16 op = b[at] | b[at+1] << 8;
		if((op != 0x0767 && op != 0x076A && op != 0x076C && op != 0x0874 && op != 0x09B7) || b[at+2] != 0x09)
			continue;
		char label[9];
		memcpy(label, b + at + 3, 8);
		label[8] = '\0';
		PreviewZoneState *state = findPreviewZoneState(label);
		size_t args = at + 11;
		int a = 0, c = 0;
		if(state == nil || !readInt(args, &a) || (op == 0x076C && !readInt(args, &c)))
			continue;
		switch(op){
		case 0x0767:	// SET_ZONE_POPULATION_TYPE
			if(a >= 0 && a <= PREVIEW_ZONE_AIRPORT_RUNWAY) state->popType = a;
			break;
		case 0x076A:	// SET_ZONE_DEALER_STRENGTH
			state->dealerStrength = (uint8)clamp(a, 0, 255);
			break;
		case 0x076C:	// SET_ZONE_GANG_STRENGTH
			if(a >= 0 && a < 10) state->gangStrength[a] = (uint8)clamp(c, 0, 255);
			break;
		case 0x0874:	// SET_ZONE_POPULATION_RACE: a mask, black 1, white 2, oriental 4, hispanic 8
			state->raceMask = (uint8)(a & 0x0F ? a & 0x0F : 0x0F);
			break;
		case 0x09B7:	// SET_ZONE_NO_COPS
			state->noCops = a != 0;
			break;
		}
		applied++;
		at = args - 1;
	}
	log("Traffic preview: %d zone settings from main.scm's INITIAL mission\n", applied);
	gPreviewZoneSettingsApplied = applied;
	gPreviewZoneSettingsSource = "main.scm INITIAL";
}
static float previewSeedFloat01(uint32 &seed);
static void clearPreviewTrafficCars(void);
static void clearPreviewParkedCars(void);
static bool resetPreviewTrafficCar(PreviewTrafficCar &car, uint32 seed);
static bool getRoadCross(uint8 info);
static bool loadPreviewVehicleColorData(void);

static bool
readExact(const uint8 *data, size_t dataSize, size_t *offset, void *buf, size_t size)
{
	if(data == nil || offset == nil || *offset > dataSize || size > dataSize - *offset)
		return false;
	memcpy(buf, data + *offset, size);
	*offset += size;
	return true;
}

static bool
writeExact(FILE *f, const void *buf, size_t size)
{
	return fwrite(buf, 1, size, f) == size;
}

template <class T>
static void
appendBytes(std::vector<uint8> &out, const T &value)
{
	const uint8 *src = (const uint8*)&value;
	out.insert(out.end(), src, src + sizeof(T));
}

template <class T>
static void
appendBytes(std::vector<uint8> &out, const std::vector<T> &values)
{
	if(values.empty())
		return;
	const uint8 *src = (const uint8*)&values[0];
	out.insert(out.end(), src, src + sizeof(T)*values.size());
}

static void
copyPreviewString(char *dst, size_t size, const std::string &value)
{
	if(size == 0)
		return;
	strncpy(dst, value.c_str(), size - 1);
	dst[size - 1] = '\0';
}

static std::string
trimPreviewString(const std::string &value)
{
	size_t start = 0;
	size_t end = value.size();
	while(start < end && std::isspace((unsigned char)value[start]))
		start++;
	while(end > start && std::isspace((unsigned char)value[end - 1]))
		end--;
	return value.substr(start, end - start);
}

static std::string
lowerPreviewString(const std::string &value)
{
	std::string out = value;
	for(size_t i = 0; i < out.size(); i++)
		out[i] = (char)std::tolower((unsigned char)out[i]);
	return out;
}

static bool
previewStringEquals(const std::string &a, const char *b)
{
	return rw::strcmp_ci(a.c_str(), b) == 0;
}

static std::string
stripPreviewLineComment(const std::string &value)
{
	size_t slash = value.find("//");
	size_t hash = value.find('#');
	size_t cut = std::string::npos;
	if(slash != std::string::npos)
		cut = slash;
	if(hash != std::string::npos && (cut == std::string::npos || hash < cut))
		cut = hash;
	return cut == std::string::npos ? value : value.substr(0, cut);
}

static std::vector<std::string>
splitPreviewWhitespace(const std::string &line)
{
	std::vector<std::string> out;
	size_t i = 0;
	while(i < line.size()){
		while(i < line.size() && std::isspace((unsigned char)line[i]))
			i++;
		size_t start = i;
		while(i < line.size() && !std::isspace((unsigned char)line[i]))
			i++;
		if(i > start)
			out.push_back(line.substr(start, i - start));
	}
	return out;
}

static bool
parsePreviewInt(const std::string &value, int *out)
{
	char *end = nil;
	long parsed = std::strtol(value.c_str(), &end, 10);
	if(end == value.c_str() || *end != '\0')
		return false;
	*out = (int)parsed;
	return true;
}

static bool
parsePreviewFloat(const std::string &value, float *out)
{
	char *end = nil;
	float parsed = std::strtof(value.c_str(), &end);
	if(end == value.c_str() || *end != '\0')
		return false;
	*out = parsed;
	return true;
}

static uint8
previewRaceMaskFromRace(int race)
{
	return race >= PREVIEW_RACE_BLACK && race <= PREVIEW_RACE_HISPANIC ? (uint8)(1u << (race - 1)) : 0x0Fu;
}

static int
findPreviewRaceFromModelName(const char *modelName)
{
	for(int i = 0; i < 2 && modelName[i]; i++){
		switch(std::toupper((unsigned char)modelName[i])){
		case 'B': return PREVIEW_RACE_BLACK;
		case 'H': return PREVIEW_RACE_HISPANIC;
		case 'O':
		case 'I': return PREVIEW_RACE_ORIENTAL;
		case 'W': return PREVIEW_RACE_WHITE;
		}
	}
	return PREVIEW_RACE_DEFAULT;
}

static std::vector<std::string>
splitPreviewCsv(const std::string &line)
{
	std::vector<std::string> out;
	size_t start = 0;
	while(start <= line.size()){
		size_t comma = line.find(',', start);
		if(comma == std::string::npos)
			comma = line.size();
		out.push_back(trimPreviewString(line.substr(start, comma - start)));
		start = comma + 1;
		if(comma == line.size())
			break;
	}
	return out;
}

static std::vector<int>
extractPreviewInts(const std::string &line)
{
	std::vector<int> out;
	int current = 0;
	bool inNumber = false;
	for(size_t i = 0; i < line.size(); i++){
		unsigned char ch = (unsigned char)line[i];
		if(std::isdigit(ch)){
			current = current*10 + (ch - '0');
			inNumber = true;
		}else if(inNumber){
			out.push_back(current);
			current = 0;
			inNumber = false;
		}
	}
	if(inNumber)
		out.push_back(current);
	return out;
}

static int
parsePreviewZonePopulationTypeName(const std::string &value)
{
	std::string key = lowerPreviewString(value);
	if(key == "business") return PREVIEW_ZONE_BUSINESS;
	if(key == "desert") return PREVIEW_ZONE_DESERT;
	if(key == "entertainment") return PREVIEW_ZONE_ENTERTAINMENT;
	if(key == "countryside") return PREVIEW_ZONE_COUNTRYSIDE;
	if(key == "residential_rich") return PREVIEW_ZONE_RESIDENTIAL_RICH;
	if(key == "residential_average") return PREVIEW_ZONE_RESIDENTIAL_AVERAGE;
	if(key == "residential_poor") return PREVIEW_ZONE_RESIDENTIAL_POOR;
	if(key == "gangland") return PREVIEW_ZONE_GANGLAND;
	if(key == "beach") return PREVIEW_ZONE_BEACH;
	if(key == "shopping") return PREVIEW_ZONE_SHOPPING;
	if(key == "park") return PREVIEW_ZONE_PARK;
	if(key == "industrial" || key == "industry") return PREVIEW_ZONE_INDUSTRY;
	if(key == "entertainment_busy") return PREVIEW_ZONE_ENTERTAINMENT_BUSY;
	if(key == "shopping_busy") return PREVIEW_ZONE_SHOPPING_BUSY;
	if(key == "shopping_posh") return PREVIEW_ZONE_SHOPPING_POSH;
	if(key == "residential_rich_secluded") return PREVIEW_ZONE_RESIDENTIAL_RICH_SECLUDED;
	if(key == "airport") return PREVIEW_ZONE_AIRPORT;
	if(key == "golf_club") return PREVIEW_ZONE_GOLF_CLUB;
	if(key == "out_of_town_factory") return PREVIEW_ZONE_OUT_OF_TOWN_FACTORY;
	if(key == "airport_runway") return PREVIEW_ZONE_AIRPORT_RUNWAY;
	return -1;
}




static void
appendPreviewFallbackData(void)
{
	bool haveManGroup = false;
	for(size_t i = 0; i < gPreviewAnimGroups.size(); i++)
		if(rw::strcmp_ci(gPreviewAnimGroups[i].groupName, "man") == 0)
			haveManGroup = true;
	if(!haveManGroup){
		PreviewAnimGroupDef group = {};
		copyPreviewString(group.groupName, sizeof(group.groupName), "man");
		copyPreviewString(group.ifpFile, sizeof(group.ifpFile), "ped");
		copyPreviewString(group.walkAnim, sizeof(group.walkAnim), "walk_civi");
		gPreviewAnimGroups.push_back(group);
	}

	bool haveMale01 = false;
	for(size_t i = 0; i < gPreviewPedDefs.size(); i++)
		if(rw::strcmp_ci(gPreviewPedDefs[i].modelName, "male01") == 0)
			haveMale01 = true;
	if(!haveMale01){
		PreviewPedDef ped = {};
		copyPreviewString(ped.modelName, sizeof(ped.modelName), "male01");
		copyPreviewString(ped.txdName, sizeof(ped.txdName), "male01");
		copyPreviewString(ped.animGroup, sizeof(ped.animGroup), "man");
		ped.race = PREVIEW_RACE_DEFAULT;
		gPreviewPedDefs.push_back(ped);
	}
}

static bool
loadPreviewMetadata(void)
{
	if(gPreviewMetadataAttempted)
		return gPreviewMetadataLoaded;

	gPreviewMetadataAttempted = true;
	gPreviewMetadataLoaded = false;
	gPreviewMetadataFailureReason[0] = '\0';
	gPreviewAnimGroups.clear();
	gPreviewPedDefs.clear();

	std::vector<uint8> animgrpData;
	if(!loadLogicalPathData("data/animgrp.dat", animgrpData)){
		snprintf(gPreviewMetadataFailureReason, sizeof(gPreviewMetadataFailureReason), "missing_animgrp_dat");
		appendPreviewFallbackData();
		return false;
	}

	std::string animgrpText((const char*)&animgrpData[0], animgrpData.size());
	bool readingGroup = false;
	bool keepGroup = false;
	PreviewAnimGroupDef currentGroup = {};
	for(size_t start = 0; start <= animgrpText.size(); ){
		size_t end = animgrpText.find('\n', start);
		if(end == std::string::npos)
			end = animgrpText.size();
		std::string line = animgrpText.substr(start, end - start);
		if(!line.empty() && line[line.size() - 1] == '\r')
			line.resize(line.size() - 1);
		size_t comment = line.find('#');
		if(comment != std::string::npos)
			line.erase(comment);
		line = trimPreviewString(line);
		start = end + 1;
		if(line.empty())
			continue;

		if(!readingGroup){
			std::vector<std::string> parts = splitPreviewCsv(line);
			if(parts.size() < 4)
				continue;
			readingGroup = true;
			keepGroup = rw::strcmp_ci(parts[2].c_str(), "walkcycle") == 0;
			currentGroup = {};
			if(keepGroup){
				copyPreviewString(currentGroup.groupName, sizeof(currentGroup.groupName), lowerPreviewString(parts[0]));
				copyPreviewString(currentGroup.ifpFile, sizeof(currentGroup.ifpFile), lowerPreviewString(parts[1]));
			}
			continue;
		}

		if(rw::strcmp_ci(line.c_str(), "end") == 0){
			if(keepGroup && currentGroup.groupName[0] && currentGroup.walkAnim[0])
				gPreviewAnimGroups.push_back(currentGroup);
			readingGroup = false;
			keepGroup = false;
			currentGroup = {};
			continue;
		}

		if(keepGroup && currentGroup.walkAnim[0] == '\0')
			copyPreviewString(currentGroup.walkAnim, sizeof(currentGroup.walkAnim), lowerPreviewString(line));
	}

	std::vector<uint8> pedsData;
	if(!loadLogicalPathData("data/peds.ide", pedsData)){
		snprintf(gPreviewMetadataFailureReason, sizeof(gPreviewMetadataFailureReason), "missing_peds_ide");
		appendPreviewFallbackData();
		return false;
	}

	std::string pedsText((const char*)&pedsData[0], pedsData.size());
	bool inPedsBlock = false;
	for(size_t start = 0; start <= pedsText.size(); ){
		size_t end = pedsText.find('\n', start);
		if(end == std::string::npos)
			end = pedsText.size();
		std::string line = pedsText.substr(start, end - start);
		if(!line.empty() && line[line.size() - 1] == '\r')
			line.resize(line.size() - 1);
		size_t comment = line.find('#');
		if(comment != std::string::npos)
			line.erase(comment);
		line = trimPreviewString(line);
		start = end + 1;
		if(line.empty())
			continue;

		if(!inPedsBlock){
			if(rw::strcmp_ci(line.c_str(), "peds") == 0)
				inPedsBlock = true;
			continue;
		}
		if(rw::strcmp_ci(line.c_str(), "end") == 0)
			break;

		std::vector<std::string> parts = splitPreviewCsv(line);
		if(parts.size() < 6)
			continue;

		std::string modelName = lowerPreviewString(parts[1]);
		std::string txdName = lowerPreviewString(parts[2]);
		std::string animGroup = lowerPreviewString(parts[5]);
		if(modelName.empty() || txdName.empty() || animGroup.empty())
			continue;
		if(modelName == "null" || txdName == "null")
			continue;

		bool duplicate = false;
		for(size_t i = 0; i < gPreviewPedDefs.size(); i++)
			if(rw::strcmp_ci(gPreviewPedDefs[i].modelName, modelName.c_str()) == 0 &&
			   rw::strcmp_ci(gPreviewPedDefs[i].animGroup, animGroup.c_str()) == 0)
				duplicate = true;
		if(duplicate)
			continue;

		PreviewPedDef ped = {};
		copyPreviewString(ped.modelName, sizeof(ped.modelName), modelName);
		copyPreviewString(ped.txdName, sizeof(ped.txdName), txdName);
		copyPreviewString(ped.animGroup, sizeof(ped.animGroup), animGroup);
		ped.race = (uint8)findPreviewRaceFromModelName(modelName.c_str());
		gPreviewPedDefs.push_back(ped);
	}

	appendPreviewFallbackData();
	gPreviewMetadataLoaded = !gPreviewAnimGroups.empty() && !gPreviewPedDefs.empty();
	if(!gPreviewMetadataLoaded)
		snprintf(gPreviewMetadataFailureReason, sizeof(gPreviewMetadataFailureReason), "empty_preview_metadata");
	log("SAPaths: loaded preview metadata (%d ped defs, %d anim groups)\n",
		(int)gPreviewPedDefs.size(), (int)gPreviewAnimGroups.size());
	return gPreviewMetadataLoaded;
}

static bool
isPreviewSupportedVehicleType(const std::string &type)
{
	return type == "car" || type == "mtruck";
}

static int
findPreviewVehicleDefIndexByModelName(const char *modelName)
{
	for(size_t i = 0; i < gPreviewVehicleDefs.size(); i++)
		if(rw::strcmp_ci(gPreviewVehicleDefs[i].modelName, modelName) == 0)
			return (int)i;
	return -1;
}

static bool
loadPreviewVehicleMetadata(void)
{
	if(gPreviewVehicleMetadataAttempted)
		return gPreviewVehicleMetadataLoaded;

	gPreviewVehicleMetadataAttempted = true;
	gPreviewVehicleMetadataLoaded = false;
	gPreviewVehicleMetadataFailureReason[0] = '\0';
	gPreviewVehicleDefs.clear();

	std::vector<uint8> vehiclesData;
	if(!loadLogicalPathData("data/vehicles.ide", vehiclesData)){
		snprintf(gPreviewVehicleMetadataFailureReason, sizeof(gPreviewVehicleMetadataFailureReason), "missing_vehicles_ide");
		return false;
	}

	std::string vehiclesText((const char*)&vehiclesData[0], vehiclesData.size());
	bool inCarsBlock = false;
	for(size_t start = 0; start <= vehiclesText.size(); ){
		size_t end = vehiclesText.find('\n', start);
		if(end == std::string::npos)
			end = vehiclesText.size();
		std::string line = vehiclesText.substr(start, end - start);
		if(!line.empty() && line[line.size() - 1] == '\r')
			line.resize(line.size() - 1);
		size_t comment = line.find('#');
		if(comment != std::string::npos)
			line.erase(comment);
		line = trimPreviewString(line);
		start = end + 1;
		if(line.empty())
			continue;

		if(!inCarsBlock){
			if(rw::strcmp_ci(line.c_str(), "cars") == 0)
				inCarsBlock = true;
			continue;
		}
		if(rw::strcmp_ci(line.c_str(), "end") == 0)
			break;

		std::vector<std::string> parts = splitPreviewCsv(line);
		if(parts.size() < 4)
			continue;

		std::string modelName = lowerPreviewString(parts[1]);
		std::string txdName = lowerPreviewString(parts[2]);
		std::string type = lowerPreviewString(parts[3]);
		if(modelName.empty() || txdName.empty() || !isPreviewSupportedVehicleType(type))
			continue;
		if(findPreviewVehicleDefIndexByModelName(modelName.c_str()) >= 0)
			continue;

		PreviewVehicleDef vehicle = {};
		copyPreviewString(vehicle.modelName, sizeof(vehicle.modelName), modelName);
		copyPreviewString(vehicle.txdName, sizeof(vehicle.txdName), txdName);
		copyPreviewString(vehicle.type, sizeof(vehicle.type), type);
		vehicle.heavy = type == "mtruck";
		gPreviewVehicleDefs.push_back(vehicle);
	}

	gPreviewVehicleMetadataLoaded = !gPreviewVehicleDefs.empty();
	if(!gPreviewVehicleMetadataLoaded)
		snprintf(gPreviewVehicleMetadataFailureReason, sizeof(gPreviewVehicleMetadataFailureReason), "empty_vehicle_preview_metadata");
	else
		log("SAPaths: loaded preview vehicle metadata (%d supported vehicle defs)\n",
			(int)gPreviewVehicleDefs.size());
	return gPreviewVehicleMetadataLoaded;
}

static bool
loadPreviewVehicleColorData(void)
{
	if(gPreviewVehicleColorsAttempted)
		return gPreviewVehicleColorsLoaded;

	gPreviewVehicleColorsAttempted = true;
	gPreviewVehicleColorsLoaded = false;
	gPreviewVehicleColorsFailureReason[0] = '\0';
	for(int i = 0; i < 128; i++)
		gPreviewVehicleColourTable[i] = { 245, 245, 245, 255 };
	if(!loadPreviewVehicleMetadata() || gPreviewVehicleDefs.empty()){
		snprintf(gPreviewVehicleColorsFailureReason, sizeof(gPreviewVehicleColorsFailureReason), "missing_vehicle_metadata");
		return false;
	}
	for(size_t i = 0; i < gPreviewVehicleDefs.size(); i++)
		gPreviewVehicleDefs[i].colorPairs.clear();

	std::vector<uint8> carcolsData;
	if(!loadLogicalPathData("data/carcols.dat", carcolsData)){
		snprintf(gPreviewVehicleColorsFailureReason, sizeof(gPreviewVehicleColorsFailureReason), "missing_carcols_dat");
		return false;
	}

	enum {
		PREVIEW_CARCOLS_NONE,
		PREVIEW_CARCOLS_COL,
		PREVIEW_CARCOLS_CAR
	} mode = PREVIEW_CARCOLS_NONE;
	std::string carcolsText((const char*)&carcolsData[0], carcolsData.size());
	int paletteIndex = 0;
	int vehiclesWithColors = 0;
	for(size_t start = 0; start <= carcolsText.size(); ){
		size_t end = carcolsText.find('\n', start);
		if(end == std::string::npos)
			end = carcolsText.size();
		std::string line = carcolsText.substr(start, end - start);
		if(!line.empty() && line[line.size() - 1] == '\r')
			line.resize(line.size() - 1);
		line = trimPreviewString(stripPreviewLineComment(line));
		start = end + 1;
		if(line.empty())
			continue;

		if(rw::strcmp_ci(line.c_str(), "col") == 0){
			mode = PREVIEW_CARCOLS_COL;
			continue;
		}
		if(rw::strcmp_ci(line.c_str(), "car") == 0){
			mode = PREVIEW_CARCOLS_CAR;
			continue;
		}
		if(rw::strcmp_ci(line.c_str(), "end") == 0){
			mode = PREVIEW_CARCOLS_NONE;
			continue;
		}

		if(mode == PREVIEW_CARCOLS_COL){
			std::vector<int> numbers = extractPreviewInts(line);
			if(numbers.size() < 3 || paletteIndex >= 128)
				continue;
			gPreviewVehicleColourTable[paletteIndex++] = {
				(uint8)clamp(numbers[0], 0, 255),
				(uint8)clamp(numbers[1], 0, 255),
				(uint8)clamp(numbers[2], 0, 255),
				255
			};
			continue;
		}

		if(mode == PREVIEW_CARCOLS_CAR){
			size_t comma = line.find(',');
			if(comma == std::string::npos)
				continue;
			std::string modelName = lowerPreviewString(trimPreviewString(line.substr(0, comma)));
			if(modelName.empty())
				continue;
			int vehicleDefIndex = findPreviewVehicleDefIndexByModelName(modelName.c_str());
			if(vehicleDefIndex < 0)
				continue;
			std::vector<int> numbers = extractPreviewInts(line.substr(comma + 1));
			PreviewVehicleDef &vehicleDef = gPreviewVehicleDefs[vehicleDefIndex];
			size_t previousCount = vehicleDef.colorPairs.size();
			for(size_t i = 0; i + 1 < numbers.size(); i += 2){
				uint8 primary = (uint8)clamp(numbers[i], 0, 127);
				uint8 secondary = (uint8)clamp(numbers[i + 1], 0, 127);
				uint32 packed = (uint32)primary |
					((uint32)secondary << 8) |
					((uint32)primary << 16) |
					((uint32)secondary << 24);
				vehicleDef.colorPairs.push_back(packed);
			}
			if(previousCount == 0 && !vehicleDef.colorPairs.empty())
				vehiclesWithColors++;
		}
	}

	gPreviewVehicleColorsLoaded = paletteIndex > 0;
	if(!gPreviewVehicleColorsLoaded)
		snprintf(gPreviewVehicleColorsFailureReason, sizeof(gPreviewVehicleColorsFailureReason), "empty_vehicle_color_data");
	else
		log("SAPaths: loaded preview vehicle colors (%d palette entries, %d vehicle models)\n",
			paletteIndex, vehiclesWithColors);
	return gPreviewVehicleColorsLoaded;
}

static PreviewZoneState*
findPreviewZoneState(const char *label)
{
	for(size_t i = 0; i < gPreviewZoneStates.size(); i++)
		if(rw::strcmp_ci(gPreviewZoneStates[i].label, label) == 0)
			return &gPreviewZoneStates[i];
	return nil;
}

static int
findPreviewPedDefIndexByModelName(const char *modelName)
{
	for(size_t i = 0; i < gPreviewPedDefs.size(); i++)
		if(rw::strcmp_ci(gPreviewPedDefs[i].modelName, modelName) == 0)
			return (int)i;
	return -1;
}

static bool
loadPreviewPopulationData(void)
{
	if(gPreviewPopulationAttempted)
		return gPreviewPopulationLoaded;

	gPreviewPopulationAttempted = true;
	gPreviewPopulationLoaded = false;
	gPreviewPopulationFailureReason[0] = '\0';
	memset(gPreviewPopcycle, 0, sizeof(gPreviewPopcycle));
	gPreviewPedGroups.clear();
	gPreviewInfoZones.clear();
	gPreviewMapZones.clear();
	gPreviewZoneStates.clear();

	std::vector<uint8> popcycleData;
	if(!loadLogicalPathData("data/popcycle.dat", popcycleData)){
		snprintf(gPreviewPopulationFailureReason, sizeof(gPreviewPopulationFailureReason), "missing_popcycle_dat");
		return false;
	}

	std::string popcycleText((const char*)&popcycleData[0], popcycleData.size());
	int currentZoneType = -1;
	int currentDayset = -1;
	int currentSlot = 0;
	for(size_t start = 0; start <= popcycleText.size(); ){
		size_t end = popcycleText.find('\n', start);
		if(end == std::string::npos)
			end = popcycleText.size();
		std::string rawLine = popcycleText.substr(start, end - start);
		if(!rawLine.empty() && rawLine[rawLine.size() - 1] == '\r')
			rawLine.resize(rawLine.size() - 1);
		std::string trimmed = trimPreviewString(rawLine);
		start = end + 1;
		if(trimmed.empty())
			continue;

		if(trimmed.find("//") == 0){
			std::string comment = trimPreviewString(trimmed.substr(2));
			if(comment == "Weekday"){
				currentDayset = 0;
				currentSlot = 0;
				continue;
			}
			if(comment == "Weekend"){
				currentDayset = 1;
				currentSlot = 0;
				continue;
			}
			if(!comment.empty() && std::isupper((unsigned char)comment[0])){
				size_t dash = comment.find('-');
				if(dash != std::string::npos)
					comment = trimPreviewString(comment.substr(0, dash));
				currentZoneType = parsePreviewZonePopulationTypeName(lowerPreviewString(comment));
			}
			continue;
		}

		std::string line = trimPreviewString(stripPreviewLineComment(rawLine));
		if(line.empty() || currentZoneType < 0 || currentDayset < 0 || currentSlot >= PREVIEW_POP_TIMESLOTS)
			continue;

		std::vector<std::string> parts = splitPreviewWhitespace(line);
		if(parts.size() < 6 + PREVIEW_POP_GROUP_COUNT)
			continue;

		PreviewPopcycleSlot &slot = gPreviewPopcycle[currentZoneType][currentDayset][currentSlot++];
		slot.maxPeds = (uint8)clamp(std::atoi(parts[0].c_str()), 0, 255);
		slot.maxCars = (uint8)clamp(std::atoi(parts[1].c_str()), 0, 255);
		slot.percDealers = (uint8)clamp(std::atoi(parts[2].c_str()), 0, 255);
		slot.percGang = (uint8)clamp(std::atoi(parts[3].c_str()), 0, 255);
		slot.percCops = (uint8)clamp(std::atoi(parts[4].c_str()), 0, 255);
		slot.percOther = (uint8)clamp(std::atoi(parts[5].c_str()), 0, 255);
		for(int i = 0; i < PREVIEW_POP_GROUP_COUNT; i++)
			slot.groupPerc[i] = (uint8)clamp(std::atoi(parts[6 + i].c_str()), 0, 255);
	}

	std::vector<uint8> pedgrpData;
	if(!loadLogicalPathData("data/pedgrp.dat", pedgrpData)){
		snprintf(gPreviewPopulationFailureReason, sizeof(gPreviewPopulationFailureReason), "missing_pedgrp_dat");
		return false;
	}

	std::string pedgrpText((const char*)&pedgrpData[0], pedgrpData.size());
	for(size_t start = 0; start <= pedgrpText.size(); ){
		size_t end = pedgrpText.find('\n', start);
		if(end == std::string::npos)
			end = pedgrpText.size();
		std::string rawLine = pedgrpText.substr(start, end - start);
		if(!rawLine.empty() && rawLine[rawLine.size() - 1] == '\r')
			rawLine.resize(rawLine.size() - 1);
		start = end + 1;

		std::string line = trimPreviewString(stripPreviewLineComment(rawLine));
		if(line.empty())
			continue;

		PreviewPedGroup group;
		std::vector<std::string> parts = splitPreviewCsv(line);
		for(size_t i = 0; i < parts.size(); i++){
			std::string model = lowerPreviewString(parts[i]);
			if(model.empty())
				continue;
			group.modelNames.push_back(model);
		}
		if(!group.modelNames.empty())
			gPreviewPedGroups.push_back(group);
	}

	std::vector<uint8> infoZonData;
	if(!loadLogicalPathData("data/info.zon", infoZonData)){
		snprintf(gPreviewPopulationFailureReason, sizeof(gPreviewPopulationFailureReason), "missing_info_zon");
		return false;
	}

	std::string infoZonText((const char*)&infoZonData[0], infoZonData.size());
	for(size_t start = 0; start <= infoZonText.size(); ){
		size_t end = infoZonText.find('\n', start);
		if(end == std::string::npos)
			end = infoZonText.size();
		std::string rawLine = infoZonText.substr(start, end - start);
		if(!rawLine.empty() && rawLine[rawLine.size() - 1] == '\r')
			rawLine.resize(rawLine.size() - 1);
		start = end + 1;

		std::string line = trimPreviewString(stripPreviewLineComment(rawLine));
		if(line.empty() || rw::strcmp_ci(line.c_str(), "zone") == 0 || rw::strcmp_ci(line.c_str(), "end") == 0)
			continue;

		std::vector<std::string> parts = splitPreviewCsv(line);
		if(parts.size() < 10)
			continue;

		PreviewZoneBox zone = {};
		copyPreviewString(zone.label, sizeof(zone.label), parts[0]);
		zone.minx = std::strtof(parts[2].c_str(), nil);
		zone.miny = std::strtof(parts[3].c_str(), nil);
		zone.minz = std::strtof(parts[4].c_str(), nil);
		zone.maxx = std::strtof(parts[5].c_str(), nil);
		zone.maxy = std::strtof(parts[6].c_str(), nil);
		zone.maxz = std::strtof(parts[7].c_str(), nil);
		zone.area = (zone.maxx - zone.minx) * (zone.maxy - zone.miny) * max(1.0f, zone.maxz - zone.minz);
		zone.level = std::atoi(parts[8].c_str());
		gPreviewInfoZones.push_back(zone);

		PreviewZoneState state = {};
		copyPreviewString(state.label, sizeof(state.label), parts[0]);
		state.popType = PREVIEW_ZONE_RESIDENTIAL_AVERAGE;
		state.raceMask = 0x0Fu;
		state.noCops = false;
		state.dealerStrength = 0;
		memset(state.gangStrength, 0, sizeof(state.gangStrength));
		gPreviewZoneStates.push_back(state);
	}

	std::vector<uint8> mapZonData;
	if(loadLogicalPathData("data/map.zon", mapZonData)){
		std::string mapZonText((const char*)&mapZonData[0], mapZonData.size());
		for(size_t start = 0; start <= mapZonText.size(); ){
			size_t end = mapZonText.find('\n', start);
			if(end == std::string::npos)
				end = mapZonText.size();
			std::string rawLine = mapZonText.substr(start, end - start);
			if(!rawLine.empty() && rawLine[rawLine.size() - 1] == '\r')
				rawLine.resize(rawLine.size() - 1);
			start = end + 1;

			std::string line = trimPreviewString(stripPreviewLineComment(rawLine));
			if(line.empty() || rw::strcmp_ci(line.c_str(), "zone") == 0 || rw::strcmp_ci(line.c_str(), "end") == 0)
				continue;

			std::vector<std::string> parts = splitPreviewCsv(line);
			if(parts.size() < 10)
				continue;

			PreviewZoneBox zone = {};
			copyPreviewString(zone.label, sizeof(zone.label), parts[0]);
			zone.minx = std::strtof(parts[2].c_str(), nil);
			zone.miny = std::strtof(parts[3].c_str(), nil);
			zone.minz = std::strtof(parts[4].c_str(), nil);
			zone.maxx = std::strtof(parts[5].c_str(), nil);
			zone.maxy = std::strtof(parts[6].c_str(), nil);
			zone.maxz = std::strtof(parts[7].c_str(), nil);
			zone.area = (zone.maxx - zone.minx) * (zone.maxy - zone.miny) * max(1.0f, zone.maxz - zone.minz);
			zone.level = std::atoi(parts[8].c_str());
			gPreviewMapZones.push_back(zone);
		}
	}

	applyPreviewZoneSettingsFromScm();

	gPreviewPopulationLoaded =
		!gPreviewPedGroups.empty() &&
		!gPreviewInfoZones.empty() &&
		gPreviewPedGroups.size() >= 57;
	if(!gPreviewPopulationLoaded)
		snprintf(gPreviewPopulationFailureReason, sizeof(gPreviewPopulationFailureReason), "incomplete_population_data");
	else
		log("SAPaths: loaded preview population data (%d ped groups, %d info zones)\n",
			(int)gPreviewPedGroups.size(), (int)gPreviewInfoZones.size());
	return gPreviewPopulationLoaded;
}

static bool
loadPreviewVehiclePopulationData(void)
{
	if(gPreviewVehiclePopulationAttempted)
		return gPreviewVehiclePopulationLoaded;

	gPreviewVehiclePopulationAttempted = true;
	gPreviewVehiclePopulationLoaded = false;
	gPreviewVehiclePopulationFailureReason[0] = '\0';
	gPreviewCarGroups.clear();

	if(!loadPreviewPopulationData()){
		snprintf(gPreviewVehiclePopulationFailureReason, sizeof(gPreviewVehiclePopulationFailureReason), "missing_base_population_data");
		return false;
	}

	std::vector<uint8> cargrpData;
	if(!loadLogicalPathData("data/cargrp.dat", cargrpData)){
		snprintf(gPreviewVehiclePopulationFailureReason, sizeof(gPreviewVehiclePopulationFailureReason), "missing_cargrp_dat");
		return false;
	}

	std::string cargrpText((const char*)&cargrpData[0], cargrpData.size());
	for(size_t start = 0; start <= cargrpText.size(); ){
		size_t end = cargrpText.find('\n', start);
		if(end == std::string::npos)
			end = cargrpText.size();
		std::string rawLine = cargrpText.substr(start, end - start);
		if(!rawLine.empty() && rawLine[rawLine.size() - 1] == '\r')
			rawLine.resize(rawLine.size() - 1);
		start = end + 1;

		std::string line = trimPreviewString(stripPreviewLineComment(rawLine));
		if(line.empty())
			continue;

		PreviewCarGroup group;
		std::vector<std::string> parts = splitPreviewCsv(line);
		for(size_t i = 0; i < parts.size(); i++){
			std::string model = lowerPreviewString(parts[i]);
			if(model.empty())
				continue;
			group.modelNames.push_back(model);
		}
		if(!group.modelNames.empty())
			gPreviewCarGroups.push_back(group);
	}

	gPreviewVehiclePopulationLoaded = gPreviewCarGroups.size() >= 29;
	if(!gPreviewVehiclePopulationLoaded)
		snprintf(gPreviewVehiclePopulationFailureReason, sizeof(gPreviewVehiclePopulationFailureReason), "incomplete_cargrp_data");
	else
		log("SAPaths: loaded preview vehicle population data (%d car groups)\n",
			(int)gPreviewCarGroups.size());
	return gPreviewVehiclePopulationLoaded;
}

static int
findPreviewAnimGroupIndex(const char *groupName)
{
	for(size_t i = 0; i < gPreviewAnimGroups.size(); i++)
		if(rw::strcmp_ci(gPreviewAnimGroups[i].groupName, groupName) == 0)
			return (int)i;
	return -1;
}

static int
findPreviewWalkCycleIndex(const char *groupName)
{
	for(size_t i = 0; i < gPreviewWalkCycles.size(); i++)
		if(rw::strcmp_ci(gPreviewWalkCycles[i].groupName, groupName) == 0)
			return (int)i;
	return -1;
}

static int
findPreviewPedAssetIndex(const char *modelName, const char *txdName, const char *animGroup)
{
	for(size_t i = 0; i < gPreviewPedAssetCache.size(); i++)
		if(rw::strcmp_ci(gPreviewPedAssetCache[i].modelName, modelName) == 0 &&
		   rw::strcmp_ci(gPreviewPedAssetCache[i].txdName, txdName) == 0 &&
		   rw::strcmp_ci(gPreviewPedAssetCache[i].animGroup, animGroup) == 0)
			return (int)i;
	return -1;
}

static int
findPreviewVehicleAssetIndex(const char *modelName, const char *txdName)
{
	for(size_t i = 0; i < gPreviewVehicleAssetCache.size(); i++)
		if(rw::strcmp_ci(gPreviewVehicleAssetCache[i].modelName, modelName) == 0 &&
		   rw::strcmp_ci(gPreviewVehicleAssetCache[i].txdName, txdName) == 0)
			return (int)i;
	return -1;
}

static rw::TexDictionary*
loadPreviewTextureDictionary(const char *logicalPath)
{
	std::vector<uint8> txdData;
	if(!loadLogicalPathData(logicalPath, txdData))
		return nil;

	rw::StreamMemory txdStream;
	txdStream.open(&txdData[0], txdData.size());
	rw::TexDictionary *txd = nil;
	if(findChunk(&txdStream, rw::ID_TEXDICTIONARY, nil, nil)){
		txd = rw::TexDictionary::streamRead(&txdStream);
		if(txd)
			ConvertTxd(txd);
	}
	txdStream.close();
	return txd;
}

static void
mergePreviewTextureDictionary(rw::TexDictionary *dst, rw::TexDictionary *src)
{
	if(dst == nil || src == nil)
		return;
	FORLIST(lnk, src->textures)
		dst->addFront(rw::Texture::fromDict(lnk));
}

static rw::TexDictionary*
loadPreviewVehicleTextureDictionary(const char *txdName)
{
	char txdPath[128];
	if(snprintf(txdPath, sizeof(txdPath), "models/gta3.img/%s.txd", txdName) >= (int)sizeof(txdPath))
		return nil;

	rw::TexDictionary *sharedTxd = loadPreviewTextureDictionary("models/generic/vehicle.txd");
	rw::TexDictionary *modelTxd = loadPreviewTextureDictionary(txdPath);
	if(sharedTxd == nil && modelTxd == nil)
		return nil;

	rw::TexDictionary *combined = rw::TexDictionary::create();
	if(sharedTxd){
		mergePreviewTextureDictionary(combined, sharedTxd);
		sharedTxd->destroy();
	}
	if(modelTxd){
		mergePreviewTextureDictionary(combined, modelTxd);
		modelTxd->destroy();
	}
	return combined;
}

static const PreviewZoneBox*
findPreviewSmallestZone(const std::vector<PreviewZoneBox> &zones, const rw::V3d &pos)
{
	const PreviewZoneBox *best = nil;
	float bestArea = 0.0f;
	for(size_t i = 0; i < zones.size(); i++){
		const PreviewZoneBox &zone = zones[i];
		if(pos.x < zone.minx || pos.x > zone.maxx ||
		   pos.y < zone.miny || pos.y > zone.maxy ||
		   pos.z < zone.minz || pos.z > zone.maxz)
			continue;
		if(best == nil || zone.area < bestArea){
			best = &zone;
			bestArea = zone.area;
		}
	}
	return best;
}

static int
getPreviewWorldZoneIndexForPosition(const rw::V3d &pos)
{
	const PreviewZoneBox *zone = findPreviewSmallestZone(gPreviewMapZones, pos);
	if(zone == nil)
		return 0;
	switch(zone->level){
	case 2: return 1;
	case 3: return 2;
	default: return 0;
	}
}

static const PreviewZoneState*
getPreviewZoneStateForPosition(const rw::V3d &pos)
{
	const PreviewZoneBox *zone = findPreviewSmallestZone(gPreviewInfoZones, pos);
	return zone ? findPreviewZoneState(zone->label) : nil;
}

static int
getPreviewCurrentWeekendIndex(void)
{
	time_t now = time(nil);
	struct tm localTm;
#if defined(_WIN32)
	localtime_s(&localTm, &now);
#else
	localtime_r(&now, &localTm);
#endif
	switch(localTm.tm_wday){
	case 0: return 1;
	case 1: return currentHour >= 20 ? 1 : 0;
	case 6: return currentHour >= 20 ? 1 : 0;
	default: return 0;
	}
}

static const PreviewPopcycleSlot*
getPreviewPopcycleSlotForPosition(const rw::V3d &pos, const PreviewZoneState **outState)
{
	if(outState)
		*outState = nil;
	if(!loadPreviewPopulationData())
		return nil;

	const PreviewZoneState *state = getPreviewZoneStateForPosition(pos);
	if(state == nil)
		return nil;
	if(outState)
		*outState = state;
	if(state->popType < 0 || state->popType >= PREVIEW_POP_ZONE_COUNT)
		return nil;
	return &gPreviewPopcycle[state->popType][getPreviewCurrentWeekendIndex()][clamp(currentHour / 2, 0, PREVIEW_POP_TIMESLOTS - 1)];
}

static int
getPreviewPedGroupIndex(int popGroup, int worldZone)
{
	switch(popGroup){
	case 0: return worldZone;
	case 1: return 3 + worldZone;
	case 2: return 6 + worldZone;
	case 3: return 9;
	case 4: return 10;
	case 5: return 11 + worldZone;
	case 6: return 14 + worldZone;
	case 7: return 17 + worldZone;
	case 8: return 20 + worldZone;
	case 9: return 23 + worldZone;
	case 10: return 26 + worldZone;
	case 11: return 29;
	case 12: return 30 + worldZone;
	case 13: return 33 + worldZone;
	case 14: return 36 + worldZone;
	case 15: return 39;
	case 16: return 40;
	case 17: return 41;
	default: return -1;
	}
}

static int
choosePreviewPedDefFromGroup(int pedGroupIndex, uint8 raceMask, uint32 &seed)
{
	if(pedGroupIndex < 0 || pedGroupIndex >= (int)gPreviewPedGroups.size())
		return -1;
	const PreviewPedGroup &group = gPreviewPedGroups[pedGroupIndex];
	if(group.modelNames.empty())
		return -1;

	for(int tries = 0; tries < (int)group.modelNames.size(); tries++){
		int modelIndex = (int)(previewSeedFloat01(seed) * group.modelNames.size());
		modelIndex = clamp(modelIndex, 0, (int)group.modelNames.size() - 1);
		int pedDefIndex = findPreviewPedDefIndexByModelName(group.modelNames[modelIndex].c_str());
		if(pedDefIndex < 0)
			continue;
		const PreviewPedDef &pedDef = gPreviewPedDefs[pedDefIndex];
		if(pedDef.race != PREVIEW_RACE_DEFAULT && (raceMask & previewRaceMaskFromRace(pedDef.race)) == 0)
			continue;
		return pedDefIndex;
	}
	return -1;
}

static int
choosePreviewCopPedDef(int popType, int worldZone)
{
	const char *modelName = "lapd1";
	if(popType == PREVIEW_ZONE_DESERT)
		modelName = "dsher";
	else if(popType == PREVIEW_ZONE_COUNTRYSIDE || popType == PREVIEW_ZONE_OUT_OF_TOWN_FACTORY)
		modelName = "csher";
	else if(worldZone == 1)
		modelName = "sfpd1";
	else if(worldZone == 2)
		modelName = "lvpd1";
	return findPreviewPedDefIndexByModelName(modelName);
}

static int
choosePreviewPedDefForPosition(const rw::V3d &pos, uint32 &seed)
{
	const PreviewZoneState *state = nil;
	const PreviewPopcycleSlot *slot = getPreviewPopcycleSlotForPosition(pos, &state);
	if(slot == nil || state == nil)
		return -1;

	const int worldZone = getPreviewWorldZoneIndexForPosition(pos);
	const float gangDensity = (float)(
		state->gangStrength[0] + state->gangStrength[1] + state->gangStrength[2] + state->gangStrength[3] +
		state->gangStrength[4] + state->gangStrength[5] + state->gangStrength[6] + state->gangStrength[7] +
		state->gangStrength[8] + state->gangStrength[9]
	);
	float dealerFactor = max(0.1f, state->dealerStrength / 100.0f);
	float gangFactor = min(0.5f, gangDensity / 100.0f);
	float copsFactor = state->noCops ? 0.0f :
		(gangFactor >= 0.15f ? max(0.03f, 0.3f - gangFactor) : max(0.02f, gangFactor));
	float otherFactor = max(0.0f, 1.0f - (dealerFactor + gangFactor + copsFactor));

	float dealerWeight = slot->percDealers * dealerFactor;
	float gangWeight = slot->percGang * gangFactor;
	float copsWeight = slot->percCops * copsFactor;
	float otherWeight = slot->percOther * otherFactor;
	float totalWeight = dealerWeight + gangWeight + copsWeight + otherWeight;
	if(totalWeight <= 0.001f)
		otherWeight = totalWeight = 1.0f;

	float roll = previewSeedFloat01(seed) * totalWeight;
	if(roll < otherWeight){
		int totalGroupWeight = 0;
		for(int i = 0; i < PREVIEW_POP_GROUP_COUNT; i++)
			totalGroupWeight += slot->groupPerc[i];
		if(totalGroupWeight <= 0)
			totalGroupWeight = PREVIEW_POP_GROUP_COUNT;
		int choice = (int)(previewSeedFloat01(seed) * totalGroupWeight);
		for(int group = 0; group < PREVIEW_POP_GROUP_COUNT; group++){
			int weight = slot->groupPerc[group];
			if(totalGroupWeight == PREVIEW_POP_GROUP_COUNT)
				weight = 1;
			if(choice < weight)
				return choosePreviewPedDefFromGroup(getPreviewPedGroupIndex(group, worldZone), state->raceMask, seed);
			choice -= weight;
		}
	}else{
		roll -= otherWeight;
		if(roll < copsWeight){
			int pedDef = choosePreviewCopPedDef(state->popType, worldZone);
			if(pedDef >= 0)
				return pedDef;
		}else{
			roll -= copsWeight;
			if(roll < dealerWeight){
				int pedDef = choosePreviewPedDefFromGroup(52, state->raceMask, seed);
				if(pedDef >= 0)
					return pedDef;
			}else{
				int sumGang = 0;
				for(int i = 0; i < 10; i++)
					sumGang += state->gangStrength[i];
				if(sumGang > 0){
					int choice = (int)(previewSeedFloat01(seed) * sumGang);
					for(int i = 0; i < 10; i++){
						if(choice < state->gangStrength[i])
							return choosePreviewPedDefFromGroup(42 + i, state->raceMask, seed);
						choice -= state->gangStrength[i];
					}
				}
			}
		}
	}

	return -1;
}

static int
choosePreviewVehicleDefFromGroup(int carGroupIndex, uint32 &seed)
{
	if(carGroupIndex < 0 || carGroupIndex >= (int)gPreviewCarGroups.size())
		return -1;
	const PreviewCarGroup &group = gPreviewCarGroups[carGroupIndex];
	if(group.modelNames.empty())
		return -1;

	for(int tries = 0; tries < (int)group.modelNames.size(); tries++){
		int modelIndex = (int)(previewSeedFloat01(seed) * group.modelNames.size());
		modelIndex = clamp(modelIndex, 0, (int)group.modelNames.size() - 1);
		int vehicleDefIndex = findPreviewVehicleDefIndexByModelName(group.modelNames[modelIndex].c_str());
		if(vehicleDefIndex >= 0)
			return vehicleDefIndex;
	}
	return -1;
}

static int
choosePreviewPoliceVehicleDef(int popType, int worldZone)
{
	const char *modelName = "copcarla";
	if(popType == PREVIEW_ZONE_DESERT || popType == PREVIEW_ZONE_COUNTRYSIDE || popType == PREVIEW_ZONE_OUT_OF_TOWN_FACTORY)
		modelName = "copcarru";
	else if(worldZone == 1)
		modelName = "copcarsf";
	else if(worldZone == 2)
		modelName = "copcarvg";
	return findPreviewVehicleDefIndexByModelName(modelName);
}

static int
choosePreviewVehicleDefForPosition(const rw::V3d &pos, uint32 &seed)
{
	if(!loadPreviewVehicleMetadata() || !loadPreviewVehiclePopulationData())
		return -1;

	const PreviewZoneState *state = nil;
	const PreviewPopcycleSlot *slot = getPreviewPopcycleSlotForPosition(pos, &state);
	if(slot == nil || state == nil)
		return -1;

	const int worldZone = getPreviewWorldZoneIndexForPosition(pos);
	const float gangDensity = (float)(
		state->gangStrength[0] + state->gangStrength[1] + state->gangStrength[2] + state->gangStrength[3] +
		state->gangStrength[4] + state->gangStrength[5] + state->gangStrength[6] + state->gangStrength[7] +
		state->gangStrength[8] + state->gangStrength[9]
	);
	float dealerFactor = max(0.1f, state->dealerStrength / 100.0f);
	float gangFactor = min(0.5f, gangDensity / 100.0f);
	float copsFactor = state->noCops ? 0.0f :
		(gangFactor >= 0.15f ? max(0.03f, 0.3f - gangFactor) : max(0.02f, gangFactor));
	float otherFactor = max(0.0f, 1.0f - (dealerFactor + gangFactor + copsFactor));

	float dealerWeight = slot->percDealers * dealerFactor;
	float gangWeight = slot->percGang * gangFactor;
	float copsWeight = slot->percCops * copsFactor;
	float otherWeight = slot->percOther * otherFactor;
	float totalWeight = dealerWeight + gangWeight + copsWeight + otherWeight;
	if(totalWeight <= 0.001f)
		otherWeight = totalWeight = 1.0f;

	float roll = previewSeedFloat01(seed) * totalWeight;
	if(roll < otherWeight){
		int totalGroupWeight = 0;
		for(int i = 0; i < PREVIEW_CAR_GROUP_OTHER_COUNT; i++)
			totalGroupWeight += slot->groupPerc[i];
		if(totalGroupWeight <= 0)
			totalGroupWeight = PREVIEW_CAR_GROUP_OTHER_COUNT;
		int choice = (int)(previewSeedFloat01(seed) * totalGroupWeight);
		for(int group = 0; group < PREVIEW_CAR_GROUP_OTHER_COUNT; group++){
			int weight = slot->groupPerc[group];
			if(totalGroupWeight == PREVIEW_CAR_GROUP_OTHER_COUNT)
				weight = 1;
			if(choice < weight)
				return choosePreviewVehicleDefFromGroup(group, seed);
			choice -= weight;
		}
	}else{
		roll -= otherWeight;
		if(roll < copsWeight){
			int vehicleDef = choosePreviewPoliceVehicleDef(state->popType, worldZone);
			if(vehicleDef >= 0)
				return vehicleDef;
		}else{
			roll -= copsWeight;
			if(roll < dealerWeight){
				int vehicleDef = choosePreviewVehicleDefFromGroup(PREVIEW_CAR_GROUP_DEALERS, seed);
				if(vehicleDef >= 0)
					return vehicleDef;
			}else{
				int sumGang = 0;
				for(int i = 0; i < 10; i++)
					sumGang += state->gangStrength[i];
				if(sumGang > 0){
					int choice = (int)(previewSeedFloat01(seed) * sumGang);
					for(int i = 0; i < 10; i++){
						if(choice < state->gangStrength[i])
							return choosePreviewVehicleDefFromGroup(PREVIEW_CAR_GROUP_GANG_BASE + i, seed);
						choice -= state->gangStrength[i];
					}
				}
			}
		}
	}

	return -1;
}

static float
getPreviewTrafficVehicleFitWeight(const PreviewVehicleDef &vehicleDef, const Node *node, const DiskCarPathLink *navi)
{
	if(node == nil)
		return 1.0f;

	float roadWidth = node->width();
	int totalLanes = 0;
	if(navi)
		totalLanes = getNaviSameLanes(*navi) + getNaviOppositeLanes(*navi);

	bool narrowRoad = roadWidth <= 7.5f || totalLanes <= 2;
	bool wideRoad = roadWidth >= 12.0f || totalLanes >= 4;
	bool industrialRoad = node->highway();
	bool localRoad = node->notHighway();

	float weight = 1.0f;
	if(vehicleDef.heavy){
		if(narrowRoad)
			weight *= 0.12f;
		else if(localRoad)
			weight *= 0.35f;
		else if(wideRoad)
			weight *= 1.15f;
		if(industrialRoad)
			weight *= 1.25f;
	}else{
		if(narrowRoad)
			weight *= 1.15f;
		if(localRoad)
			weight *= 1.10f;
		if(wideRoad)
			weight *= 0.9f;
	}

	return weight;
}

static int
choosePreviewVehicleDefForTrafficContext(const rw::V3d &pos, const Node *node, const DiskCarPathLink *navi, uint32 &seed)
{
	int fallback = -1;
	for(int attempts = 0; attempts < 12; attempts++){
		int vehicleDefIndex = choosePreviewVehicleDefForPosition(pos, seed);
		if(vehicleDefIndex < 0)
			break;
		if(fallback < 0)
			fallback = vehicleDefIndex;
		const PreviewVehicleDef &vehicleDef = gPreviewVehicleDefs[vehicleDefIndex];
		float fitWeight = getPreviewTrafficVehicleFitWeight(vehicleDef, node, navi);
		if(fitWeight >= 0.999f || previewSeedFloat01(seed) < fitWeight)
			return vehicleDefIndex;
	}

	float totalWeight = 0.0f;
	for(size_t i = 0; i < gPreviewVehicleDefs.size(); i++)
		totalWeight += getPreviewTrafficVehicleFitWeight(gPreviewVehicleDefs[i], node, navi);
	if(totalWeight > 0.001f){
		float roll = previewSeedFloat01(seed) * totalWeight;
		for(size_t i = 0; i < gPreviewVehicleDefs.size(); i++){
			float weight = getPreviewTrafficVehicleFitWeight(gPreviewVehicleDefs[i], node, navi);
			if(roll < weight)
				return (int)i;
			roll -= weight;
		}
	}

	return fallback;
}

static uint8
choosePreviewFallbackVehicleColorIndex(uint32 &seed)
{
	int colorIndex = 1 + (int)(previewSeedFloat01(seed) * 125.0f);
	colorIndex = clamp(colorIndex, 1, 125);
	if(colorIndex == 126)
		colorIndex = 1;
	return (uint8)colorIndex;
}

static void
choosePreviewVehicleColorIndices(const PreviewVehicleDef &vehicleDef, uint32 &seed, uint8 outColors[4])
{
	if(outColors == nil)
		return;
	if(loadPreviewVehicleColorData() && !vehicleDef.colorPairs.empty()){
		int pairIndex = clamp((int)(previewSeedFloat01(seed) * vehicleDef.colorPairs.size()), 0, (int)vehicleDef.colorPairs.size() - 1);
		uint32 packed = vehicleDef.colorPairs[pairIndex];
		outColors[0] = (uint8)(packed & 0xFF);
		outColors[1] = (uint8)((packed >> 8) & 0xFF);
		outColors[2] = (uint8)((packed >> 16) & 0xFF);
		outColors[3] = (uint8)((packed >> 24) & 0xFF);
		return;
	}

	outColors[0] = choosePreviewFallbackVehicleColorIndex(seed);
	outColors[1] = choosePreviewFallbackVehicleColorIndex(seed);
	outColors[2] = outColors[0];
	outColors[3] = outColors[1];
}

static uint32
advancePreviewSeed(uint32 &seed)
{
	seed = seed*1664525u + 1013904223u;
	return seed;
}

static float
previewSeedFloat01(uint32 &seed)
{
	return (advancePreviewSeed(seed) & 0x00FFFFFF) / 16777216.0f;
}

static rw::V3d
lerpV3d(const rw::V3d &a, const rw::V3d &b, float t)
{
	return add(scale(a, 1.0f - t), scale(b, t));
}

static rw::Quat
normalizePreviewQuat(const rw::Quat &q)
{
	float len = std::sqrt(q.x*q.x + q.y*q.y + q.z*q.z + q.w*q.w);
	if(len < 0.0001f)
		return rw::makeQuat(1.0f, 0.0f, 0.0f, 0.0f);
	return scale(q, 1.0f/len);
}

static bool
readIfpChunkHeader(const std::vector<uint8> &data, size_t *offset, IfpChunkHeader *header)
{
	const uint8 *bytes = data.empty() ? nil : &data[0];
	return readExact(bytes, data.size(), offset, header, sizeof(*header));
}

static bool
readRoundedChunkData(const std::vector<uint8> &data, size_t *offset, uint32 size, std::vector<uint8> &out)
{
	size_t rounded = (size + 3) & ~3;
	out.resize(rounded);
	if(rounded == 0)
		return true;
	const uint8 *bytes = data.empty() ? nil : &data[0];
	return readExact(bytes, data.size(), offset, &out[0], rounded);
}

static rw::Clump*
loadRwClumpFromMemory(rw::Stream *stream)
{
	using namespace rw;

	rw::Clump *clump = nil;
	ChunkHeaderInfo header;
	readChunkHeaderInfo(stream, &header);
	UVAnimDictionary *prev = currentUVAnimDictionary;
	if(header.type == ID_UVANIMDICT){
		UVAnimDictionary *dict = UVAnimDictionary::streamRead(stream);
		currentUVAnimDictionary = dict;
		readChunkHeaderInfo(stream, &header);
	}
	if(header.type == ID_CLUMP)
		clump = Clump::streamRead(stream);
	currentUVAnimDictionary = prev;
	return clump;
}

static void
setupPreviewAtomic(rw::Atomic *atm)
{
	if(atm == nil || atm->geometry == nil)
		return;
	gta::attachCustomPipelines(atm);
	int32 driver = rw::platform;
	int32 platform = rw::findPlatform(atm);
	if(platform){
		rw::platform = platform;
		rw::switchPipes(atm, rw::platform);
	}
	if(atm->geometry->flags & rw::Geometry::NATIVE)
		atm->uninstance();
	rw::ps2::unconvertADC(atm->geometry);
	rw::platform = driver;

	if(rw::Skin::get(atm->geometry)){
		rw::Skin::setPipeline(atm, 1);
		atm->setRenderCB(myRenderCB);
		return;
	}

	if(params.neoWorldPipe)
		atm->pipeline = neoWorldPipe;
	else if(params.leedsPipe)
		atm->pipeline = gta::leedsPipe;
	else if(params.daynightPipe && IsBuildingPipeAttached(atm))
		SetupBuildingPipe(atm);
	else if(params.daynightPipe)
		SetupBuildingPipe(atm);
	else
		atm->pipeline = nil;
	atm->setRenderCB(myRenderCB);
}

static rw::Frame*
findHAnimHierarchyCB(rw::Frame *frame, void *data)
{
	rw::HAnimData *hd = rw::HAnimData::get(frame);
	if(hd->hierarchy){
		*(rw::HAnimHierarchy**)data = hd->hierarchy;
		return nil;
	}
	frame->forAllChildren(findHAnimHierarchyCB, data);
	return frame;
}

static rw::HAnimHierarchy*
getHAnimHierarchyFromClump(rw::Clump *clump)
{
	rw::HAnimHierarchy *hier = nil;
	findHAnimHierarchyCB(clump->getFrame(), &hier);
	return hier;
}

static void
initHierarchyFromFrames(rw::HAnimHierarchy *hier)
{
	for(int i = 0; i < hier->numNodes; i++)
		if(hier->nodeInfo[i].frame)
			hier->matrices[hier->nodeInfo[i].index] = *hier->nodeInfo[i].frame->getLTM();
}

static void
setupPreviewClump(rw::Clump *clump)
{
	rw::HAnimHierarchy *hier = getHAnimHierarchyFromClump(clump);
	if(hier){
		hier->attach();
		initHierarchyFromFrames(hier);
	}

	FORLIST(lnk, clump->atomics){
		rw::Atomic *atomic = rw::Atomic::fromClump(lnk);
		if(atomic == nil)
			continue;
		setupPreviewAtomic(atomic);
		if(hier && atomic->geometry)
			rw::Skin::setHierarchy(atomic, hier);
	}
}

struct PreviewFrameFindData {
	const char *name;
	rw::Frame *found;
};

static rw::Frame*
findPreviewFrameByNameCB(rw::Frame *frame, void *data)
{
	PreviewFrameFindData *find = (PreviewFrameFindData*)data;
	if(find == nil || find->found)
		return nil;

	const char *nodeName = gta::getNodeName(frame);
	if(nodeName && rw::strcmp_ci(nodeName, find->name) == 0){
		find->found = frame;
		return nil;
	}
	frame->forAllChildren(findPreviewFrameByNameCB, data);
	return frame;
}

static rw::Frame*
findPreviewFrameByName(rw::Clump *clump, const char *name)
{
	if(clump == nil || name == nil)
		return nil;
	PreviewFrameFindData find = { name, nil };
	findPreviewFrameByNameCB(clump->getFrame(), &find);
	return find.found;
}


static bool
previewNameContains(const char *name, const char *needle)
{
	if(name == nil || needle == nil || needle[0] == '\0')
		return false;
	size_t nameLength = strlen(name);
	size_t needleLength = strlen(needle);
	if(needleLength > nameLength)
		return false;
	for(size_t i = 0; i <= nameLength - needleLength; i++)
		if(rw::strncmp_ci(name + i, needle, (int)needleLength) == 0)
			return true;
	return false;
}

static bool
previewVehicleAtomicRenderable(rw::Atomic *atomic)
{
	return atomic && atomic->geometry &&
		atomic->geometry->numMorphTargets > 0 &&
		(atomic->getFlags() & rw::Atomic::RENDER) != 0;
}

static rw::Atomic*
findPreviewVehicleWheelSourceAtomic(rw::Clump *clump, const char *sideName,
	bool allowFallback)
{
	if(clump == nil)
		return nil;
	rw::Atomic *generic = nil;
	rw::Atomic *anyWheel = nil;
	rw::Atomic *dummyWheel = nil;
	FORLIST(lnk, clump->atomics){
		rw::Atomic *atomic = rw::Atomic::fromClump(lnk);
		if(!previewVehicleAtomicRenderable(atomic))
			continue;
		rw::Frame *frame = atomic->getFrame();
		const char *nodeName = frame ? gta::getNodeName(frame) : nil;
		if(nodeName == nil || rw::strncmp_ci(nodeName, "wheel", 5) != 0)
			continue;
		if(previewNameContains(nodeName, "dummy")){
			if(dummyWheel == nil)
				dummyWheel = atomic;
			continue;
		}
		if(sideName && rw::strncmp_ci(nodeName, sideName,
		   (int)strlen(sideName)) == 0)
			return atomic;
		if(rw::strcmp_ci(nodeName, "wheel") == 0)
			generic = atomic;
		else if(anyWheel == nil)
			anyWheel = atomic;
	}
	if(!allowFallback)
		return nil;
	return generic ? generic : anyWheel ? anyWheel : dummyWheel;
}

static bool
previewFrameHasWheelAtomic(rw::Clump *clump, rw::Frame *frame)
{
	if(clump == nil || frame == nil)
		return false;
	FORLIST(lnk, clump->atomics){
		rw::Atomic *atomic = rw::Atomic::fromClump(lnk);
		if(!previewVehicleAtomicRenderable(atomic))
			continue;
		rw::Frame *atomicFrame = atomic->getFrame();
		const char *nodeName = atomicFrame ? gta::getNodeName(atomicFrame) : nil;
		if(nodeName == nil || rw::strncmp_ci(nodeName, "wheel", 5) != 0)
			continue;
		for(rw::Frame *parent = atomicFrame; parent; parent = parent->getParent())
			if(parent == frame)
				return true;
	}
	return false;
}


static void
ensurePreviewVehicleWheelAtomics(rw::Clump *clump)
{
	static const char *wheelDummyNames[] = {
		"wheel_lf_dummy",
		"wheel_rf_dummy",
		"wheel_lb_dummy",
		"wheel_rb_dummy"
	};
	static const char *wheelAtomicNames[] = {
		"wheel_lf",
		"wheel_rf",
		"wheel_lb",
		"wheel_rb"
	};

	if(clump == nil)
		return;
	rw::HAnimHierarchy *hier = getHAnimHierarchyFromClump(clump);
	for(size_t i = 0; i < sizeof(wheelDummyNames)/sizeof(wheelDummyNames[0]); i++){
		rw::Frame *dummyFrame = findPreviewFrameByName(clump, wheelDummyNames[i]);
		if(dummyFrame == nil || previewFrameHasWheelAtomic(clump, dummyFrame))
			continue;
		// Some DFFs put a visible wheel on the side frame itself rather than
		// under its dummy. Keep that wheel and fill only the other sides.
		if(findPreviewVehicleWheelSourceAtomic(clump, wheelAtomicNames[i], false))
			continue;
		rw::Atomic *sourceAtomic =
			findPreviewVehicleWheelSourceAtomic(clump, wheelAtomicNames[i], true);
		if(sourceAtomic == nil)
			continue;

		rw::Atomic *clone = sourceAtomic->clone();
		if(clone == nil)
			continue;
		clone->setFrame(dummyFrame);
		setupPreviewAtomic(clone);
		if(hier)
			rw::Skin::setHierarchy(clone, hier);
		clump->addAtomic(clone);
	}
}

static uint8
getPreviewVehicleMaterialColorRole(const rw::RGBA &color)
{
	if(color.red == 60 && color.green == 255 && color.blue == 0)
		return 1;
	if(color.red == 255 && color.green == 0 && color.blue == 175)
		return 2;
	if(color.red == 0 && color.green == 255 && color.blue == 255)
		return 3;
	if(color.red == 255 && color.green == 0 && color.blue == 255)
		return 4;
	return 0;
}

static bool
isPreviewVehicleLightMarkerColor(const rw::RGBA &color)
{
	return (color.red == 255 && color.green == 175 && color.blue == 0) ||
	       (color.red == 0 && color.green == 255 && color.blue == 200) ||
	       (color.red == 185 && color.green == 255 && color.blue == 0) ||
	       (color.red == 255 && color.green == 60 && color.blue == 0);
}

static void
collectPreviewVehicleMaterials(rw::Clump *clump, std::vector<rw::Material*> &materials)
{
	materials.clear();
	if(clump == nil)
		return;

	FORLIST(lnk, clump->atomics){
		rw::Atomic *atomic = rw::Atomic::fromClump(lnk);
		if(atomic == nil || atomic->geometry == nil)
			continue;
		for(int i = 0; i < atomic->geometry->matList.numMaterials; i++){
			rw::Material *mat = atomic->geometry->matList.materials[i];
			if(mat)
				materials.push_back(mat);
		}
	}
}

static void
buildPreviewVehicleMaterialColorRoles(rw::Clump *clump, std::vector<uint8> &roles)
{
	std::vector<rw::Material*> materials;
	collectPreviewVehicleMaterials(clump, materials);
	roles.resize(materials.size());
	for(size_t i = 0; i < materials.size(); i++)
		roles[i] = getPreviewVehicleMaterialColorRole(materials[i]->color);
}

static void
normalizePreviewVehicleMaterialColors(rw::Clump *clump)
{
	if(clump == nil)
		return;

	FORLIST(lnk, clump->atomics){
		rw::Atomic *atomic = rw::Atomic::fromClump(lnk);
		if(atomic == nil || atomic->geometry == nil)
			continue;
		for(int i = 0; i < atomic->geometry->matList.numMaterials; i++){
			rw::Material *mat = atomic->geometry->matList.materials[i];
			if(mat && mat->texture &&
			   getPreviewVehicleMaterialColorRole(mat->color) == 0 &&
			   !isPreviewVehicleLightMarkerColor(mat->color)){
				mat->color.red = 255;
				mat->color.green = 255;
				mat->color.blue = 255;
			}
		}
	}
}

static void
applyPreviewVehicleColorIndices(rw::Clump *clump, const std::vector<uint8> &roles, const uint8 colorIndices[4])
{
	if(clump == nil || colorIndices == nil)
		return;

	std::vector<rw::Material*> materials;
	collectPreviewVehicleMaterials(clump, materials);
	size_t count = min(materials.size(), roles.size());
	for(size_t i = 0; i < count; i++){
		int colorSlot = (int)roles[i] - 1;
		if(colorSlot < 0 || colorSlot >= 4)
			continue;
		int paletteIndex = colorIndices[colorSlot];
		if(paletteIndex < 0 || paletteIndex >= 128)
			continue;
		const CRGBA &color = gPreviewVehicleColourTable[paletteIndex];
		materials[i]->color.red = color.r;
		materials[i]->color.green = color.g;
		materials[i]->color.blue = color.b;
	}
}

void
ApplyEditorVehicleClumpColors(rw::Clump *clump, const uint8 *colorRoles,
	int numColorRoles, int color1, int color2)
{
	if(clump == nil || colorRoles == nil || numColorRoles <= 0 ||
	   !loadPreviewVehicleColorData())
		return;
	// SA-MP's palette: the game's 128 colours and 128 more (0.3.x).
	uint8 colorIndices[4] = {
		(uint8)(color1 < 0 ? 1 : clamp(color1, 0, 255)),
		(uint8)(color2 < 0 ? 1 : clamp(color2, 0, 255)),	1, 1
	};
	std::vector<rw::Material*> materials;
	collectPreviewVehicleMaterials(clump, materials);
	size_t count = min(materials.size(), (size_t)numColorRoles);
	for(size_t i = 0; i < count; i++){
		int colorSlot = (int)colorRoles[i] - 1;
		if(colorSlot < 0 || colorSlot >= 4)
			continue;
		uint32 color = GetSampVehicleColour(colorIndices[colorSlot]);
		materials[i]->color.red = (uint8)(color >> 24);
		materials[i]->color.green = (uint8)(color >> 16);
		materials[i]->color.blue = (uint8)(color >> 8);
	}
}

bool
PrepareEditorVehicleClump(rw::Clump *clump, int color1, int color2,
	uint8 **colorRoles, int *numColorRoles)
{
	if(colorRoles)
		*colorRoles = nil;
	if(numColorRoles)
		*numColorRoles = 0;
	if(clump == nil || colorRoles == nil || numColorRoles == nil ||
	   !loadPreviewVehicleColorData())
		return false;
	normalizePreviewVehicleMaterialColors(clump);
	std::vector<uint8> roles;
	buildPreviewVehicleMaterialColorRoles(clump, roles);
	if(!roles.empty()){
		*colorRoles = rwNewT(uint8, roles.size(), 0);
		if(*colorRoles == nil)
			return false;
		memcpy(*colorRoles, &roles[0], roles.size());
		*numColorRoles = (int)roles.size();
	}
	ApplyEditorVehicleClumpColors(clump, *colorRoles, *numColorRoles, color1, color2);
	return true;
}

static void
stripPreviewVehicleDamageAtomics(rw::Clump *clump)
{
	if(clump == nil)
		return;

	FORLIST(lnk, clump->atomics){
		rw::Atomic *atomic = rw::Atomic::fromClump(lnk);
		if(atomic == nil)
			continue;
		rw::Frame *frame = atomic->getFrame();
		char *nodeName = frame ? gta::getNodeName(frame) : nil;
		if(previewNameContains(nodeName, "_dam"))
			atomic->setFlags(0);
	}
}

static void
stripPreviewVehicleLowDetailAtomics(rw::Clump *clump)
{
	if(clump == nil)
		return;

	FORLIST(lnk, clump->atomics){
		rw::Atomic *atomic = rw::Atomic::fromClump(lnk);
		if(atomic == nil)
			continue;
		rw::Frame *frame = atomic->getFrame();
		char *nodeName = frame ? gta::getNodeName(frame) : nil;
		if(previewNameContains(nodeName, "_vlo") ||
		   previewNameContains(nodeName, "_lo_"))
			atomic->setFlags(0);
	}
}

void
PrepareEditorVehicleVisuals(rw::Clump *clump)
{
	if(clump == nil)
		return;
	stripPreviewVehicleDamageAtomics(clump);
	stripPreviewVehicleLowDetailAtomics(clump);
	ensurePreviewVehicleWheelAtomics(clump);
}

// The part's whole or damaged model, or neither.
static void
setPreviewVehiclePart(rw::Clump *clump, const char *part, bool damaged, bool missing)
{
	size_t length = strlen(part);
	FORLIST(lnk, clump->atomics){
		rw::Atomic *atomic = rw::Atomic::fromClump(lnk);
		rw::Frame *frame = atomic ? atomic->getFrame() : nil;
		const char *name = frame ? gta::getNodeName(frame) : nil;
		if(name == nil || rw::strncmp_ci(name, part, (int)length) != 0 || name[length] != '_')
			continue;
		bool ok = rw::strncmp_ci(name + length, "_ok", 3) == 0;
		bool dam = rw::strncmp_ci(name + length, "_dam", 4) == 0;
		if(ok || dam)
			atomic->setFlags(!missing && dam == damaged ? rw::Atomic::RENDER : 0);
	}
}

static void
turnPreviewVehiclePart(rw::Clump *clump, const char *dummy, const rw::V3d &axis, float degrees)
{
	rw::Frame *frame = findPreviewFrameByName(clump, dummy);
	if(frame)
		frame->rotate(&axis, degrees, rw::COMBINEPRECONCAT);
}

void
ApplyEditorVehicleCondition(rw::Clump *clump, const VehicleCondition &c)
{
	if(clump == nil)
		return;
	// UpdateVehicleDamageStatus: 4 bits a panel, a byte a door (1 open,
	// 2 damaged, 4 missing).
	static const char *panels[] = { "wing_lf", "wing_rf", "wing_lr", "wing_rr", "windscreen", "bump_front", "bump_rear" };
	for(int i = 0; i < 7; i++){
		int state = ((uint32)c.damage[0] >> i*4) & 0xF;
		if(state)
			setPreviewVehiclePart(clump, panels[i], true, state >= 3);
	}
	static const char *doors[] = { "bonnet", "boot", "door_lf", "door_rf", "door_lr", "door_rr" };
	static const char *dummies[] = { "bonnet_dummy", "boot_dummy", "door_lf_dummy", "door_rf_dummy",
		"door_lr_dummy", "door_rr_dummy" };
	static const float angles[] = { 55.0f, -55.0f, -65.0f, 65.0f, -65.0f, 65.0f };
	static const rw::V3d across = { 1.0f, 0.0f, 0.0f }, up = { 0.0f, 0.0f, 1.0f };
	for(int i = 0; i < 6; i++){
		int status = i < 4 ? ((uint32)c.damage[1] >> i*8) & 0xFF : 0;
		int set = i < 2 ? c.params[VEHICLE_PARAM_BONNET + i] : c.doors[i - 2];
		if(status & 6)
			setPreviewVehiclePart(clump, doors[i], true, (status & 4) != 0);
		if(set == 2 || (set == 0 && (status & 1)))
			turnPreviewVehiclePart(clump, dummies[i], i < 2 ? across : up, angles[i]);
	}
}

static void
destroyPreviewWalker(PreviewWalker &walker)
{
	if(walker.clump){
		walker.clump->destroy();
		walker.clump = nil;
	}
	walker.assetIndex = -1;
	walker.active = false;
}

static void
clearPreviewWalkers(void)
{
	for(size_t i = 0; i < gPreviewWalkers.size(); i++)
		destroyPreviewWalker(gPreviewWalkers[i]);
	gPreviewWalkers.clear();
}

static void
destroyPreviewTrafficCar(PreviewTrafficCar &car)
{
	if(car.clump){
		car.clump->destroy();
		car.clump = nil;
	}
	car.assetIndex = -1;
	car.active = false;
	car.materialColorRoles.clear();
}

static void
destroyPreviewParkedCar(PreviewParkedCar &car)
{
	if(car.clump){
		car.clump->destroy();
		car.clump = nil;
	}
	car.assetIndex = -1;
	car.active = false;
	car.materialColorRoles.clear();
}

static void
clearPreviewTrafficCars(void)
{
	for(size_t i = 0; i < gPreviewTrafficCars.size(); i++)
		destroyPreviewTrafficCar(gPreviewTrafficCars[i]);
	gPreviewTrafficCars.clear();
	gPreviewTrafficLastSeenChangeSeq = GetLatestChangeSeq();
}

static void
clearPreviewParkedCars(void)
{
	for(size_t i = 0; i < gPreviewParkedCars.size(); i++)
		destroyPreviewParkedCar(gPreviewParkedCars[i]);
	gPreviewParkedCars.clear();
	gPreviewParkedLastSeenChangeSeq = GetLatestChangeSeq();
}

static bool
buildAreaImgLogicalPathForArchive(int areaId, const char *archiveLogicalPath, char *dst, size_t size)
{
	int written = snprintf(dst, size, "%s/nodes%d.dat", archiveLogicalPath, areaId);
	return written >= 0 && (size_t)written < size;
}

static bool
buildAreaPathsImgLogicalPath(int areaId, char *dst, size_t size)
{
	return buildAreaImgLogicalPathForArchive(areaId, "models/paths.img", dst, size);
}

static bool
buildAreaGta3ImgLogicalPath(int areaId, char *dst, size_t size)
{
	return buildAreaImgLogicalPathForArchive(areaId, "models/gta3.img", dst, size);
}

static bool
extractArchiveLogicalPath(const char *logicalPath, char *dst, size_t size)
{
	if(dst == nil || size == 0)
		return false;
	dst[0] = '\0';
	if(logicalPath == nil || logicalPath[0] == '\0')
		return false;

	const char *slash = strrchr(logicalPath, '/');
	if(slash == nil)
		return false;

	size_t len = slash - logicalPath;
	if(len >= size)
		return false;
	memcpy(dst, logicalPath, len);
	dst[len] = '\0';
	return true;
}

static uint32
getPreviewTrafficBaseSeed(const PreviewTrafficCar &car)
{
	return 0x2468ACE1u + car.stableId*0x01020305u;
}

static uint32
getPreviewTrafficResetSeed(const PreviewTrafficCar &car, uint32 salt)
{
	if(gSaCarPathTrafficFreezeRoutes)
		return getPreviewTrafficBaseSeed(car);
	return car.seed + salt;
}

static bool
buildAreaLegacyLogicalPath(int areaId, char *dst, size_t size)
{
	int written = snprintf(dst, size, "data/paths/nodes%d.dat", areaId);
	return written >= 0 && (size_t)written < size;
}

static bool
loadAreaImgData(int areaId, std::vector<uint8> &data, char *outSourcePath, size_t outSourcePathSize,
                char *outLogicalPath, size_t outLogicalPathSize)
{
	char logicalPath[64];
	char fallbackLogicalPath[64];
	data.clear();
	if(outSourcePath && outSourcePathSize > 0)
		outSourcePath[0] = '\0';
	if(outLogicalPath && outLogicalPathSize > 0)
		outLogicalPath[0] = '\0';
	if(!buildAreaPathsImgLogicalPath(areaId, logicalPath, sizeof(logicalPath)) ||
	   !buildAreaGta3ImgLogicalPath(areaId, fallbackLogicalPath, sizeof(fallbackLogicalPath)))
		return false;

	if(ReadCdImageEntryByLogicalPath(logicalPath, data, outSourcePath, outSourcePathSize)){
		if(outLogicalPath && outLogicalPathSize > 0){
			strncpy(outLogicalPath, logicalPath, outLogicalPathSize-1);
			outLogicalPath[outLogicalPathSize-1] = '\0';
		}
		return true;
	}
	if(ReadCdImageEntryByLogicalPath(fallbackLogicalPath, data, outSourcePath, outSourcePathSize)){
		if(outLogicalPath && outLogicalPathSize > 0){
			strncpy(outLogicalPath, fallbackLogicalPath, outLogicalPathSize-1);
			outLogicalPath[outLogicalPathSize-1] = '\0';
		}
		return true;
	}
	if(outLogicalPath && outLogicalPathSize > 0){
		strncpy(outLogicalPath, logicalPath, outLogicalPathSize-1);
		outLogicalPath[outLogicalPathSize-1] = '\0';
	}
	return false;
}

static bool
loadAreaLooseData(int areaId, std::vector<uint8> &data, char *outSourcePath, size_t outSourcePathSize,
                  char *outLogicalPath, size_t outLogicalPathSize)
{
	char legacyLogicalPath[64];
	char stockPath[64];
	int size = 0;

	data.clear();
	if(outSourcePath && outSourcePathSize > 0)
		outSourcePath[0] = '\0';
	if(outLogicalPath && outLogicalPathSize > 0)
		outLogicalPath[0] = '\0';
	if(!buildAreaLegacyLogicalPath(areaId, legacyLogicalPath, sizeof(legacyLogicalPath)))
		return false;
	if(outLogicalPath && outLogicalPathSize > 0){
		strncpy(outLogicalPath, legacyLogicalPath, outLogicalPathSize-1);
		outLogicalPath[outLogicalPathSize-1] = '\0';
	}
	const char *redirect = ModloaderGetSourcePath(legacyLogicalPath);
	if(redirect){
		uint8 *buf = ReadLooseFile(redirect, &size);
		if(buf){
			data.assign(buf, buf + size);
			free(buf);
			if(outSourcePath && outSourcePathSize > 0){
				strncpy(outSourcePath, redirect, outSourcePathSize-1);
				outSourcePath[outSourcePathSize-1] = '\0';
			}
			return true;
		}
	}

	// In the game folder, which needn't be the current directory (--game).
	snprintf(stockPath, sizeof(stockPath), "data/Paths/NODES%d.DAT", areaId);
	uint8 *buf = ReadLooseFile(GamePath(stockPath).c_str(), &size);
	if(buf){
		data.assign(buf, buf + size);
		free(buf);
		if(outSourcePath && outSourcePathSize > 0){
			strncpy(outSourcePath, stockPath, outSourcePathSize-1);
			outSourcePath[outSourcePathSize-1] = '\0';
		}
		return true;
	}

	snprintf(stockPath, sizeof(stockPath), "data/paths/nodes%d.dat", areaId);
	buf = ReadLooseFile(GamePath(stockPath).c_str(), &size);
	if(buf){
		data.assign(buf, buf + size);
		free(buf);
		if(outSourcePath && outSourcePathSize > 0){
			strncpy(outSourcePath, stockPath, outSourcePathSize-1);
			outSourcePath[outSourcePathSize-1] = '\0';
		}
		return true;
	}

	return false;
}

static AreaData*
getArea(uint16 areaId)
{
	if(areaId >= NUM_PATH_AREAS)
		return nil;
	return &gAreas[areaId];
}

static Node*
getNode(NodeAddress addr)
{
	AreaData *area = getArea(addr.areaId);
	if(area == nil || !area->loaded || addr.nodeId >= area->nodes.size())
		return nil;
	return &area->nodes[addr.nodeId];
}

static uint8
computeLinkLength(const Node &a, const Node &b)
{
	float dx = b.x() - a.x();
	float dy = b.y() - a.y();
	int len = (int)std::floor(std::sqrt(dx*dx + dy*dy) + 0.5f);
	return (uint8)clamp(len, 0, 255);
}

static void
alignNaviDirectionToAttachedNode(DiskCarPathLink &navi, const Node &attached)
{
	float dx = attached.x() - navi.x * NAVI_POS_SCALE;
	float dy = attached.y() - navi.y * NAVI_POS_SCALE;
	float len = std::sqrt(dx*dx + dy*dy);
	if(len < 0.0001f){
		navi.dirX = 0;
		navi.dirY = 0;
	}else{
		navi.dirX = (int8)clamp((int)std::floor(dx/len*100.0f + (dx >= 0.0f ? 0.5f : -0.5f)), -128, 127);
		navi.dirY = (int8)clamp((int)std::floor(dy/len*100.0f + (dy >= 0.0f ? 0.5f : -0.5f)), -128, 127);
	}
}

static void refreshMetadataForNode(const NodeAddress &changedAddr);
static bool findReciprocalLinkSlot(const NodeAddress &from, const NodeAddress &to, uint16 *outAreaId, int *outSlot);

static void
touchChangeSeq(void)
{
	gNodesEditSerial++;
	BumpChangeSeq();
}

// For undo: an area changed by an edit (UpdateNodesUndo records it).
static void
markAreaEdited(AreaData &area)
{
	area.dirty = true;
	gNodesEditSerial++;
}

static void
setAreaDirty(uint16 areaId, bool notifyChange)
{
	AreaData *area = getArea(areaId);
	if(area == nil)
		return;
	area->dirty = true;
	gNodesEditSerial++;
	if(notifyChange)
		touchChangeSeq();
}

static bool
isVehicleNode(const Node *node)
{
	if(node == nil)
		return false;
	AreaData *area = getArea(node->ownerAreaId);
	return area && node->index < area->numVehicleNodes;
}

static int
getAreaGridX(int areaId)
{
	return areaId % 8;
}

static int
getAreaGridY(int areaId)
{
	return areaId / 8;
}

static float
getAreaMinX(int areaId)
{
	return -3000.0f + getAreaGridX(areaId) * AREA_SIZE;
}

static float
getAreaMinY(int areaId)
{
	return -3000.0f + getAreaGridY(areaId) * AREA_SIZE;
}

static float
getAreaMaxX(int areaId)
{
	return getAreaMinX(areaId) + AREA_SIZE;
}

static float
getAreaMaxY(int areaId)
{
	return getAreaMinY(areaId) + AREA_SIZE;
}

static int
findAreaIdForPosition(float x, float y)
{
	int gridX = clamp((int)((x + 3000.0f) / AREA_SIZE), 0, 7);
	int gridY = clamp((int)((y + 3000.0f) / AREA_SIZE), 0, 7);
	return gridY * 8 + gridX;
}

static bool
positionBelongsToArea(int areaId, float x, float y)
{
	return findAreaIdForPosition(x, y) == areaId;
}

static bool
areaInDrawRange(int areaId)
{
	rw::V3d cam = TheCamera.m_position;
	float minX = getAreaMinX(areaId) - PATH_DRAW_DIST;
	float maxX = getAreaMaxX(areaId) + PATH_DRAW_DIST;
	float minY = getAreaMinY(areaId) - PATH_DRAW_DIST;
	float maxY = getAreaMaxY(areaId) + PATH_DRAW_DIST;
	return cam.x >= minX && cam.x <= maxX && cam.y >= minY && cam.y <= maxY;
}

static rw::V3d
getNodePosition(const Node &node)
{
	rw::V3d pos = { node.x(), node.y(), node.z() };
	return pos;
}

static rw::V3d
getPedWanderOffset(const Node &node, uint32 seed)
{
	int xoff = (int)(seed & 0xF) - 7;
	int yoff = (int)((seed >> 4) & 0xF) - 7;
	float scale = node.raw.pathWidth * 0.00775f;
	rw::V3d offset = { xoff * scale, yoff * scale, 0.0f };
	return offset;
}

static bool
loadPreviewAnimation(const std::vector<uint8> &data, const char *wantedName, PreviewAnimation &outAnim)
{
	size_t offset = 0;
	IfpChunkHeader root;
	std::vector<uint8> chunkData;

	outAnim.duration = 0.0f;
	outAnim.nodes.clear();

	if(!readIfpChunkHeader(data, &offset, &root))
		return false;

	if(strncmp(root.ident, "ANP3", 4) == 0){
		char packageName[24];
		uint32 numAnimations = 0;
		if(!readExact(&data[0], data.size(), &offset, packageName, sizeof(packageName)) ||
		   !readExact(&data[0], data.size(), &offset, &numAnimations, sizeof(numAnimations)))
			return false;

		for(uint32 animIndex = 0; animIndex < numAnimations; animIndex++){
			char animName[24];
			uint32 numNodes = 0;
			uint32 frameDataSize = 0;
			uint32 flags = 0;
			if(!readExact(&data[0], data.size(), &offset, animName, sizeof(animName)) ||
			   !readExact(&data[0], data.size(), &offset, &numNodes, sizeof(numNodes)) ||
			   !readExact(&data[0], data.size(), &offset, &frameDataSize, sizeof(frameDataSize)) ||
			   !readExact(&data[0], data.size(), &offset, &flags, sizeof(flags)))
				return false;

			bool wanted = rw::strcmp_ci(animName, wantedName) == 0;
			PreviewAnimation anim;
			anim.duration = 0.0f;
			if(wanted)
				anim.nodes.reserve(numNodes);

			for(uint32 nodeIndex = 0; nodeIndex < numNodes; nodeIndex++){
				char nodeName[24];
				uint32 frameType = 0;
				uint32 numKeyFrames = 0;
				uint32 boneId = 0;
				if(!readExact(&data[0], data.size(), &offset, nodeName, sizeof(nodeName)) ||
				   !readExact(&data[0], data.size(), &offset, &frameType, sizeof(frameType)) ||
				   !readExact(&data[0], data.size(), &offset, &numKeyFrames, sizeof(numKeyFrames)) ||
				   !readExact(&data[0], data.size(), &offset, &boneId, sizeof(boneId)))
					return false;

				bool hasTranslation = frameType == 2 || frameType == 4;
				bool compressed = frameType == 3 || frameType == 4;
				if(!compressed)
					return false;

				PreviewAnimNode node = {};
				if(wanted){
					strncpy(node.name, nodeName, sizeof(node.name));
					node.name[sizeof(node.name)-1] = '\0';
					node.nodeId = boneId;
					node.type = PREVIEW_HAS_ROT | (hasTranslation ? PREVIEW_HAS_TRANS : 0);
					node.keyFrames.reserve(numKeyFrames);
				}

				for(uint32 keyIndex = 0; keyIndex < numKeyFrames; keyIndex++){
					int16 qx, qy, qz, qw, dt;
					PreviewAnimKeyFrame keyFrame = {};
					if(!readExact(&data[0], data.size(), &offset, &qx, sizeof(qx)) ||
					   !readExact(&data[0], data.size(), &offset, &qy, sizeof(qy)) ||
					   !readExact(&data[0], data.size(), &offset, &qz, sizeof(qz)) ||
					   !readExact(&data[0], data.size(), &offset, &qw, sizeof(qw)) ||
					   !readExact(&data[0], data.size(), &offset, &dt, sizeof(dt)))
						return false;

					keyFrame.rotation = normalizePreviewQuat(rw::makeQuat(
						qw / 4096.0f,
						qx / 4096.0f,
						qy / 4096.0f,
						qz / 4096.0f
					));
					keyFrame.time = dt / 60.0f;

					if(hasTranslation){
						int16 tx, ty, tz;
						if(!readExact(&data[0], data.size(), &offset, &tx, sizeof(tx)) ||
						   !readExact(&data[0], data.size(), &offset, &ty, sizeof(ty)) ||
						   !readExact(&data[0], data.size(), &offset, &tz, sizeof(tz)))
							return false;
						keyFrame.translation = { tx / 1024.0f, ty / 1024.0f, tz / 1024.0f };
					}

					if(wanted)
						node.keyFrames.push_back(keyFrame);
					anim.duration = max(anim.duration, keyFrame.time);
				}

				if(wanted)
					anim.nodes.push_back(node);
			}

			if(wanted){
				outAnim = anim;
				return true;
			}
		}
		return false;
	}

	int numPackages = 0;
	if(strncmp(root.ident, "ANLF", 4) == 0){
		if(!readRoundedChunkData(data, &offset, root.size, chunkData) || chunkData.size() < sizeof(int32))
			return false;
		numPackages = *(int32*)&chunkData[0];
	}else if(strncmp(root.ident, "ANPK", 4) == 0){
		offset = 0;
		numPackages = 1;
	}else
		return false;

	for(int pkg = 0; pkg < numPackages; pkg++){
		IfpChunkHeader anpk, info;
		if(!readIfpChunkHeader(data, &offset, &anpk) ||
		   !readIfpChunkHeader(data, &offset, &info) ||
		   !readRoundedChunkData(data, &offset, info.size, chunkData) ||
		   chunkData.size() < sizeof(int32))
			return false;

		int numAnimations = *(int32*)&chunkData[0];
		for(int animIndex = 0; animIndex < numAnimations; animIndex++){
			IfpChunkHeader nameChunk, dgan, nodeInfoChunk;
			std::vector<uint8> nameData;
			if(!readIfpChunkHeader(data, &offset, &nameChunk) ||
			   !readRoundedChunkData(data, &offset, nameChunk.size, nameData) ||
			   !readIfpChunkHeader(data, &offset, &dgan) ||
			   !readIfpChunkHeader(data, &offset, &nodeInfoChunk) ||
			   !readRoundedChunkData(data, &offset, nodeInfoChunk.size, chunkData) ||
			   chunkData.size() < 8)
				return false;

			bool wanted = rw::strcmp_ci((const char*)&nameData[0], wantedName) == 0;
			int numNodes = *(int32*)&chunkData[0];
			PreviewAnimation anim;
			anim.duration = 0.0f;
			if(wanted)
				anim.nodes.reserve(numNodes);

			for(int nodeIndex = 0; nodeIndex < numNodes; nodeIndex++){
				IfpChunkHeader cpan, animChunk;
				if(!readIfpChunkHeader(data, &offset, &cpan) ||
				   !readIfpChunkHeader(data, &offset, &animChunk) ||
				   !readRoundedChunkData(data, &offset, animChunk.size, chunkData) ||
				   chunkData.size() < 44)
					return false;

				int numKeyFrames = *(int32*)&chunkData[28];
				int nodeId = *(int32*)&chunkData[40];
				int type = 0;
				PreviewAnimNode node = {};
				if(wanted){
					strncpy(node.name, (const char*)&chunkData[0], sizeof(node.name));
					node.name[sizeof(node.name)-1] = '\0';
					node.nodeId = nodeId;
				}

				if(numKeyFrames <= 0)
					continue;

				IfpChunkHeader keyChunk;
				if(!readIfpChunkHeader(data, &offset, &keyChunk))
					return false;

				if(strncmp(keyChunk.ident, "KR00", 4) == 0)
					type = PREVIEW_HAS_ROT;
				else if(strncmp(keyChunk.ident, "KRT0", 4) == 0)
					type = PREVIEW_HAS_ROT | PREVIEW_HAS_TRANS;
				else if(strncmp(keyChunk.ident, "KRTS", 4) == 0)
					type = PREVIEW_HAS_ROT | PREVIEW_HAS_TRANS | PREVIEW_HAS_SCALE;
				else
					return false;

				if(wanted)
					node.type = type;

				for(int keyIndex = 0; keyIndex < numKeyFrames; keyIndex++){
					PreviewAnimKeyFrame keyFrame = {};
					if(type & PREVIEW_HAS_ROT){
						if(!readExact(&data[0], data.size(), &offset, &keyFrame.rotation, sizeof(keyFrame.rotation)))
							return false;
						keyFrame.rotation.x = -keyFrame.rotation.x;
						keyFrame.rotation.y = -keyFrame.rotation.y;
						keyFrame.rotation.z = -keyFrame.rotation.z;
						keyFrame.rotation = normalizePreviewQuat(keyFrame.rotation);
					}
					if(type & PREVIEW_HAS_TRANS){
						if(!readExact(&data[0], data.size(), &offset, &keyFrame.translation, sizeof(keyFrame.translation)))
							return false;
					}
					if(type & PREVIEW_HAS_SCALE){
						rw::V3d unusedScale;
						if(!readExact(&data[0], data.size(), &offset, &unusedScale, sizeof(unusedScale)))
							return false;
					}
					if(!readExact(&data[0], data.size(), &offset, &keyFrame.time, sizeof(keyFrame.time)))
						return false;
					if(wanted)
						node.keyFrames.push_back(keyFrame);
					anim.duration = max(anim.duration, keyFrame.time);
				}

				if(wanted)
					anim.nodes.push_back(node);
			}

			if(wanted){
				outAnim = anim;
				return true;
			}
		}
	}

	return false;
}

static bool
samplePreviewTrack(const PreviewAnimNode &track, float time, rw::Quat *rotation, rw::V3d *translation)
{
	if(track.keyFrames.empty())
		return false;
	if(track.keyFrames.size() == 1){
		if(rotation) *rotation = track.keyFrames[0].rotation;
		if(translation) *translation = track.keyFrames[0].translation;
		return true;
	}

	const PreviewAnimKeyFrame *prev = &track.keyFrames[0];
	const PreviewAnimKeyFrame *next = &track.keyFrames[track.keyFrames.size()-1];
	for(size_t i = 1; i < track.keyFrames.size(); i++){
		if(time <= track.keyFrames[i].time){
			next = &track.keyFrames[i];
			prev = &track.keyFrames[i-1];
			break;
		}
	}

	float span = next->time - prev->time;
	float t = span > 0.0001f ? (time - prev->time) / span : 0.0f;
	t = clamp(t, 0.0f, 1.0f);
	if(rotation) *rotation = slerp(prev->rotation, next->rotation, t);
	if(translation) *translation = lerpV3d(prev->translation, next->translation, t);
	return true;
}

static bool
loadLogicalPathData(const char *logicalPath, std::vector<uint8> &data)
{
	char sourcePath[1024];
	sourcePath[0] = '\0';
	if(ReadCdImageEntryByLogicalPath(logicalPath, data, sourcePath, sizeof(sourcePath)))
		return true;

	const char *redirect = ModloaderGetSourcePath(logicalPath);
	int size = 0;
	uint8 *buf = nil;
	if(redirect)
		buf = ReadLooseFile(redirect, &size);
	else
		buf = ReadLooseFile(logicalPath, &size);
	if(buf && size > 0){
		data.assign(buf, buf + size);
		free(buf);
		return true;
	}
	if(buf)
		free(buf);

	char gameRoot[1024];
	char absPath[1024];
	if(GetGameRootDirectory(gameRoot, sizeof(gameRoot)) &&
	   BuildPath(absPath, sizeof(absPath), gameRoot, logicalPath)){
		buf = ReadLooseFile(absPath, &size);
		if(buf && size > 0){
			data.assign(buf, buf + size);
			free(buf);
			return true;
		}
		if(buf)
			free(buf);
	}
	return false;
}

static int
ensurePreviewWalkCycleLoaded(const char *groupName)
{
	int existing = findPreviewWalkCycleIndex(groupName);
	if(existing >= 0){
		PreviewWalkCycle &cycle = gPreviewWalkCycles[existing];
		return cycle.loaded ? existing : -1;
	}

	if(!loadPreviewMetadata() && gPreviewAnimGroups.empty())
		return -1;

	int groupIndex = findPreviewAnimGroupIndex(groupName);
	if(groupIndex < 0)
		groupIndex = findPreviewAnimGroupIndex("man");
	if(groupIndex < 0)
		return -1;

	PreviewWalkCycle cycle = {};
	copyPreviewString(cycle.groupName, sizeof(cycle.groupName), gPreviewAnimGroups[groupIndex].groupName);
	copyPreviewString(cycle.ifpFile, sizeof(cycle.ifpFile), gPreviewAnimGroups[groupIndex].ifpFile);
	copyPreviewString(cycle.walkAnim, sizeof(cycle.walkAnim), gPreviewAnimGroups[groupIndex].walkAnim);
	cycle.attempted = true;
	cycle.loaded = false;
	cycle.failureReason[0] = '\0';
	gPreviewWalkCycles.push_back(cycle);

	PreviewWalkCycle &loadedCycle = gPreviewWalkCycles.back();
	char ifpPath[128];
	if(snprintf(ifpPath, sizeof(ifpPath), "anim/%s.ifp", loadedCycle.ifpFile) >= (int)sizeof(ifpPath)){
		snprintf(loadedCycle.failureReason, sizeof(loadedCycle.failureReason), "ifp_path_too_long");
		return -1;
	}

	std::vector<uint8> ifpData;
	if(!loadLogicalPathData(ifpPath, ifpData) ||
	   !loadPreviewAnimation(ifpData, loadedCycle.walkAnim, loadedCycle.animation)){
		snprintf(loadedCycle.failureReason, sizeof(loadedCycle.failureReason), "missing_walk_animation");
		log("SAPaths: failed loading %s/%s for preview walkers\n",
			loadedCycle.ifpFile, loadedCycle.walkAnim);
		return -1;
	}

	loadedCycle.loaded = true;
	return (int)gPreviewWalkCycles.size() - 1;
}

static int
loadPreviewPedAssets(int pedDefIndex)
{
	if(pedDefIndex < 0 || pedDefIndex >= (int)gPreviewPedDefs.size())
		return -1;

	PreviewPedDef &pedDef = gPreviewPedDefs[pedDefIndex];
	int existing = findPreviewPedAssetIndex(pedDef.modelName, pedDef.txdName, pedDef.animGroup);
	if(existing >= 0)
		return gPreviewPedAssetCache[existing].loaded ? existing : -1;

	PreviewPedAssets assets = {};
	copyPreviewString(assets.modelName, sizeof(assets.modelName), pedDef.modelName);
	copyPreviewString(assets.txdName, sizeof(assets.txdName), pedDef.txdName);
	copyPreviewString(assets.animGroup, sizeof(assets.animGroup), pedDef.animGroup);
	assets.walkCycleIndex = ensurePreviewWalkCycleLoaded(assets.animGroup);
	assets.attempted = true;
	assets.loaded = false;
	assets.failureReason[0] = '\0';
	assets.animationDuration = 0.0f;
	gPreviewPedAssetCache.push_back(assets);

	PreviewPedAssets &entry = gPreviewPedAssetCache.back();
	if(entry.walkCycleIndex < 0){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "missing_walk_cycle");
		return -1;
	}

	char txdPath[128];
	char dffPath[128];
	if(snprintf(txdPath, sizeof(txdPath), "models/gta3.img/%s.txd", entry.txdName) >= (int)sizeof(txdPath) ||
	   snprintf(dffPath, sizeof(dffPath), "models/gta3.img/%s.dff", entry.modelName) >= (int)sizeof(dffPath)){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "model_path_too_long");
		return -1;
	}

	std::vector<uint8> txdData;
	if(!loadLogicalPathData(txdPath, txdData)){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "missing_txd");
		log("SAPaths: preview walker TXD not found: %s\n", txdPath);
		return -1;
	}

	rw::StreamMemory txdStream;
	txdStream.open(&txdData[0], txdData.size());
	if(findChunk(&txdStream, rw::ID_TEXDICTIONARY, nil, nil)){
		entry.txd = rw::TexDictionary::streamRead(&txdStream);
		if(entry.txd)
			ConvertTxd(entry.txd);
	}
	txdStream.close();
	if(entry.txd == nil){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "invalid_txd");
		return -1;
	}

	std::vector<uint8> dffData;
	if(!loadLogicalPathData(dffPath, dffData)){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "missing_dff");
		log("SAPaths: preview walker DFF not found: %s\n", dffPath);
		return -1;
	}

	rw::TexDictionary *prevTxd = rw::TexDictionary::getCurrent();
	rw::TexDictionary::setCurrent(entry.txd);
	rw::StreamMemory dffStream;
	dffStream.open(&dffData[0], dffData.size());
	entry.clump = loadRwClumpFromMemory(&dffStream);
	dffStream.close();
	rw::TexDictionary::setCurrent(prevTxd);
	if(entry.clump == nil){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "invalid_dff");
		return -1;
	}

	setupPreviewClump(entry.clump);
	rw::HAnimHierarchy *hier = getHAnimHierarchyFromClump(entry.clump);
	if(hier == nil){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "missing_hanim");
		return -1;
	}

	entry.baseLocalMatrices.resize(hier->numNodes);
	entry.tracksByNode.clear();
	entry.tracksByNode.resize(hier->numNodes);
	for(int i = 0; i < hier->numNodes; i++){
		if(hier->nodeInfo[i].frame)
			entry.baseLocalMatrices[i] = hier->nodeInfo[i].frame->matrix;
		else
			entry.baseLocalMatrices[i].setIdentity();
	}

	PreviewWalkCycle &cycle = gPreviewWalkCycles[entry.walkCycleIndex];
	entry.animationDuration = max(cycle.animation.duration, 0.001f);
	for(size_t i = 0; i < cycle.animation.nodes.size(); i++){
		PreviewAnimNode &track = cycle.animation.nodes[i];
		int index = hier->getIndex(track.nodeId);
		if(index < 0){
			for(int boneIndex = 0; boneIndex < hier->numNodes; boneIndex++){
				rw::Frame *frame = hier->nodeInfo[boneIndex].frame;
				if(frame == nil)
					continue;
				const char *boneName = gta::getNodeName(frame);
				if(boneName && rw::strcmp_ci(boneName, track.name) == 0){
					index = boneIndex;
					break;
				}
			}
		}
		if(index >= 0)
			entry.tracksByNode[index] = track;
	}

	entry.loaded = true;
	log("SAPaths: loaded preview walker assets (%s + %s)\n",
		entry.modelName, cycle.walkAnim);
	return (int)gPreviewPedAssetCache.size() - 1;
}

static int
loadPreviewVehicleAssets(int vehicleDefIndex)
{
	if(vehicleDefIndex < 0 || vehicleDefIndex >= (int)gPreviewVehicleDefs.size())
		return -1;

	PreviewVehicleDef &vehicleDef = gPreviewVehicleDefs[vehicleDefIndex];
	int existing = findPreviewVehicleAssetIndex(vehicleDef.modelName, vehicleDef.txdName);
	if(existing >= 0)
		return gPreviewVehicleAssetCache[existing].loaded ? existing : -1;

	PreviewVehicleAssets assets = {};
	copyPreviewString(assets.modelName, sizeof(assets.modelName), vehicleDef.modelName);
	copyPreviewString(assets.txdName, sizeof(assets.txdName), vehicleDef.txdName);
	assets.heavy = vehicleDef.heavy;
	assets.attempted = true;
	assets.loaded = false;
	assets.failureReason[0] = '\0';
	gPreviewVehicleAssetCache.push_back(assets);

	PreviewVehicleAssets &entry = gPreviewVehicleAssetCache.back();
	char dffPath[128];
	if(snprintf(dffPath, sizeof(dffPath), "models/gta3.img/%s.dff", entry.modelName) >= (int)sizeof(dffPath)){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "model_path_too_long");
		return -1;
	}

	entry.txd = loadPreviewVehicleTextureDictionary(entry.txdName);
	if(entry.txd == nil){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "missing_txd");
		log("SAPaths: preview vehicle TXD not found: %s\n", entry.txdName);
		return -1;
	}

	std::vector<uint8> dffData;
	if(!loadLogicalPathData(dffPath, dffData)){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "missing_dff");
		log("SAPaths: preview vehicle DFF not found: %s\n", dffPath);
		return -1;
	}

	rw::TexDictionary *prevTxd = rw::TexDictionary::getCurrent();
	rw::TexDictionary::setCurrent(entry.txd);
	rw::StreamMemory dffStream;
	dffStream.open(&dffData[0], dffData.size());
	entry.clump = loadRwClumpFromMemory(&dffStream);
	dffStream.close();
	rw::TexDictionary::setCurrent(prevTxd);
	if(entry.clump == nil){
		snprintf(entry.failureReason, sizeof(entry.failureReason), "invalid_dff");
		return -1;
	}

	setupPreviewClump(entry.clump);
	PrepareEditorVehicleVisuals(entry.clump);
	normalizePreviewVehicleMaterialColors(entry.clump);
	buildPreviewVehicleMaterialColorRoles(entry.clump, entry.materialColorRoles);
	entry.loaded = true;
	log("SAPaths: loaded preview vehicle assets (%s)\n", entry.modelName);
	return (int)gPreviewVehicleAssetCache.size() - 1;
}

static rw::V2d
getNaviPosition(const DiskCarPathLink &navi)
{
	rw::V2d pos = { navi.x * NAVI_POS_SCALE, navi.y * NAVI_POS_SCALE };
	return pos;
}

static float
getNaviWidth(const DiskCarPathLink &link)
{
	return link.pathWidth * NAVI_WIDTH_SCALE;
}

static int
getNaviOppositeLanes(const DiskCarPathLink &link)
{
	return (link.laneFlags >> 3) & 0x07;
}

static int
getNaviSameLanes(const DiskCarPathLink &link)
{
	return link.laneFlags & 0x07;
}

static void
setNaviOppositeLanes(DiskCarPathLink &link, int n)
{
	link.laneFlags = (link.laneFlags & ~0x38) | ((n & 0x07) << 3);
}

static void
setNaviSameLanes(DiskCarPathLink &link, int n)
{
	link.laneFlags = (link.laneFlags & ~0x07) | (n & 0x07);
}

static bool
getNaviTrafficLightDir(const DiskCarPathLink &link)
{
	return (link.laneFlags & 0x40) != 0;
}

static void
setNaviTrafficLightDir(DiskCarPathLink &link, bool on)
{
	link.laneFlags = on ? link.laneFlags | 0x40 : link.laneFlags & ~0x40;
}

static int
getNaviTrafficLightState(const DiskCarPathLink &link)
{
	return link.flags & 0x03;
}

static void
setNaviTrafficLightState(DiskCarPathLink &link, int state)
{
	link.flags = (link.flags & ~0x03) | (state & 0x03);
}

static bool
getNaviBridgeLights(const DiskCarPathLink &link)
{
	return (link.flags & 0x04) != 0;
}

static void
setNaviBridgeLights(DiskCarPathLink &link, bool on)
{
	link.flags = on ? link.flags | 0x04 : link.flags & ~0x04;
}

static float
getLaneOffset(const DiskCarPathLink &link)
{
	int opposite = getNaviOppositeLanes(link);
	int same = getNaviSameLanes(link);
	if(opposite == 0)
		return 0.5f - same*0.5f;
	if(same == 0)
		return 0.5f - opposite*0.5f;
	return getNaviWidth(link)/5.4f + 0.5f;
}

static rw::V3d
quadraticBezierV3d(const rw::V3d &a, const rw::V3d &b, const rw::V3d &c, float t)
{
	float u = 1.0f - t;
	return add(add(scale(a, u*u), scale(b, 2.0f*u*t)), scale(c, t*t));
}

static rw::V3d
quadraticBezierTangent(const rw::V3d &a, const rw::V3d &b, const rw::V3d &c, float t)
{
	return add(scale(sub(b, a), 2.0f*(1.0f - t)), scale(sub(c, b), 2.0f*t));
}

static void
buildPreviewTrafficCurveSamples(PreviewTrafficCar &car)
{
	car.curveSampleDistances[0] = 0.0f;
	rw::V3d prev = car.curveP0;
	float cumulative = 0.0f;
	for(int i = 1; i <= PREVIEW_TRAFFIC_CURVE_SAMPLES; i++){
		float t = (float)i / (float)PREVIEW_TRAFFIC_CURVE_SAMPLES;
		rw::V3d p = quadraticBezierV3d(car.curveP0, car.curveP1, car.curveP2, t);
		cumulative += length(sub(p, prev));
		car.curveSampleDistances[i] = cumulative;
		prev = p;
	}
	car.curveLength = max(0.01f, cumulative);
}

static float
getPreviewTrafficCurveTForDistance(const PreviewTrafficCar &car, float distance)
{
	float d = clamp(distance, 0.0f, car.curveLength);
	for(int i = 1; i <= PREVIEW_TRAFFIC_CURVE_SAMPLES; i++){
		float nextDistance = car.curveSampleDistances[i];
		if(d <= nextDistance){
			float prevDistance = car.curveSampleDistances[i - 1];
			float segLen = nextDistance - prevDistance;
			float segT = segLen > 0.0001f ? (d - prevDistance) / segLen : 0.0f;
			return ((float)(i - 1) + segT) / (float)PREVIEW_TRAFFIC_CURVE_SAMPLES;
		}
	}
	return 1.0f;
}

static rw::V3d
getPreviewTrafficTravelDirection(const DiskCarPathLink &navi, bool sameDirection)
{
	rw::V3d dir = { (float)navi.dirX, (float)navi.dirY, 0.0f };
	dir.z = 0.0f;
	float len = length(dir);
	if(len < 0.001f)
		dir = { 0.0f, 1.0f, 0.0f };
	else
		dir = scale(dir, 1.0f/len);
	if(!sameDirection)
		dir = scale(dir, -1.0f);
	return dir;
}

static int
getPreviewTrafficDirectionSign(const NodeAddress &from, const NodeAddress &to)
{
	if(to.areaId < from.areaId)
		return -1;
	if(to.areaId > from.areaId)
		return 1;
	return to.nodeId < from.nodeId ? -1 : 1;
}

static rw::V3d
getPreviewTrafficTravelDirection(const NodeAddress &from, const NodeAddress &to,
                                 const DiskCarPathLink &navi)
{
	rw::V3d dir = { (float)navi.dirX, (float)navi.dirY, 0.0f };
	dir.z = 0.0f;
	float len = length(dir);
	if(len < 0.001f)
		dir = { 0.0f, 1.0f, 0.0f };
	else
		dir = scale(dir, 1.0f/len);
	return scale(dir, (float)getPreviewTrafficDirectionSign(from, to));
}

static bool
isPreviewTrafficSegmentTravelReversed(const NodeAddress &from, const NodeAddress &to,
                                      const DiskCarPathLink &navi)
{
	Node *fromNode = getNode(from);
	Node *toNode = getNode(to);
	if(fromNode == nil || toNode == nil)
		return false;

	rw::V3d pathDir = sub(getNodePosition(*toNode), getNodePosition(*fromNode));
	pathDir.z = 0.0f;
	float pathLen = length(pathDir);
	if(pathLen < 0.001f)
		return false;
	pathDir = scale(pathDir, 1.0f/pathLen);

	rw::V3d travelDir = getPreviewTrafficTravelDirection(from, to, navi);
	return dot(pathDir, travelDir) < 0.0f;
}

static rw::V3d
getPreviewTrafficLaneBasisDirection(const DiskCarPathLink &navi)
{
	rw::V3d dir = { (float)navi.dirX, (float)navi.dirY, 0.0f };
	dir.z = 0.0f;
	float len = length(dir);
	if(len < 0.001f)
		return { 0.0f, 1.0f, 0.0f };
	return scale(dir, 1.0f/len);
}

static rw::V3d
getPreviewTrafficLaneBasisDirection(const NodeAddress &from, const NodeAddress &to,
                                    const DiskCarPathLink &navi)
{
	Node *fromNode = getNode(from);
	Node *toNode = getNode(to);
	if(fromNode && toNode){
		rw::V3d dir = sub(getNodePosition(*toNode), getNodePosition(*fromNode));
		dir.z = 0.0f;
		float len = length(dir);
		if(len >= 0.001f)
			return scale(dir, 1.0f/len);
	}
	return getPreviewTrafficLaneBasisDirection(navi);
}

static float
getPreviewTrafficLaneOffsetUnits(const DiskCarPathLink &navi, bool sameDirection, int laneIndex)
{
	int laneCount = sameDirection ? getNaviSameLanes(navi) : getNaviOppositeLanes(navi);
	if(laneCount <= 0)
		return 0.0f;
	laneIndex = clamp(laneIndex, 0, laneCount - 1);
	return getLaneOffset(navi) + laneIndex;
}

static rw::V3d
getPreviewTrafficCurveControlPoint(const rw::V3d &startPos, const rw::V3d &startDir,
                                   const rw::V3d &endPos, const rw::V3d &endDir, float z)
{
	rw::V3d chord = sub(endPos, startPos);
	chord.z = 0.0f;
	float chordLen = length(chord);
	rw::V3d mid = lerpV3d(startPos, endPos, 0.5f);
	mid.z = z;

	if(chordLen < 0.001f)
		return mid;

	float dirDot = dot(startDir, endDir);
	if(dirDot > 0.985f)
		return mid;

	float denom = startDir.x * endDir.y - startDir.y * endDir.x;
	if(std::fabs(denom) < 0.001f)
		return mid;

	float dx = endPos.x - startPos.x;
	float dy = endPos.y - startPos.y;
	float s = (dx * endDir.y - dy * endDir.x) / denom;
	float u = (dx * startDir.y - dy * startDir.x) / denom;
	if(s < 0.0f || u < 0.0f)
		return mid;

	rw::V3d control = add(startPos, scale(startDir, s));
	control.z = z;
	if(length(sub(control, mid)) > chordLen * 1.5f)
		return mid;
	return control;
}

static bool
getPreviewDirectedVehicleLink(const NodeAddress &from, const NodeAddress &to,
                              CarPathLinkAddress *outNaviAddr, DiskCarPathLink **outNavi,
                              bool *outSameDirection, int *outLaneCount)
{
	if(outNaviAddr)
		*outNaviAddr = { 0xFFFF };
	if(outNavi)
		*outNavi = nil;
	if(outSameDirection)
		*outSameDirection = false;
	if(outLaneCount)
		*outLaneCount = 0;

	Node *node = getNode(from);
	AreaData *area = getArea(from.areaId);
	if(node == nil || area == nil || !area->loaded)
		return false;

	for(int li = 0; li < node->numLinks(); li++){
		int slot = node->raw.baseLinkId + li;
		if(slot < 0 || slot >= (int)area->nodeLinks.size() || slot >= (int)area->naviLinks.size())
			continue;
		if(!(area->nodeLinks[slot].areaId == to.areaId && area->nodeLinks[slot].nodeId == to.nodeId))
			continue;

		CarPathLinkAddress naviAddr = area->naviLinks[slot];
		if(!naviAddr.isValid())
			return false;

		AreaData *naviArea = getArea(naviAddr.areaId());
		if(naviArea == nil || !naviArea->loaded || naviAddr.nodeId() >= naviArea->naviNodes.size())
			return false;

		DiskCarPathLink *navi = &naviArea->naviNodes[naviAddr.nodeId()];
		bool sameDirection =
			navi->attachedAreaId == to.areaId &&
			navi->attachedNodeId == to.nodeId;

		int laneCount = sameDirection ? getNaviSameLanes(*navi) : getNaviOppositeLanes(*navi);
		if(outNaviAddr)
			*outNaviAddr = naviAddr;
		if(outNavi)
			*outNavi = navi;
		if(outSameDirection)
			*outSameDirection = sameDirection;
		if(outLaneCount)
			*outLaneCount = laneCount;
		return laneCount > 0;
	}

	return false;
}

static DiskCarPathLink*
getPreviewTrafficNavi(CarPathLinkAddress addr)
{
	if(!addr.isValid())
		return nil;
	AreaData *naviArea = getArea(addr.areaId());
	if(naviArea == nil || !naviArea->loaded || addr.nodeId() >= naviArea->naviNodes.size())
		return nil;
	return &naviArea->naviNodes[addr.nodeId()];
}

static bool
hasPreviewTrafficLink(const NodeAddress &addr)
{
	Node *node = getNode(addr);
	AreaData *area = getArea(addr.areaId);
	if(node == nil || area == nil || !area->loaded)
		return false;

	for(int li = 0; li < node->numLinks(); li++){
		int slot = node->raw.baseLinkId + li;
		if(slot < 0 || slot >= (int)area->nodeLinks.size())
			continue;
		NodeAddress target = area->nodeLinks[slot];
		int laneCount = 0;
		if(getPreviewDirectedVehicleLink(addr, target, nil, nil, nil, &laneCount) && laneCount > 0)
			return true;
	}
	return false;
}

static rw::V3d
getPreviewTrafficLanePointAtNavi(const NodeAddress &from, const NodeAddress &to,
                                 const DiskCarPathLink &navi, bool sameDirection, int laneIndex, float z)
{
	rw::V3d dir = getPreviewTrafficTravelDirection(from, to, navi);
	float laneOffsetUnits = getPreviewTrafficLaneOffsetUnits(navi, sameDirection, laneIndex);
	float laneOffset = laneOffsetUnits * LANE_WIDTH;
	rw::V2d pos = getNaviPosition(navi);
	return {
		pos.x + laneOffset * dir.y,
		pos.y - laneOffset * dir.x,
		z
	};
}

static void dumpPreviewTrafficCarRouteDebug(const PreviewTrafficCar &car);
static int mapPreviewTrafficLaneIndex(const DiskCarPathLink &fromNavi, bool fromSameDirection, int fromLaneIndex,
                                      const DiskCarPathLink &toNavi, bool toSameDirection);

static void
dumpPreviewTrafficLinkDebug(const NodeAddress &source, const NodeAddress &target,
                            int slot, CarPathLinkAddress naviAddr)
{
	AreaData *area = getArea(source.areaId);
	Node *sourceNode = getNode(source);
	Node *targetNode = getNode(target);
	DiskCarPathLink *navi = getPreviewTrafficNavi(naviAddr);
	if(area == nil || sourceNode == nil || targetNode == nil || navi == nil){
		log("SAPaths debug: can't dump link %d:%d -> %d:%d (missing area/node/navi)\n",
		    source.areaId, source.nodeId, target.areaId, target.nodeId);
		return;
	}

	auto logDir = [](const char *label, const rw::V3d &dir) {
		log("  %s=(%.3f, %.3f, %.3f)\n", label, dir.x, dir.y, dir.z);
	};

	rw::V3d pathDir = sub(getNodePosition(*targetNode), getNodePosition(*sourceNode));
	pathDir.z = 0.0f;
	float pathLen = length(pathDir);
	if(pathLen > 0.001f)
		pathDir = scale(pathDir, 1.0f/pathLen);
	else
		pathDir = { 0.0f, 1.0f, 0.0f };

	bool forwardSame = false;
	int forwardLaneCount = 0;
	getPreviewDirectedVehicleLink(source, target, nil, nil, &forwardSame, &forwardLaneCount);
	bool reverseSame = false;
	int reverseLaneCount = 0;
	getPreviewDirectedVehicleLink(target, source, nil, nil, &reverseSame, &reverseLaneCount);

	rw::V3d currentTravelDir = getPreviewTrafficTravelDirection(source, target, *navi);
	rw::V3d vanillaTravelDir = getPreviewTrafficTravelDirection(*navi, forwardSame);
	rw::V2d naviPos = getNaviPosition(*navi);
	float z = (sourceNode->z() + targetNode->z()) * 0.5f;

	log("SAPaths debug link %d:%d -> %d:%d slot=%d navi=%d:%d\n",
	    source.areaId, source.nodeId, target.areaId, target.nodeId,
	    slot, naviAddr.areaId(), naviAddr.nodeId());
	log("  attachedTo=%d:%d dir=(%d,%d) width=%.3f lanes same=%d opp=%d laneOffsetBase=%.3f\n",
	    navi->attachedAreaId, navi->attachedNodeId, navi->dirX, navi->dirY,
	    getNaviWidth(*navi), getNaviSameLanes(*navi), getNaviOppositeLanes(*navi), getLaneOffset(*navi));
	log("  forwardSame=%d forwardLaneCount=%d reverseSame=%d reverseLaneCount=%d\n",
	    forwardSame ? 1 : 0, forwardLaneCount, reverseSame ? 1 : 0, reverseLaneCount);
	log("  naviPos=(%.3f, %.3f) sourcePos=(%.3f, %.3f) targetPos=(%.3f, %.3f)\n",
	    naviPos.x, naviPos.y, sourceNode->x(), sourceNode->y(), targetNode->x(), targetNode->y());
	logDir("pathDir", pathDir);
	logDir("travelDir.current", currentTravelDir);
	logDir("travelDir.sameFlag", vanillaTravelDir);

	for(int group = 0; group < 2; group++){
		bool sameDirection = group == 0;
		int laneCount = sameDirection ? getNaviSameLanes(*navi) : getNaviOppositeLanes(*navi);
		if(laneCount <= 0)
			continue;
		log("  group=%s laneCount=%d\n", sameDirection ? "same" : "opposite", laneCount);
		for(int lane = 0; lane < laneCount; lane++){
			rw::V3d point = getPreviewTrafficLanePointAtNavi(source, target, *navi, sameDirection, lane, z);
			float offsetUnits = getPreviewTrafficLaneOffsetUnits(*navi, sameDirection, lane);
			log("    lane=%d offsetUnits=%.3f point=(%.3f, %.3f, %.3f)\n",
			    lane, offsetUnits, point.x, point.y, point.z);
		}
	}

	bool foundTouchingCar = false;
	float bestNearestDistance = FLT_MAX;
	size_t bestNearestCarIndex = SIZE_MAX;
	rw::V3d bestNearestPos = { 0.0f, 0.0f, 0.0f };
	rw::V3d bestNearestTangent = { 0.0f, 1.0f, 0.0f };
	for(size_t i = 0; i < gPreviewTrafficCars.size(); i++){
		const PreviewTrafficCar &car = gPreviewTrafficCars[i];
		if(!car.active)
			continue;

		float t = getPreviewTrafficCurveTForDistance(car, car.distanceOnCurve);
		rw::V3d pos = quadraticBezierV3d(car.curveP0, car.curveP1, car.curveP2, t);
		rw::V3d tangent = quadraticBezierTangent(car.curveP0, car.curveP1, car.curveP2, t);
		tangent.z = 0.0f;
		float tangentLen = length(tangent);
		if(tangentLen > 0.001f)
			tangent = scale(tangent, 1.0f/tangentLen);
		else
			tangent = { 0.0f, 1.0f, 0.0f };

		float dx = pos.x - naviPos.x;
		float dy = pos.y - naviPos.y;
		float distanceToNavi = std::sqrt(dx*dx + dy*dy);
		if(distanceToNavi < bestNearestDistance){
			bestNearestDistance = distanceToNavi;
			bestNearestCarIndex = i;
			bestNearestPos = pos;
			bestNearestTangent = tangent;
		}

		bool touches = car.currentLinkAddr.raw == naviAddr.raw || car.nextLinkAddr.raw == naviAddr.raw;
		if(!touches)
			continue;
		foundTouchingCar = true;
		log("  previewCar[%u] prev=%d:%d cur=%d:%d tgt=%d:%d curLink=%d nextLink=%d curSame=%d nextSame=%d curLane=%d/%d nextLane=%d/%d dist=%.3f/%.3f pos=(%.3f, %.3f, %.3f)\n",
		    car.stableId,
		    car.previous.areaId, car.previous.nodeId,
		    car.current.areaId, car.current.nodeId,
		    car.target.areaId, car.target.nodeId,
		    car.currentLinkAddr.raw, car.nextLinkAddr.raw,
		    car.currentSameDirection ? 1 : 0, car.nextSameDirection ? 1 : 0,
		    car.currentLaneIndex, car.currentLaneCount,
		    car.nextLaneIndex, car.nextLaneCount,
		    car.distanceOnCurve, car.curveLength,
		    pos.x, pos.y, pos.z);
		logDir("    tangent", tangent);
		dumpPreviewTrafficCarRouteDebug(car);
	}

	if(bestNearestCarIndex != SIZE_MAX && !foundTouchingCar){
		const PreviewTrafficCar &car = gPreviewTrafficCars[bestNearestCarIndex];
		log("  nearestPreviewCar[%u] distanceToNavi=%.3f prev=%d:%d cur=%d:%d tgt=%d:%d curLink=%d nextLink=%d curSame=%d nextSame=%d curLane=%d/%d nextLane=%d/%d pos=(%.3f, %.3f, %.3f)\n",
		    car.stableId, bestNearestDistance,
		    car.previous.areaId, car.previous.nodeId,
		    car.current.areaId, car.current.nodeId,
		    car.target.areaId, car.target.nodeId,
		    car.currentLinkAddr.raw, car.nextLinkAddr.raw,
		    car.currentSameDirection ? 1 : 0, car.nextSameDirection ? 1 : 0,
		    car.currentLaneIndex, car.currentLaneCount,
		    car.nextLaneIndex, car.nextLaneCount,
		    bestNearestPos.x, bestNearestPos.y, bestNearestPos.z);
		logDir("    tangent", bestNearestTangent);
		dumpPreviewTrafficCarRouteDebug(car);
	}
}

static void
dumpPreviewTrafficCarRouteDebug(const PreviewTrafficCar &car)
{
	if(!car.active){
		log("SAPaths debug previewCar[%u] inactive\n", car.stableId);
		return;
	}

	auto dumpRouteSegment = [&](const char *label,
	                            const NodeAddress &from, const NodeAddress &to,
	                            CarPathLinkAddress naviAddr, bool sameDirection,
	                            int laneIndex, int laneCount) {
		DiskCarPathLink *navi = getPreviewTrafficNavi(naviAddr);
		Node *fromNode = getNode(from);
		Node *toNode = getNode(to);
		if(navi == nil || fromNode == nil || toNode == nil){
			log("  %s missing route data\n", label);
			return;
		}

		rw::V3d travelDirCurrent = getPreviewTrafficTravelDirection(from, to, *navi);
		rw::V3d travelDirSame = getPreviewTrafficTravelDirection(*navi, sameDirection);
		float z = (fromNode->z() + toNode->z()) * 0.5f;
		rw::V3d lanePoint = getPreviewTrafficLanePointAtNavi(from, to, *navi, sameDirection, laneIndex, z);

		log("  %s %d:%d -> %d:%d navi=%d:%d same=%d lane=%d/%d attachedTo=%d:%d dir=(%d,%d) lanes same=%d opp=%d\n",
		    label,
		    from.areaId, from.nodeId, to.areaId, to.nodeId,
		    naviAddr.areaId(), naviAddr.nodeId(),
		    sameDirection ? 1 : 0, laneIndex, laneCount,
		    navi->attachedAreaId, navi->attachedNodeId,
		    navi->dirX, navi->dirY,
		    getNaviSameLanes(*navi), getNaviOppositeLanes(*navi));
		log("    %s travelDir.current=(%.3f, %.3f, %.3f) travelDir.sameFlag=(%.3f, %.3f, %.3f) lanePoint=(%.3f, %.3f, %.3f)\n",
		    label,
		    travelDirCurrent.x, travelDirCurrent.y, travelDirCurrent.z,
		    travelDirSame.x, travelDirSame.y, travelDirSame.z,
		    lanePoint.x, lanePoint.y, lanePoint.z);
	};

	auto dumpOutgoingChoices = [&](void) {
		DiskCarPathLink *currentNavi = getPreviewTrafficNavi(car.currentLinkAddr);
		Node *current = getNode(car.current);
		AreaData *area = getArea(car.current.areaId);
		if(currentNavi == nil || current == nil || area == nil || !area->loaded)
			return;

		rw::V3d wantedDir = getPreviewTrafficTravelDirection(car.previous, car.current, *currentNavi);
		log("  outgoing candidates from %d:%d (wantedDir=(%.3f, %.3f, %.3f))\n",
		    car.current.areaId, car.current.nodeId, wantedDir.x, wantedDir.y, wantedDir.z);
		for(int li = 0; li < current->numLinks(); li++){
			int slot = current->raw.baseLinkId + li;
			if(slot < 0 || slot >= (int)area->nodeLinks.size())
				continue;
			NodeAddress targetAddr = area->nodeLinks[slot];
			Node *target = getNode(targetAddr);
			if(target == nil || target->waterNode())
				continue;

			CarPathLinkAddress naviAddr = { 0xFFFF };
			DiskCarPathLink *navi = nil;
			bool sameDirection = false;
			int laneCount = 0;
			if(!getPreviewDirectedVehicleLink(car.current, targetAddr, &naviAddr, &navi, &sameDirection, &laneCount) || laneCount <= 0)
				continue;

			rw::V3d candidateDir = getPreviewTrafficTravelDirection(car.current, targetAddr, *navi);
			float score = dot(candidateDir, wantedDir);
			float nodeBias = 0.0f;
			if(target){
				rw::V3d nodeDir = sub(getNodePosition(*target), getNodePosition(*current));
				nodeDir.z = 0.0f;
				float nodeLen = length(nodeDir);
				if(nodeLen > 0.001f){
					nodeDir = scale(nodeDir, 1.0f/nodeLen);
					nodeBias = dot(nodeDir, wantedDir) * 0.2f;
					score += nodeBias;
				}
			}
			if(targetAddr.isValid() &&
			   targetAddr.areaId == car.previous.areaId &&
			   targetAddr.nodeId == car.previous.nodeId)
				score -= 1.0f;

			int mappedLane = mapPreviewTrafficLaneIndex(*currentNavi, car.currentSameDirection,
				car.currentLaneIndex, *navi, sameDirection);
			log("    -> %d:%d navi=%d:%d same=%d lanes=%d mappedLane=%d score=%.3f nodeBias=%.3f chosen=%d attachedTo=%d:%d\n",
			    targetAddr.areaId, targetAddr.nodeId,
			    naviAddr.areaId(), naviAddr.nodeId(),
			    sameDirection ? 1 : 0, laneCount, mappedLane,
			    score, nodeBias,
			    (targetAddr.areaId == car.target.areaId && targetAddr.nodeId == car.target.nodeId) ? 1 : 0,
			    navi->attachedAreaId, navi->attachedNodeId);
		}
	};

	auto dumpIncomingChoices = [&](void) {
		Node *current = getNode(car.current);
		AreaData *area = getArea(car.current.areaId);
		Node *outgoing = getNode(car.target);
		if(current == nil || area == nil || !area->loaded)
			return;

		rw::V3d outgoingDir = { 0.0f, 1.0f, 0.0f };
		if(outgoing){
			outgoingDir = sub(getNodePosition(*outgoing), getNodePosition(*current));
			outgoingDir.z = 0.0f;
			float len = length(outgoingDir);
			if(len > 0.001f)
				outgoingDir = scale(outgoingDir, 1.0f/len);
		}

		log("  incoming candidates into %d:%d (outgoingDir=(%.3f, %.3f, %.3f))\n",
		    car.current.areaId, car.current.nodeId, outgoingDir.x, outgoingDir.y, outgoingDir.z);
		for(int li = 0; li < current->numLinks(); li++){
			int slot = current->raw.baseLinkId + li;
			if(slot < 0 || slot >= (int)area->nodeLinks.size())
				continue;
			NodeAddress prevAddr = area->nodeLinks[slot];
			if(prevAddr.areaId == car.target.areaId && prevAddr.nodeId == car.target.nodeId)
				continue;
			Node *previous = getNode(prevAddr);
			if(previous == nil || previous->waterNode())
				continue;

			CarPathLinkAddress naviAddr = { 0xFFFF };
			DiskCarPathLink *navi = nil;
			bool sameDirection = false;
			int laneCount = 0;
			if(!getPreviewDirectedVehicleLink(prevAddr, car.current, &naviAddr, &navi, &sameDirection, &laneCount) || laneCount <= 0)
				continue;

			rw::V3d incomingDir = sub(getNodePosition(*current), getNodePosition(*previous));
			incomingDir.z = 0.0f;
			float len = length(incomingDir);
			if(len < 0.001f)
				continue;
			incomingDir = scale(incomingDir, 1.0f/len);

			float score = dot(incomingDir, outgoingDir);
			int mappedLane = mapPreviewTrafficLaneIndex(*getPreviewTrafficNavi(car.nextLinkAddr), car.nextSameDirection,
				car.nextLaneIndex, *navi, sameDirection);
			log("    <- %d:%d navi=%d:%d same=%d lanes=%d mappedLane=%d score=%.3f chosen=%d attachedTo=%d:%d\n",
			    prevAddr.areaId, prevAddr.nodeId,
			    naviAddr.areaId(), naviAddr.nodeId(),
			    sameDirection ? 1 : 0, laneCount, mappedLane,
			    score,
			    (prevAddr.areaId == car.previous.areaId && prevAddr.nodeId == car.previous.nodeId) ? 1 : 0,
			    navi->attachedAreaId, navi->attachedNodeId);
		}
	};

	log("SAPaths debug previewCar[%u] route prev=%d:%d cur=%d:%d tgt=%d:%d curLink=%d nextLink=%d curSame=%d nextSame=%d curLane=%d/%d nextLane=%d/%d reverse=%d curveLen=%.3f dist=%.3f\n",
	    car.stableId,
	    car.previous.areaId, car.previous.nodeId,
	    car.current.areaId, car.current.nodeId,
	    car.target.areaId, car.target.nodeId,
	    car.currentLinkAddr.raw, car.nextLinkAddr.raw,
	    car.currentSameDirection ? 1 : 0, car.nextSameDirection ? 1 : 0,
	    car.currentLaneIndex, car.currentLaneCount,
	    car.nextLaneIndex, car.nextLaneCount,
	    car.traverseReversed ? 1 : 0,
	    car.curveLength, car.distanceOnCurve);
	dumpRouteSegment("current", car.previous, car.current, car.currentLinkAddr,
	                 car.currentSameDirection, car.currentLaneIndex, car.currentLaneCount);
	dumpRouteSegment("next", car.current, car.target, car.nextLinkAddr,
	                 car.nextSameDirection, car.nextLaneIndex, car.nextLaneCount);
	log("  curveP0=(%.3f, %.3f, %.3f) curveP1=(%.3f, %.3f, %.3f) curveP2=(%.3f, %.3f, %.3f)\n",
	    car.curveP0.x, car.curveP0.y, car.curveP0.z,
	    car.curveP1.x, car.curveP1.y, car.curveP1.z,
	    car.curveP2.x, car.curveP2.y, car.curveP2.z);
	if(car.hasLastRenderedPos)
		log("  lastMotionDir=(%.3f, %.3f, %.3f)\n",
		    car.lastMotionDir.x, car.lastMotionDir.y, car.lastMotionDir.z);
	dumpOutgoingChoices();
	dumpIncomingChoices();
}

static int
mapPreviewTrafficLaneIndex(const DiskCarPathLink &fromNavi, bool fromSameDirection, int fromLaneIndex,
                           const DiskCarPathLink &toNavi, bool toSameDirection)
{
	(void)fromNavi;
	(void)fromSameDirection;

	int toLaneCount = toSameDirection ? getNaviSameLanes(toNavi) : getNaviOppositeLanes(toNavi);
	if(toLaneCount <= 0)
		return 0;
	return clamp(fromLaneIndex, 0, toLaneCount - 1);
}

static bool
getPreviewTrafficLaneEndpoint(const NodeAddress &from, const NodeAddress &to,
                              int laneIndex, int laneCountHint, bool atTarget,
                              rw::V3d *outPoint)
{
	Node *fromNode = getNode(from);
	Node *toNode = getNode(to);
	if(fromNode == nil || toNode == nil || outPoint == nil)
		return false;

	CarPathLinkAddress naviAddr = { 0xFFFF };
	DiskCarPathLink *navi = nil;
	bool sameDirection = false;
	int laneCount = 0;
	float z = atTarget ? toNode->z() : fromNode->z();

	if(!atTarget){
		if(!getPreviewDirectedVehicleLink(from, to, &naviAddr, &navi, &sameDirection, &laneCount) || navi == nil || laneCount <= 0)
			return false;
		laneIndex = clamp(laneIndex, 0, laneCount - 1);
	}else{
		bool reverseSameDirection = false;
		if(!getPreviewDirectedVehicleLink(to, from, &naviAddr, &navi, &reverseSameDirection, nil) || navi == nil)
			return false;
		sameDirection = !reverseSameDirection;
		laneCount = sameDirection ? getNaviSameLanes(*navi) : getNaviOppositeLanes(*navi);
		if(laneCount <= 0)
			return false;
		if(laneCountHint > 0){
			CarPathLinkAddress fromNaviAddr = { 0xFFFF };
			DiskCarPathLink *fromNavi = nil;
			bool fromSameDirection = false;
			int fromLaneCount = 0;
			if(getPreviewDirectedVehicleLink(from, to, &fromNaviAddr, &fromNavi, &fromSameDirection, &fromLaneCount) &&
			   fromNavi && fromLaneCount > 0)
				laneIndex = mapPreviewTrafficLaneIndex(*fromNavi, fromSameDirection, laneIndex, *navi, sameDirection);
			else
				laneIndex = clamp((int)(((laneIndex + 0.5f) / laneCountHint) * laneCount), 0, laneCount - 1);
		}else
			laneIndex = clamp(laneIndex, 0, laneCount - 1);
	}

	*outPoint = getPreviewTrafficLanePointAtNavi(from, to, *navi, sameDirection, laneIndex, z);
	return true;
}

static bool
getPreviewTrafficCarApproxPosition(const PreviewTrafficCar &car, rw::V3d *outPos)
{
	if(outPos == nil || !car.active)
		return false;
	float t = getPreviewTrafficCurveTForDistance(car, car.distanceOnCurve);
	*outPos = quadraticBezierV3d(car.curveP0, car.curveP1, car.curveP2, t);
	return true;
}

static bool
getPreviewParkedCarApproxPosition(const PreviewParkedCar &car, rw::V3d *outPos)
{
	if(outPos == nil || !car.active)
		return false;
	*outPos = car.pos;
	return true;
}

static bool
isPreviewVehiclePositionOccupied(const rw::V3d &pos, float minSeparation)
{
	for(size_t i = 0; i < gPreviewTrafficCars.size(); i++){
		rw::V3d carPos;
		if(!getPreviewTrafficCarApproxPosition(gPreviewTrafficCars[i], &carPos))
			continue;
		if(length(sub(carPos, pos)) < minSeparation)
			return true;
	}
	for(size_t i = 0; i < gPreviewParkedCars.size(); i++){
		rw::V3d carPos;
		if(!getPreviewParkedCarApproxPosition(gPreviewParkedCars[i], &carPos))
			continue;
		if(length(sub(carPos, pos)) < minSeparation)
			return true;
	}
	return false;
}

enum {
	PREVIEW_LIGHT_GREEN = 0,
	PREVIEW_LIGHT_YELLOW = 1,
	PREVIEW_LIGHT_RED = 2,
};

static int
getPreviewTrafficLightCycleState(int trafficLightDir)
{
	int cycleTime = ((int)gPreviewTrafficLightTimeMs / 2) & 16383;
	if(trafficLightDir == 1){
		if(cycleTime < 5000)
			return PREVIEW_LIGHT_GREEN;
		if(cycleTime < 6000)
			return PREVIEW_LIGHT_YELLOW;
		return PREVIEW_LIGHT_RED;
	}
	if(trafficLightDir == 2){
		if(cycleTime < 6000)
			return PREVIEW_LIGHT_RED;
		if(cycleTime < 11000)
			return PREVIEW_LIGHT_GREEN;
		if(cycleTime < 12000)
			return PREVIEW_LIGHT_YELLOW;
		return PREVIEW_LIGHT_RED;
	}
	return PREVIEW_LIGHT_GREEN;
}

static bool
shouldPreviewTrafficCarStopForLight(const PreviewTrafficCar &car)
{
	DiskCarPathLink *nextNavi = getPreviewTrafficNavi(car.nextLinkAddr);
	if(nextNavi == nil)
		return false;

	int trafficLightState = getNaviTrafficLightState(*nextNavi);
	if(trafficLightState == 0)
		return false;

	bool attachedToCurrent =
		nextNavi->attachedAreaId == car.current.areaId &&
		nextNavi->attachedNodeId == car.current.nodeId;
	if(attachedToCurrent != getNaviTrafficLightDir(*nextNavi))
		return false;

	return getPreviewTrafficLightCycleState(trafficLightState) != PREVIEW_LIGHT_GREEN;
}

static float
getPreviewTrafficNodeCrossDistance(const PreviewTrafficCar &car)
{
	Node *current = getNode(car.current);
	if(current == nil)
		return car.curveLength;

	rw::V3d nodePos = getNodePosition(*current);
	float bestDistance = car.curveLength;
	float bestNodeDist = 999999.0f;
	for(int i = 0; i <= PREVIEW_TRAFFIC_CURVE_SAMPLES; i++){
		float t = (float)i / (float)PREVIEW_TRAFFIC_CURVE_SAMPLES;
		rw::V3d sample = quadraticBezierV3d(car.curveP0, car.curveP1, car.curveP2, t);
		float nodeDist = length(sub(sample, nodePos));
		if(nodeDist < bestNodeDist){
			bestNodeDist = nodeDist;
			bestDistance = car.curveSampleDistances[i];
		}
	}

	return bestDistance;
}

static float
getPreviewTrafficLightStopDistance(const PreviewTrafficCar &car)
{
	float stopBackoff = max(2.5f, car.heavy ? 4.5f : 3.5f);
	return clamp(getPreviewTrafficNodeCrossDistance(car) - stopBackoff, 0.0f, car.curveLength);
}

static bool
isPreviewTrafficCarDirectlyAheadOnRoute(const PreviewTrafficCar &car, const PreviewTrafficCar &other, float *outDistanceAhead)
{
	if(outDistanceAhead)
		*outDistanceAhead = 0.0f;
	if(!car.active || !other.active)
		return false;
	if(&car == &other)
		return false;

	float distanceAhead = 0.0f;
	if(other.current.areaId == car.current.areaId &&
	   other.current.nodeId == car.current.nodeId &&
	   other.target.areaId == car.target.areaId &&
	   other.target.nodeId == car.target.nodeId &&
	   other.nextLinkAddr.raw == car.nextLinkAddr.raw &&
	   other.nextLaneIndex == car.nextLaneIndex){
		distanceAhead = other.distanceOnCurve - car.distanceOnCurve;
	}else if(other.previous.areaId == car.current.areaId &&
	         other.previous.nodeId == car.current.nodeId &&
	         other.current.areaId == car.target.areaId &&
	         other.current.nodeId == car.target.nodeId &&
	         other.currentLinkAddr.raw == car.nextLinkAddr.raw &&
	         other.currentLaneIndex == car.nextLaneIndex){
		distanceAhead = (car.curveLength - car.distanceOnCurve) + other.distanceOnCurve;
	}else{
		return false;
	}

	if(distanceAhead <= 0.001f)
		return false;
	if(outDistanceAhead)
		*outDistanceAhead = distanceAhead;
	return true;
}

static float
getPreviewTrafficSpacingStopDistance(const PreviewTrafficCar &car)
{
	float wantedGap = car.heavy ? 9.0f : 7.0f;
	float bestDistanceAhead = 999999.0f;
	bool foundAhead = false;
	for(size_t i = 0; i < gPreviewTrafficCars.size(); i++){
		float distanceAhead = 0.0f;
		if(!isPreviewTrafficCarDirectlyAheadOnRoute(car, gPreviewTrafficCars[i], &distanceAhead))
			continue;
		if(distanceAhead < bestDistanceAhead){
			bestDistanceAhead = distanceAhead;
			foundAhead = true;
		}
	}

	if(!foundAhead)
		return car.curveLength;
	return clamp(car.distanceOnCurve + max(0.0f, bestDistanceAhead - wantedGap), 0.0f, car.curveLength);
}

static bool
arePreviewTrafficCarsInConflictingJunctionState(const PreviewTrafficCar &car, const PreviewTrafficCar &other)
{
	if(!car.active || !other.active || &car == &other)
		return false;
	if(car.current.areaId != other.current.areaId || car.current.nodeId != other.current.nodeId)
		return false;
	if(car.nextLinkAddr.raw == other.nextLinkAddr.raw && car.nextLaneIndex == other.nextLaneIndex)
		return false;
	if(car.previous.areaId == other.previous.areaId &&
	   car.previous.nodeId == other.previous.nodeId &&
	   car.target.areaId == other.target.areaId &&
	   car.target.nodeId == other.target.nodeId)
		return false;
	return true;
}

static bool
shouldPreviewTrafficCarYieldAtJunction(const PreviewTrafficCar &car)
{
	DiskCarPathLink *nextNavi = getPreviewTrafficNavi(car.nextLinkAddr);
	if(nextNavi && getNaviTrafficLightState(*nextNavi) != 0)
		return false;

	float ownCrossDistance = getPreviewTrafficNodeCrossDistance(car);
	float ownDistanceToNode = ownCrossDistance - car.distanceOnCurve;
	if(ownDistanceToNode < -3.0f || ownDistanceToNode > 12.0f)
		return false;

	for(size_t i = 0; i < gPreviewTrafficCars.size(); i++){
		const PreviewTrafficCar &other = gPreviewTrafficCars[i];
		if(!arePreviewTrafficCarsInConflictingJunctionState(car, other))
			continue;

		float otherCrossDistance = getPreviewTrafficNodeCrossDistance(other);
		float otherDistanceToNode = otherCrossDistance - other.distanceOnCurve;
		if(otherDistanceToNode < -3.0f || otherDistanceToNode > 12.0f)
			continue;

		if(otherDistanceToNode + 0.75f < ownDistanceToNode)
			return true;
		if(std::fabs(otherDistanceToNode - ownDistanceToNode) <= 0.75f &&
		   other.stableId < car.stableId)
			return true;
	}

	return false;
}

static float
getPreviewTrafficYieldStopDistance(const PreviewTrafficCar &car)
{
	float stopBackoff = max(2.0f, car.heavy ? 4.0f : 3.0f);
	return clamp(getPreviewTrafficNodeCrossDistance(car) - stopBackoff, 0.0f, car.curveLength);
}

static bool
pickPreviewTrafficSpawnNode(uint32 &seed, NodeAddress *outAddr, float preferredDistance, float minSeparation)
{
	std::vector<NodeAddress> candidates;
	std::vector<float> weights;
	candidates.reserve(256);
	weights.reserve(256);

	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData &area = gAreas[areaId];
		if(!area.loaded || !areaInDrawRange(areaId))
			continue;
		for(uint32 i = 0; i < area.numVehicleNodes; i++){
			Node &node = area.nodes[i];
			if(node.numLinks() <= 0 || node.waterNode() || node.isSwitchedOff())
				continue;
			if(!hasPreviewTrafficLink(node.address()))
				continue;
			rw::V3d pos = getNodePosition(node);
			float cameraDistance = TheCamera.distanceTo(pos);
			if(cameraDistance > PATH_DRAW_DIST*0.85f)
				continue;

			if(isPreviewVehiclePositionOccupied(pos, minSeparation))
				continue;

			candidates.push_back(node.address());
			const PreviewPopcycleSlot *slot = getPreviewPopcycleSlotForPosition(pos, nil);
			float weight = (float)max(1, node.spawnProbability() + 1);
			if(slot)
				weight *= max(1.0f, (float)slot->maxCars);
			float distanceBias = 1.0f;
			if(preferredDistance > 0.0f){
				float distanceDelta = std::fabs(cameraDistance - preferredDistance);
				float normalizedDelta = distanceDelta / max(40.0f, PATH_DRAW_DIST*0.35f);
				distanceBias = 1.25f / (1.0f + normalizedDelta*normalizedDelta*4.0f);
			}
			weight *= distanceBias;
			weights.push_back(weight);
		}
	}

	if(candidates.empty())
		return false;

	float totalWeight = 0.0f;
	for(size_t i = 0; i < weights.size(); i++)
		totalWeight += weights[i];

	float roll = previewSeedFloat01(seed) * totalWeight;
	for(size_t i = 0; i < candidates.size(); i++){
		if(roll < weights[i]){
			*outAddr = candidates[i];
			return true;
		}
		roll -= weights[i];
	}

	*outAddr = candidates.back();
	return true;
}

struct PreviewParkedSpawnState {
	NodeAddress current;
	NodeAddress target;
	CarPathLinkAddress naviAddr;
	bool sameDirection;
	float sideSign;
	rw::V3d pos;
	rw::V3d forward;
};

static bool
pickPreviewParkedSpawnState(uint32 &seed, PreviewParkedSpawnState *outState, float preferredDistance, float minSeparation)
{
	if(outState == nil)
		return false;

	std::vector<PreviewParkedSpawnState> candidates;
	std::vector<float> weights;
	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData *area = getArea(areaId);
		if(area == nil || !area->loaded || !areaInDrawRange(areaId))
			continue;

		for(uint32 ni = 0; ni < area->numVehicleNodes && ni < area->nodes.size(); ni++){
			Node &node = area->nodes[ni];
			if(node.numLinks() <= 0 || node.waterNode() || node.width() < 5.0f)
				continue;

			for(int li = 0; li < node.numLinks(); li++){
				int slot = node.raw.baseLinkId + li;
				if(slot < 0 || slot >= (int)area->nodeLinks.size())
					continue;
				NodeAddress targetAddr = area->nodeLinks[slot];
				Node *target = getNode(targetAddr);
				if(target == nil || target->waterNode())
					continue;

				CarPathLinkAddress naviAddr = { 0xFFFF };
				DiskCarPathLink *navi = nil;
				bool sameDirection = false;
				int laneCount = 0;
				if(!getPreviewDirectedVehicleLink(node.address(), targetAddr, &naviAddr, &navi, &sameDirection, &laneCount) ||
				   navi == nil || laneCount <= 0)
					continue;
				bool roadCross = slot < (int)area->intersections.size() &&
					getRoadCross(area->intersections[slot]);

				rw::V3d baseDir = getPreviewTrafficTravelDirection(node.address(), targetAddr, *navi);
				rw::V3d right = cross(baseDir, { 0.0f, 0.0f, 1.0f });
				float rightLen = length(right);
				if(rightLen < 0.001f)
					continue;
				right = scale(right, 1.0f/rightLen);

				rw::V3d startPos = getNodePosition(node);
				rw::V3d endPos = getNodePosition(*target);
				rw::V3d segment = sub(endPos, startPos);
				segment.z = 0.0f;
				float segmentLength = length(segment);
				if(segmentLength < 6.0f)
					continue;
				float nodeWidth = node.width();
				float targetWidth = target->width();
				float avgWidth = max(5.0f, (nodeWidth + targetWidth)*0.5f);
				int sameLanes = getNaviSameLanes(*navi);
				int oppositeLanes = getNaviOppositeLanes(*navi);
				int totalLanes = max(1, sameLanes + oppositeLanes);
				float carriageHalfWidth = max(avgWidth*0.45f, totalLanes * (LANE_WIDTH*0.5f));
				float curbClearance = node.notHighway() ? 1.2f : 2.0f;
				float shoulderOffset = carriageHalfWidth + curbClearance;
				float minProgress = 0.20f;
				float maxProgress = 0.80f;
				for(int sideIdx = 0; sideIdx < 2; sideIdx++){
					float sideSign = sideIdx == 0 ? 1.0f : -1.0f;
					float progress = minProgress + previewSeedFloat01(seed) * (maxProgress - minProgress);
					rw::V3d center = lerpV3d(startPos, endPos, progress);
					rw::V3d forward = baseDir;
					if(sideSign < 0.0f && oppositeLanes > 0)
						forward = scale(baseDir, -1.0f);
					rw::V3d pos = {
						center.x + right.x * shoulderOffset * sideSign,
						center.y + right.y * shoulderOffset * sideSign,
						center.z
					};
					float cameraDistance = TheCamera.distanceTo(pos);
					if(cameraDistance > PATH_DRAW_DIST*0.90f)
						continue;
					if(isPreviewVehiclePositionOccupied(pos, minSeparation))
						continue;

					PreviewParkedSpawnState state = {};
					state.current = node.address();
					state.target = targetAddr;
					state.naviAddr = naviAddr;
					state.sameDirection = sameDirection;
					state.sideSign = sideSign;
					state.pos = pos;
					state.forward = forward;
					candidates.push_back(state);

					float weight = (float)max(1, node.spawnProbability() + 1);
					if(node.notHighway())
						weight *= 1.9f;
					if(node.highway())
						weight *= 0.20f;
					if(roadCross)
						weight *= 0.18f;
					if(node.numLinks() > 2 || target->numLinks() > 2)
						weight *= 0.30f;
					if(node.width() < 7.0f)
						weight *= 1.25f;
					if(totalLanes <= 2)
						weight *= 1.20f;
					else if(totalLanes >= 4)
						weight *= 0.70f;
					if(segmentLength > 40.0f)
						weight *= 1.10f;
					if(preferredDistance > 0.0f){
						float distanceDelta = std::fabs(cameraDistance - preferredDistance);
						float normalizedDelta = distanceDelta / max(35.0f, PATH_DRAW_DIST*0.30f);
						weight *= 1.25f / (1.0f + normalizedDelta*normalizedDelta*4.0f);
					}
					weights.push_back(weight);
				}
			}
		}
	}

	if(candidates.empty())
		return false;

	float totalWeight = 0.0f;
	for(size_t i = 0; i < weights.size(); i++)
		totalWeight += weights[i];
	if(totalWeight <= 0.001f){
		int index = clamp((int)(previewSeedFloat01(seed) * candidates.size()), 0, (int)candidates.size() - 1);
		*outState = candidates[index];
		return true;
	}

	float roll = previewSeedFloat01(seed) * totalWeight;
	for(size_t i = 0; i < candidates.size(); i++){
		if(roll < weights[i]){
			*outState = candidates[i];
			return true;
		}
		roll -= weights[i];
	}

	*outState = candidates.back();
	return true;
}

static bool
chooseNextPreviewTrafficLink(const NodeAddress &currentAddr, const NodeAddress &previousAddr, uint32 &seed,
                             NodeAddress *outTarget, CarPathLinkAddress *outNaviAddr, int *outLaneIndex,
                             int *outLaneCount = nil, bool *outSameDirection = nil,
                             int previousLaneIndex = -1, int previousLaneCount = 0)
{
	Node *current = getNode(currentAddr);
	AreaData *area = getArea(currentAddr.areaId);
	if(current == nil || area == nil || !area->loaded || current->numLinks() <= 0)
		return false;

	rw::V3d wantedDir = { 0.0f, 1.0f, 0.0f };
	if(previousAddr.isValid()){
		Node *previous = getNode(previousAddr);
		if(previous){
			wantedDir = sub(getNodePosition(*current), getNodePosition(*previous));
			wantedDir.z = 0.0f;
			float wantedLen = length(wantedDir);
			if(wantedLen > 0.001f)
				wantedDir = scale(wantedDir, 1.0f/wantedLen);
		}
	}else{
		float angle = previewSeedFloat01(seed) * (PREVIEW_PI*2.0f);
		wantedDir = { std::sin(angle), std::cos(angle), 0.0f };
	}

	float bestScore = -999999.0f;
	bool found = false;
	for(int li = 0; li < current->numLinks(); li++){
		int slot = current->raw.baseLinkId + li;
		if(slot < 0 || slot >= (int)area->nodeLinks.size())
			continue;
		NodeAddress targetAddr = area->nodeLinks[slot];
		Node *target = getNode(targetAddr);
		if(target == nil || target->waterNode())
			continue;

		CarPathLinkAddress naviAddr = { 0xFFFF };
		DiskCarPathLink *navi = nil;
		bool sameDirection = false;
		int laneCount = 0;
		if(!getPreviewDirectedVehicleLink(currentAddr, targetAddr, &naviAddr, &navi, &sameDirection, &laneCount) || laneCount <= 0)
			continue;

		rw::V3d dir = sub(getNodePosition(*target), getNodePosition(*current));
		dir.z = 0.0f;
		float len = length(dir);
		if(len < 0.001f)
			continue;
		dir = scale(dir, 1.0f/len);

		float score = dot(dir, wantedDir);
		if(targetAddr.isValid() &&
		   targetAddr.areaId == previousAddr.areaId &&
		   targetAddr.nodeId == previousAddr.nodeId)
			score -= 0.75f;
		score += previewSeedFloat01(seed) * 0.2f;
		score += laneCount * 0.05f;

		if(!found || score > bestScore){
			bestScore = score;
			*outTarget = targetAddr;
			*outNaviAddr = naviAddr;
			if(outLaneCount)
				*outLaneCount = laneCount;
			if(outSameDirection)
				*outSameDirection = sameDirection;
			if(previousLaneIndex >= 0 && previousLaneCount > 0){
				CarPathLinkAddress previousNaviAddr = { 0xFFFF };
				DiskCarPathLink *previousNavi = nil;
				bool previousSameDirection = false;
				int resolvedPreviousLaneCount = 0;
				if(getPreviewDirectedVehicleLink(previousAddr, currentAddr, &previousNaviAddr, &previousNavi,
					&previousSameDirection, &resolvedPreviousLaneCount) &&
				   previousNavi && resolvedPreviousLaneCount > 0)
					*outLaneIndex = mapPreviewTrafficLaneIndex(*previousNavi, previousSameDirection, previousLaneIndex, *navi, sameDirection);
				else
					*outLaneIndex = clamp((int)(((previousLaneIndex + 0.5f) / previousLaneCount) * laneCount), 0, laneCount - 1);
			}else
				*outLaneIndex = clamp((int)(previewSeedFloat01(seed) * laneCount), 0, laneCount - 1);
			found = true;
		}
	}

	return found;
}

static bool
chooseNextPreviewTrafficLinkFromCurrentLink(const NodeAddress &currentAddr, const NodeAddress &previousAddr,
                                            CarPathLinkAddress currentLinkAddr, bool currentSameDirection,
                                            uint32 &seed, NodeAddress *outTarget, CarPathLinkAddress *outNaviAddr,
                                            int *outLaneIndex, int *outLaneCount = nil, bool *outSameDirection = nil,
                                            int previousLaneIndex = -1, int previousLaneCount = 0)
{
	DiskCarPathLink *currentNavi = getPreviewTrafficNavi(currentLinkAddr);
	if(currentNavi == nil)
		return chooseNextPreviewTrafficLink(currentAddr, previousAddr, seed, outTarget, outNaviAddr,
			outLaneIndex, outLaneCount, outSameDirection, previousLaneIndex, previousLaneCount);

	Node *current = getNode(currentAddr);
	AreaData *area = getArea(currentAddr.areaId);
	if(current == nil || area == nil || !area->loaded || current->numLinks() <= 0)
		return false;

	rw::V3d wantedDir = getPreviewTrafficTravelDirection(previousAddr, currentAddr, *currentNavi);
	float bestScore = -999999.0f;
	bool found = false;
	for(int li = 0; li < current->numLinks(); li++){
		int slot = current->raw.baseLinkId + li;
		if(slot < 0 || slot >= (int)area->nodeLinks.size())
			continue;
		NodeAddress targetAddr = area->nodeLinks[slot];
		Node *target = getNode(targetAddr);
		if(target == nil || target->waterNode())
			continue;

		CarPathLinkAddress naviAddr = { 0xFFFF };
		DiskCarPathLink *navi = nil;
		bool sameDirection = false;
		int laneCount = 0;
		if(!getPreviewDirectedVehicleLink(currentAddr, targetAddr, &naviAddr, &navi, &sameDirection, &laneCount) || laneCount <= 0)
			continue;

		rw::V3d candidateDir = getPreviewTrafficTravelDirection(currentAddr, targetAddr, *navi);
		float score = dot(candidateDir, wantedDir);

		if(targetAddr.isValid() &&
		   targetAddr.areaId == previousAddr.areaId &&
		   targetAddr.nodeId == previousAddr.nodeId)
			score -= 1.0f;

		Node *previous = getNode(previousAddr);
		if(previous && target){
			rw::V3d nodeDir = sub(getNodePosition(*target), getNodePosition(*current));
			nodeDir.z = 0.0f;
			float nodeLen = length(nodeDir);
			if(nodeLen > 0.001f){
				nodeDir = scale(nodeDir, 1.0f/nodeLen);
				score += dot(nodeDir, wantedDir) * 0.2f;
			}
		}

		score += previewSeedFloat01(seed) * 0.12f;
		score += laneCount * 0.05f;

		if(!found || score > bestScore){
			bestScore = score;
			*outTarget = targetAddr;
			*outNaviAddr = naviAddr;
			if(outLaneCount)
				*outLaneCount = laneCount;
			if(outSameDirection)
				*outSameDirection = sameDirection;
			if(previousLaneIndex >= 0 && previousLaneCount > 0)
				*outLaneIndex = mapPreviewTrafficLaneIndex(*currentNavi, currentSameDirection, previousLaneIndex, *navi, sameDirection);
			else
				*outLaneIndex = clamp((int)(previewSeedFloat01(seed) * laneCount), 0, laneCount - 1);
			found = true;
		}
	}

	return found;
}

static bool
choosePreviewIncomingTrafficLink(const NodeAddress &currentAddr, const NodeAddress &outgoingTargetAddr,
                                 uint32 &seed, NodeAddress *outPrevious,
                                 CarPathLinkAddress *outNaviAddr, int *outLaneIndex,
                                 int desiredLaneIndex = -1, int desiredLaneCount = 0,
                                 int *outLaneCount = nil, bool *outSameDirection = nil)
{
	Node *current = getNode(currentAddr);
	AreaData *area = getArea(currentAddr.areaId);
	Node *outgoing = getNode(outgoingTargetAddr);
	if(current == nil || area == nil || !area->loaded || current->numLinks() <= 0)
		return false;

	rw::V3d outgoingDir = { 0.0f, 1.0f, 0.0f };
	if(outgoing){
		outgoingDir = sub(getNodePosition(*outgoing), getNodePosition(*current));
		outgoingDir.z = 0.0f;
		float len = length(outgoingDir);
		if(len > 0.001f)
			outgoingDir = scale(outgoingDir, 1.0f/len);
	}

	float bestScore = -999999.0f;
	bool found = false;
	for(int li = 0; li < current->numLinks(); li++){
		int slot = current->raw.baseLinkId + li;
		if(slot < 0 || slot >= (int)area->nodeLinks.size())
			continue;

		NodeAddress prevAddr = area->nodeLinks[slot];
		if(prevAddr.areaId == outgoingTargetAddr.areaId && prevAddr.nodeId == outgoingTargetAddr.nodeId)
			continue;

		Node *previous = getNode(prevAddr);
		if(previous == nil || previous->waterNode())
			continue;

		CarPathLinkAddress naviAddr = { 0xFFFF };
		DiskCarPathLink *navi = nil;
		bool sameDirection = false;
		int laneCount = 0;
		if(!getPreviewDirectedVehicleLink(prevAddr, currentAddr, &naviAddr, &navi, &sameDirection, &laneCount) || laneCount <= 0)
			continue;

		rw::V3d incomingDir = sub(getNodePosition(*current), getNodePosition(*previous));
		incomingDir.z = 0.0f;
		float len = length(incomingDir);
		if(len < 0.001f)
			continue;
		incomingDir = scale(incomingDir, 1.0f/len);

		float score = dot(incomingDir, outgoingDir);
		score += previewSeedFloat01(seed) * 0.15f;
		score += laneCount * 0.05f;

		if(!found || score > bestScore){
			bestScore = score;
			*outPrevious = prevAddr;
			*outNaviAddr = naviAddr;
			if(outLaneCount)
				*outLaneCount = laneCount;
			if(outSameDirection)
				*outSameDirection = sameDirection;
			if(desiredLaneIndex >= 0 && desiredLaneCount > 0){
				CarPathLinkAddress desiredNaviAddr = { 0xFFFF };
				DiskCarPathLink *desiredNavi = nil;
				bool desiredSameDirection = false;
				int resolvedDesiredLaneCount = 0;
				if(getPreviewDirectedVehicleLink(currentAddr, outgoingTargetAddr, &desiredNaviAddr, &desiredNavi,
					&desiredSameDirection, &resolvedDesiredLaneCount) &&
				   desiredNavi && resolvedDesiredLaneCount > 0)
					*outLaneIndex = mapPreviewTrafficLaneIndex(*desiredNavi, desiredSameDirection, desiredLaneIndex, *navi, sameDirection);
				else
					*outLaneIndex = clamp((int)(((desiredLaneIndex + 0.5f) / desiredLaneCount) * laneCount), 0, laneCount - 1);
			}else
				*outLaneIndex = clamp((int)(previewSeedFloat01(seed) * laneCount), 0, laneCount - 1);
			found = true;
		}
	}

	return found;
}

static bool
getRoadCross(uint8 info)
{
	return (info & 0x01) != 0;
}

static void
setRoadCross(uint8 &info, bool on)
{
	info = on ? info | 0x01 : info & ~0x01;
}

static bool
getPedTrafficLight(uint8 info)
{
	return (info & 0x02) != 0;
}

static void
setPedTrafficLight(uint8 &info, bool on)
{
	info = on ? info | 0x02 : info & ~0x02;
}

static bool
isShortReadFailure(const char *reason)
{
	return strcmp(reason, "short_header") == 0 ||
	       strcmp(reason, "short_nodes") == 0 ||
	       strcmp(reason, "short_navis") == 0 ||
	       strcmp(reason, "short_links") == 0;
}

static const char*
loadSourceModeLabel(LoadSourceMode mode)
{
	switch(mode){
	case LOAD_SOURCE_IMG: return N_("IMG archive");
	case LOAD_SOURCE_LOOSE: return "data/Paths";
	case LOAD_SOURCE_AUTO:
	default: return N_("Auto");
	}
}

static const char*
activeLoadSourceLabel(ActiveLoadSource source)
{
	switch(source){
	case ACTIVE_LOAD_SOURCE_IMG: return N_("IMG archive");
	case ACTIVE_LOAD_SOURCE_LOOSE: return "data/Paths";
	default: return N_("none");
	}
}

static void
clearAreas(void)
{
	for(int i = 0; i < NUM_PATH_AREAS; i++)
		gAreas[i] = AreaData();
	gUndoBaselineValid = false;
	hoveredNode = nil;
	selectedNode = nil;
	gSelectedLinkIndex = -1;
}

static bool
parseAreaData(int areaId, const std::vector<uint8> &fileData, const char *sourcePath,
              const char *logicalPath,
              AreaData *outArea, size_t *outRequiredBytes, char *outReason, size_t outReasonSize)
{
	size_t offset = 0;
	if(outRequiredBytes)
		*outRequiredBytes = 0;
	if(outReason && outReasonSize > 0)
		outReason[0] = '\0';
	if(fileData.empty()){
		if(outReason && outReasonSize > 0)
			snprintf(outReason, outReasonSize, "empty_data");
		return false;
	}
	const uint8 *fileBytes = &fileData[0];

	AreaData area = {};
	if(logicalPath){
		strncpy(area.logicalPath, logicalPath, sizeof(area.logicalPath)-1);
		area.logicalPath[sizeof(area.logicalPath)-1] = '\0';
	}
	strncpy(area.sourcePath, sourcePath, sizeof(area.sourcePath)-1);
	area.sourcePath[sizeof(area.sourcePath)-1] = '\0';

	if(!readExact(fileBytes, fileData.size(), &offset, &area.numNodes, sizeof(area.numNodes)) ||
	   !readExact(fileBytes, fileData.size(), &offset, &area.numVehicleNodes, sizeof(area.numVehicleNodes)) ||
	   !readExact(fileBytes, fileData.size(), &offset, &area.numPedNodes, sizeof(area.numPedNodes)) ||
	   !readExact(fileBytes, fileData.size(), &offset, &area.numCarPathLinks, sizeof(area.numCarPathLinks)) ||
	   !readExact(fileBytes, fileData.size(), &offset, &area.numAddresses, sizeof(area.numAddresses))){
		if(outRequiredBytes)
			*outRequiredBytes = 5*sizeof(uint32);
		if(outReason && outReasonSize > 0)
			snprintf(outReason, outReasonSize, "short_header");
		return false;
	}

	size_t numLinkSlots = area.numAddresses > 0 ? area.numAddresses + NUM_DYNAMIC_LINK_SLOTS : 0;
	size_t requiredBytes = 5*sizeof(uint32) +
		sizeof(DiskNode)*area.numNodes +
		sizeof(DiskCarPathLink)*area.numCarPathLinks;
	if(area.numAddresses > 0){
		requiredBytes += sizeof(NodeAddress)*numLinkSlots;
		requiredBytes += sizeof(CarPathLinkAddress)*area.numAddresses;
		requiredBytes += sizeof(uint8)*numLinkSlots;
		requiredBytes += sizeof(uint8)*numLinkSlots;
	}
	if(outRequiredBytes)
		*outRequiredBytes = requiredBytes;

	if(area.numNodes != area.numVehicleNodes + area.numPedNodes){
		if(outReason && outReasonSize > 0)
			snprintf(outReason, outReasonSize, "invalid_counts");
		return false;
	}

	// Counts a damaged file can't hold, before making room for them.
	if(sizeof(DiskNode)*(size_t)area.numNodes > fileData.size() - offset){
		if(outReason && outReasonSize > 0)
			snprintf(outReason, outReasonSize, "short_nodes");
		return false;
	}
	area.nodes.resize(area.numNodes);
	for(uint32 i = 0; i < area.numNodes; i++){
		if(!readExact(fileBytes, fileData.size(), &offset, &area.nodes[i].raw, sizeof(DiskNode))){
			if(outReason && outReasonSize > 0)
				snprintf(outReason, outReasonSize, "short_nodes");
			return false;
		}
		area.nodes[i].ownerAreaId = areaId;
		area.nodes[i].index = i;
	}

	if(sizeof(DiskCarPathLink)*(size_t)area.numCarPathLinks > fileData.size() - offset){
		if(outReason && outReasonSize > 0)
			snprintf(outReason, outReasonSize, "short_navis");
		return false;
	}
	area.naviNodes.resize(area.numCarPathLinks);
	if(!area.naviNodes.empty() &&
	   !readExact(fileBytes, fileData.size(), &offset,
	              &area.naviNodes[0], sizeof(DiskCarPathLink)*area.naviNodes.size())){
		if(outReason && outReasonSize > 0)
			snprintf(outReason, outReasonSize, "short_navis");
		return false;
	}

	if(area.numAddresses > 0){
		if(sizeof(NodeAddress)*numLinkSlots > fileData.size() - offset){
			if(outReason && outReasonSize > 0)
				snprintf(outReason, outReasonSize, "short_links");
			return false;
		}
		area.nodeLinks.resize(numLinkSlots);
		area.linkLengths.resize(numLinkSlots);
		area.intersections.resize(numLinkSlots);
		area.naviLinks.resize(area.numAddresses);
		if(!readExact(fileBytes, fileData.size(), &offset,
		              &area.nodeLinks[0], sizeof(NodeAddress)*numLinkSlots) ||
		   !readExact(fileBytes, fileData.size(), &offset,
		              &area.naviLinks[0], sizeof(CarPathLinkAddress)*area.naviLinks.size()) ||
		   !readExact(fileBytes, fileData.size(), &offset,
		              &area.linkLengths[0], sizeof(uint8)*numLinkSlots) ||
		   !readExact(fileBytes, fileData.size(), &offset,
		              &area.intersections[0], sizeof(uint8)*numLinkSlots)){
			if(outReason && outReasonSize > 0)
				snprintf(outReason, outReasonSize, "short_links");
			return false;
		}
	}

	area.loaded = true;
	if(outArea)
		*outArea = std::move(area);
	return true;
}

static bool
loadAreaFromSource(int areaId, ActiveLoadSource source)
{
	gUndoBaselineValid = false;
	std::vector<uint8> fileData;
	size_t requiredBytes = 0;
	char sourcePath[1024];
	char logicalPath[64];
	char reason[64];
	sourcePath[0] = '\0';
	logicalPath[0] = '\0';
	reason[0] = '\0';

	bool gotData = source == ACTIVE_LOAD_SOURCE_IMG ?
		loadAreaImgData(areaId, fileData, sourcePath, sizeof(sourcePath), logicalPath, sizeof(logicalPath)) :
		loadAreaLooseData(areaId, fileData, sourcePath, sizeof(sourcePath), logicalPath, sizeof(logicalPath));
	if(!gotData){
		gLastLoadFailureArea = areaId;
		snprintf(gLastLoadFailurePath, sizeof(gLastLoadFailurePath), "%s", logicalPath[0] ? logicalPath : "(unresolved)");
		snprintf(gLastLoadFailureReason, sizeof(gLastLoadFailureReason), "couldn't_open");
		log("SAPaths: couldn't open nodes area %d from %s\n", areaId, logicalPath[0] ? logicalPath : activeLoadSourceLabel(source));
		return false;
	}
	if(fileData.empty()){
		gLastLoadFailureArea = areaId;
		snprintf(gLastLoadFailurePath, sizeof(gLastLoadFailurePath), "%s", sourcePath);
		snprintf(gLastLoadFailureReason, sizeof(gLastLoadFailureReason), "empty_data");
		log("SAPaths: empty nodes data in %s\n", sourcePath);
		return false;
	}

	AreaData parsed;
	size_t originalSize = fileData.size();
	if(source == ACTIVE_LOAD_SOURCE_IMG &&
	   !parseAreaData(areaId, fileData, sourcePath, logicalPath, &parsed, &requiredBytes, reason, sizeof(reason)) &&
	   isShortReadFailure(reason) &&
	   requiredBytes > fileData.size() &&
	   requiredBytes - fileData.size() <= MAX_LENIENT_IMG_OVERREAD_BYTES &&
	   logicalPath[0] != '\0' &&
	   ReadCdImageEntryByLogicalPathMinSize(logicalPath, requiredBytes, fileData, sourcePath, sizeof(sourcePath)) &&
	   parseAreaData(areaId, fileData, sourcePath, logicalPath, &parsed, &requiredBytes, reason, sizeof(reason))){
		int spillBytes = (int)(requiredBytes > originalSize ? requiredBytes - originalSize : 0);
		gUsedLenientImgRead = true;
		log("SAPaths: lenient IMG read recovered area %d from %s (needed %d extra bytes)\n",
		    areaId, sourcePath, spillBytes);
	}else if(!parseAreaData(areaId, fileData, sourcePath, logicalPath, &parsed, &requiredBytes, reason, sizeof(reason))){
		gLastLoadFailureArea = areaId;
		snprintf(gLastLoadFailurePath, sizeof(gLastLoadFailurePath), "%s", sourcePath[0] ? sourcePath : logicalPath);
		snprintf(gLastLoadFailureReason, sizeof(gLastLoadFailureReason), "%s", reason[0] ? reason : "parse_failed");
		if(strcmp(reason, "short_header") == 0)
			log("SAPaths: short header in %s\n", sourcePath);
		else if(strcmp(reason, "invalid_counts") == 0)
			log("SAPaths: invalid node counts in %s\n", sourcePath);
		else if(strcmp(reason, "short_nodes") == 0)
			log("SAPaths: short node table in %s\n", sourcePath);
		else if(strcmp(reason, "short_navis") == 0)
			log("SAPaths: short navi table in %s\n", sourcePath);
		else if(strcmp(reason, "short_links") == 0)
			log("SAPaths: short link table in %s\n", sourcePath);
		else
			log("SAPaths: failed parsing %s (%s)\n", sourcePath, reason[0] ? reason : "parse_failed");
		return false;
	}

	gAreas[areaId] = std::move(parsed);
	return true;
}

static bool
loadAllAreasFromSource(ActiveLoadSource source)
{
	for(int i = 0; i < NUM_PATH_AREAS; i++)
		if(!loadAreaFromSource(i, source))
			return false;
	return true;
}

static void
updateActiveLoadSourceDetail(void)
{
	gActiveLoadSourceDetail[0] = '\0';

	if(gActiveLoadSource == ACTIVE_LOAD_SOURCE_LOOSE){
		strncpy(gActiveLoadSourceDetail, "data/Paths", sizeof(gActiveLoadSourceDetail)-1);
		gActiveLoadSourceDetail[sizeof(gActiveLoadSourceDetail)-1] = '\0';
		return;
	}
	if(gActiveLoadSource != ACTIVE_LOAD_SOURCE_IMG)
		return;

	char firstArchive[256];
	firstArchive[0] = '\0';
	bool mixedArchives = false;
	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		const AreaData &area = gAreas[areaId];
		if(!area.loaded || area.logicalPath[0] == '\0')
			continue;

		char archiveLogicalPath[256];
		if(!extractArchiveLogicalPath(area.logicalPath, archiveLogicalPath, sizeof(archiveLogicalPath)))
			continue;

		if(firstArchive[0] == '\0'){
			strncpy(firstArchive, archiveLogicalPath, sizeof(firstArchive)-1);
			firstArchive[sizeof(firstArchive)-1] = '\0';
		}else if(strcmp(firstArchive, archiveLogicalPath) != 0){
			mixedArchives = true;
			break;
		}
	}

	if(mixedArchives){
		strncpy(gActiveLoadSourceDetail, "mixed IMG archives", sizeof(gActiveLoadSourceDetail)-1);
		gActiveLoadSourceDetail[sizeof(gActiveLoadSourceDetail)-1] = '\0';
	}else if(firstArchive[0] != '\0'){
		strncpy(gActiveLoadSourceDetail, firstArchive, sizeof(gActiveLoadSourceDetail)-1);
		gActiveLoadSourceDetail[sizeof(gActiveLoadSourceDetail)-1] = '\0';
	}
}

void
Reset(void)
{
	clearAreas();
	clearPreviewWalkers();
	clearPreviewTrafficCars();
	clearPreviewParkedCars();
	gLoadAttempted = false;
	gLoadSucceeded = false;
	gLoadFailed = false;
	gActiveLoadSource = ACTIVE_LOAD_SOURCE_NONE;
	gActiveLoadSourceDetail[0] = '\0';
	gUsedLenientImgRead = false;
	gLastLoadFailureArea = -1;
	gLastLoadFailurePath[0] = '\0';
	gLastLoadFailureReason[0] = '\0';
	gFolderSourceDir[0] = '\0';
	memset(gAreaFromSession, 0, sizeof(gAreaFromSession));
	memset(gAreaCustom, 0, sizeof(gAreaCustom));
	gBlockedCrossAreaNodeMove = false;
	gBlockedCrossAreaNaviMove = false;
}

void
EnsureLoaded(void)
{
	if(!isSA() || gLoadAttempted)
		return;

	gLoadAttempted = true;
	gLoadSucceeded = false;
	gLoadFailed = false;
	gUsedLenientImgRead = false;
	gActiveLoadSourceDetail[0] = '\0';
	gLastLoadFailureArea = -1;
	gLastLoadFailurePath[0] = '\0';
	gLastLoadFailureReason[0] = '\0';
	gActiveLoadSource = ACTIVE_LOAD_SOURCE_NONE;

	ActiveLoadSource attempts[2];
	int numAttempts = 0;
	switch(gLoadSourceMode){
	case LOAD_SOURCE_IMG:
		attempts[numAttempts++] = ACTIVE_LOAD_SOURCE_IMG;
		break;
	case LOAD_SOURCE_LOOSE:
		attempts[numAttempts++] = ACTIVE_LOAD_SOURCE_LOOSE;
		break;
	case LOAD_SOURCE_AUTO:
	default:
		attempts[numAttempts++] = ACTIVE_LOAD_SOURCE_IMG;
		attempts[numAttempts++] = ACTIVE_LOAD_SOURCE_LOOSE;
		break;
	}

	for(int i = 0; i < numAttempts; i++){
		clearAreas();
		if(loadAllAreasFromSource(attempts[i])){
			gLoadSucceeded = true;
			gActiveLoadSource = attempts[i];
			updateActiveLoadSourceDetail();
			break;
		}
	}

	gLoadFailed = !gLoadSucceeded;
	if(gLoadSucceeded){
		log("SAPaths: loaded %d streamed path areas from %s%s\n",
		    NUM_PATH_AREAS,
		    gActiveLoadSourceDetail[0] ? gActiveLoadSourceDetail : activeLoadSourceLabel(gActiveLoadSource),
		    gUsedLenientImgRead ? " (lenient IMG read)" : "");
	}else{
		clearAreas();
		log("SAPaths: failed to load streamed path areas using %s\n",
		    loadSourceModeLabel(gLoadSourceMode));
	}
}

static void
markAreaDirty(uint16 areaId)
{
	setAreaDirty(areaId, true);
}

static bool
findReciprocalLinkSlot(const NodeAddress &from, const NodeAddress &to, uint16 *outAreaId, int *outSlot)
{
	Node *target = getNode(to);
	if(target == nil)
		return false;

	AreaData *area = getArea(target->ownerAreaId);
	if(area == nil || !area->loaded)
		return false;

	for(int li = 0; li < target->numLinks(); li++){
		int slot = target->raw.baseLinkId + li;
		if(slot < 0 || slot >= (int)area->nodeLinks.size())
			continue;
		NodeAddress linked = area->nodeLinks[slot];
		if(linked.areaId != from.areaId || linked.nodeId != from.nodeId)
			continue;
		if(outAreaId)
			*outAreaId = target->ownerAreaId;
		if(outSlot)
			*outSlot = slot;
		return true;
	}
	return false;
}

static bool
canMoveAttachedNavisWithNode(const NodeAddress &changedAddr, const rw::V3d &delta)
{
	if(std::abs(delta.x) < 0.0001f && std::abs(delta.y) < 0.0001f)
		return true;

	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData &area = gAreas[areaId];
		if(!area.loaded)
			continue;
		for(uint32 i = 0; i < area.naviNodes.size(); i++){
			DiskCarPathLink &navi = area.naviNodes[i];
			if(navi.attachedAreaId != changedAddr.areaId || navi.attachedNodeId != changedAddr.nodeId)
				continue;
			rw::V2d pos = getNaviPosition(navi);
			if(!positionBelongsToArea(areaId, pos.x + delta.x, pos.y + delta.y))
				return false;
		}
	}
	return true;
}

static void
moveAttachedNavisWithNode(const NodeAddress &changedAddr, const rw::V3d &delta)
{
	if(std::abs(delta.x) < 0.0001f && std::abs(delta.y) < 0.0001f)
		return;

	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData &area = gAreas[areaId];
		if(!area.loaded)
			continue;

		bool changed = false;
		for(uint32 i = 0; i < area.naviNodes.size(); i++){
			DiskCarPathLink &navi = area.naviNodes[i];
			if(navi.attachedAreaId != changedAddr.areaId || navi.attachedNodeId != changedAddr.nodeId)
				continue;
			navi.x = (int16)clamp((int)std::floor((navi.x * NAVI_POS_SCALE + delta.x) / NAVI_POS_SCALE + (delta.x >= 0.0f ? 0.5f : -0.5f)), -32768, 32767);
			navi.y = (int16)clamp((int)std::floor((navi.y * NAVI_POS_SCALE + delta.y) / NAVI_POS_SCALE + (delta.y >= 0.0f ? 0.5f : -0.5f)), -32768, 32767);
			changed = true;
		}
		if(changed)
			markAreaEdited(area);
	}
}

bool
HasSelectedNode(void)
{
	EnsureLoaded();
	return selectedNode != nil;
}

bool
GetSelectedNodePosition(rw::V3d *pos)
{
	EnsureLoaded();
	if(selectedNode == nil || pos == nil)
		return false;
	*pos = getNodePosition(*selectedNode);
	return true;
}

static rw::V3d
quantizeNodePosition(const rw::V3d &pos)
{
	int16 qx = (int16)(pos.x / PATH_POS_SCALE);
	int16 qy = (int16)(pos.y / PATH_POS_SCALE);
	int16 qz = (int16)(pos.z / PATH_POS_SCALE);
	return {
		qx * PATH_POS_SCALE,
		qy * PATH_POS_SCALE,
		qz * PATH_POS_SCALE
	};
}

bool
SetSelectedNodePosition(const rw::V3d &pos, bool notifyChange)
{
	EnsureLoaded();
	if(selectedNode == nil)
		return false;

	rw::V3d current = getNodePosition(*selectedNode);
	rw::V3d quantizedPos = quantizeNodePosition(pos);
	rw::V3d delta = sub(quantizedPos, current);
	if(length(delta) < 0.0001f)
		return false;

	gBlockedCrossAreaNodeMove = false;
	gBlockedCrossAreaNaviMove = false;
	if(!positionBelongsToArea(selectedNode->ownerAreaId, quantizedPos.x, quantizedPos.y)){
		gBlockedCrossAreaNodeMove = true;
		return false;
	}

	if(isVehicleNode(selectedNode) && !canMoveAttachedNavisWithNode(selectedNode->address(), delta)){
		gBlockedCrossAreaNaviMove = true;
		return false;
	}

	selectedNode->setPosition(quantizedPos.x, quantizedPos.y, quantizedPos.z);
	setAreaDirty(selectedNode->ownerAreaId, notifyChange);
	if(isVehicleNode(selectedNode))
		moveAttachedNavisWithNode(selectedNode->address(), delta);
	refreshMetadataForNode(selectedNode->address());
	return true;
}

void
CommitSelectedNodeEdit(void)
{
	EnsureLoaded();
	if(selectedNode == nil)
		return;
	touchChangeSeq();
}

static void
refreshMetadataForNode(const NodeAddress &changedAddr)
{
	Node *changed = getNode(changedAddr);
	if(changed == nil)
		return;

	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData &area = gAreas[areaId];
		if(!area.loaded)
			continue;

		bool areaChanged = false;
		for(uint32 i = 0; i < area.nodes.size(); i++){
			Node &node = area.nodes[i];
			NodeAddress nodeAddr = node.address();
			for(int li = 0; li < node.numLinks(); li++){
				int slot = node.raw.baseLinkId + li;
				if(slot < 0 || slot >= (int)area.numAddresses || slot >= (int)area.nodeLinks.size())
					continue;
				NodeAddress linkedAddr = area.nodeLinks[slot];
				if(!linkedAddr.isValid())
					continue;
				if(!(nodeAddr.areaId == changedAddr.areaId && nodeAddr.nodeId == changedAddr.nodeId) &&
				   !(linkedAddr.areaId == changedAddr.areaId && linkedAddr.nodeId == changedAddr.nodeId))
					continue;
				Node *linked = getNode(linkedAddr);
				if(linked == nil)
					continue;
				area.linkLengths[slot] = computeLinkLength(node, *linked);
				areaChanged = true;
			}
		}
		if(areaChanged)
			markAreaEdited(area);
	}
}

static void
buildAreaFileData(const AreaData &area, std::vector<uint8> &out)
{
	out.clear();
	appendBytes(out, area.numNodes);
	appendBytes(out, area.numVehicleNodes);
	appendBytes(out, area.numPedNodes);
	appendBytes(out, area.numCarPathLinks);
	appendBytes(out, area.numAddresses);
	for(uint32 i = 0; i < area.nodes.size(); i++)
		appendBytes(out, area.nodes[i].raw);
	appendBytes(out, area.naviNodes);
	appendBytes(out, area.nodeLinks);
	appendBytes(out, area.naviLinks);
	appendBytes(out, area.linkLengths);
	appendBytes(out, area.intersections);
}

static void
drawNodeSphere(const rw::V3d &pos, const rw::RGBA &col, bool vehicle)
{
	CSphere sphere;
	sphere.center = pos;
	sphere.radius = NODE_DRAW_RADIUS;
	if(vehicle)
		RenderSphereAsWireBox(&sphere, col, nil);
	else
		RenderWireSphere(&sphere, col, nil);
}

// Nodes sit on the ground: drawn there, the lines between them dip in and
// out of the terrain and most of them hide behind it. Drawn a little higher.
static const float NODE_DRAW_LIFT = 0.3f;

static rw::V3d
nodeDrawPosition(const Node &node)
{
	rw::V3d p = getNodePosition(node);
	p.z += NODE_DRAW_LIFT;
	return p;
}

static void
drawNodeSet(bool vehicles)
{
	Ray ray;
	ray.start = TheCamera.m_position;
	ray.dir = normalize(TheCamera.m_mouseDir);
	static float hoveredNodeHitT = FLT_MAX;
	if(hoveredNode == nil)
		hoveredNodeHitT = FLT_MAX;

	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData &area = gAreas[areaId];
		if(!area.loaded || !areaInDrawRange(areaId))
			continue;
		uint32 start = vehicles ? 0 : area.numVehicleNodes;
		uint32 end = vehicles ? area.numVehicleNodes : area.numNodes;
		rw::RGBA baseCol = vehicles ? red : magenta;
		for(uint32 i = start; i < end; i++){
			Node &node = area.nodes[i];
			rw::V3d p = nodeDrawPosition(node);
			if(TheCamera.distanceTo(p) > PATH_DRAW_DIST)
				continue;

			rw::RGBA c = &node == selectedNode ? white : baseCol;
			CSphere sphere;
			sphere.center = p;
			sphere.radius = NODE_DRAW_RADIUS;
			float hitT = 0.0f;
			// Not while looking round: the cursor is hidden and held still.
			if(!gCameraLooking && IntersectRaySphere(ray, sphere, &hitT) && hitT >= 0.0f && hitT < hoveredNodeHitT){
				hoveredNode = &node;
				hoveredNodeHitT = hitT;
				c = cyan;
			}
			drawNodeSphere(p, c, vehicles);

			for(int li = 0; li < node.numLinks(); li++){
				int slot = node.raw.baseLinkId + li;
				if(slot < 0 || slot >= (int)area.nodeLinks.size())
					continue;
				Node *other = getNode(area.nodeLinks[slot]);
				if(other == nil)
					continue;
				rw::V3d q = nodeDrawPosition(*other);
				if(TheCamera.distanceTo(q) > PATH_DRAW_DIST && TheCamera.distanceTo(p) > PATH_DRAW_DIST)
					continue;
				bool selected = &node == selectedNode || other == selectedNode;
				rw::RGBA lc = &node == hoveredNode ? cyan :
					selected ? white :
					getRoadCross(area.intersections[slot]) ? yellow : baseCol;
				RenderLine(p, q, lc, lc);
			}
		}
	}
}

static void
drawVehicleLanes(void)
{
	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData &area = gAreas[areaId];
		if(!area.loaded || !areaInDrawRange(areaId))
			continue;
		for(uint32 i = 0; i < area.numVehicleNodes; i++){
			Node &node = area.nodes[i];
			rw::V3d p = nodeDrawPosition(node);
			if(TheCamera.distanceTo(p) > PATH_DRAW_DIST)
				continue;
			for(int li = 0; li < node.numLinks(); li++){
				int slot = node.raw.baseLinkId + li;
				if(slot < 0 || slot >= (int)area.numAddresses || slot >= (int)area.naviLinks.size())
					continue;
				Node *other = getNode(area.nodeLinks[slot]);
				if(other == nil)
					continue;
				CarPathLinkAddress naviAddr = area.naviLinks[slot];
				if(!naviAddr.isValid())
					continue;
				AreaData *naviArea = getArea(naviAddr.areaId());
				if(naviArea == nil || !naviArea->loaded || naviAddr.nodeId() >= naviArea->naviNodes.size())
					continue;
				DiskCarPathLink &navi = naviArea->naviNodes[naviAddr.nodeId()];
				rw::V3d q = nodeDrawPosition(*other);
				rw::V3d dir = sub(q, p);
				dir.z = 0.0f;
				if(length(dir) < 0.001f)
					continue;
				rw::V3d up = { 0.0f, 0.0f, 1.0f };
				rw::V3d right = normalize(cross(up, dir));
				float laneOff = getLaneOffset(navi);
				rw::V3d r1 = add(p, scale(right, laneOff*LANE_WIDTH));
				rw::V3d r2 = add(q, scale(right, laneOff*LANE_WIDTH));
				rw::V3d l1 = sub(p, scale(right, laneOff*LANE_WIDTH));
				rw::V3d l2 = sub(q, scale(right, laneOff*LANE_WIDTH));
				for(int l = 0; l < getNaviSameLanes(navi); l++)
					RenderLine(sub(l1, scale(right, LANE_WIDTH*l)), sub(l2, scale(right, LANE_WIDTH*l)), green, green);
				for(int l = 0; l < getNaviOppositeLanes(navi); l++)
					RenderLine(add(r1, scale(right, LANE_WIDTH*l)), add(r2, scale(right, LANE_WIDTH*l)), green, green);
			}
		}
	}
}

static void
drawArrow(const rw::V3d &start, const rw::V3d &dir, float lengthUnits, rw::RGBA col)
{
	rw::V3d n = dir;
	n.z = 0.0f;
	float len = length(n);
	if(len < 0.001f)
		return;
	n = scale(n, 1.0f/len);

	rw::V3d end = add(start, scale(n, lengthUnits));
	RenderLine(start, end, col, col);

	rw::V3d right = { n.y, -n.x, 0.0f };
	rw::V3d headBase = add(start, scale(n, lengthUnits*0.72f));
	float headSize = min(lengthUnits*0.28f, 3.0f);
	RenderLine(end, add(headBase, scale(right, headSize*0.5f)), col, col);
	RenderLine(end, sub(headBase, scale(right, headSize*0.5f)), col, col);
}

static void
drawPreviewTrafficLinkOverlayOneDirection(const NodeAddress &source, const NodeAddress &target,
                                          CarPathLinkAddress naviAddr, rw::RGBA laneCol, rw::RGBA arrowCol)
{
	DiskCarPathLink *navi = getPreviewTrafficNavi(naviAddr);
	Node *sourceNode = getNode(source);
	Node *targetNode = getNode(target);
	if(navi == nil || sourceNode == nil || targetNode == nil)
		return;

	bool sameDirection = false;
	int laneCount = 0;
	if(!getPreviewDirectedVehicleLink(source, target, nil, nil, &sameDirection, &laneCount) || laneCount <= 0)
		return;

	float z = (sourceNode->z() + targetNode->z()) * 0.5f + 0.35f;

	rw::V3d dir = getPreviewTrafficTravelDirection(source, target, *navi);
	for(int lane = 0; lane < laneCount; lane++){
		rw::V3d point = getPreviewTrafficLanePointAtNavi(source, target, *navi, sameDirection, lane, z);
		CSphere sphere;
		sphere.center = point;
		sphere.radius = 0.75f;
		RenderSphereAsCross(&sphere, laneCol, nil);
		drawArrow(point, dir, 7.0f, arrowCol);
	}
}

static float
distancePointToSegment2D(const rw::V3d &p, const rw::V3d &a, const rw::V3d &b)
{
	rw::V3d ab = sub(b, a);
	ab.z = 0.0f;
	float abLenSq = dot(ab, ab);
	if(abLenSq < 0.0001f){
		rw::V3d delta = sub(p, a);
		delta.z = 0.0f;
		return length(delta);
	}

	rw::V3d ap = sub(p, a);
	ap.z = 0.0f;
	float t = clamp(dot(ap, ab) / abLenSq, 0.0f, 1.0f);
	rw::V3d closest = add(a, scale(ab, t));
	rw::V3d delta = sub(p, closest);
	delta.z = 0.0f;
	return length(delta);
}

static void
drawPreviewTrafficCarDebugOverlay(const PreviewTrafficCar &car, rw::RGBA tangentCol, rw::RGBA frameCol)
{
	if(!car.active || car.clump == nil)
		return;

	float t = getPreviewTrafficCurveTForDistance(car, car.distanceOnCurve);
	rw::V3d pos = quadraticBezierV3d(car.curveP0, car.curveP1, car.curveP2, t);
	rw::V3d tangent = quadraticBezierTangent(car.curveP0, car.curveP1, car.curveP2, t);
	tangent.z = 0.0f;
	if(length(tangent) >= 0.001f)
		tangent = normalize(tangent);
	else
		tangent = { 0.0f, 1.0f, 0.0f };

	rw::V3d frameForward = car.clump->getFrame()->matrix.up;
	frameForward.z = 0.0f;
	if(length(frameForward) >= 0.001f)
		frameForward = normalize(frameForward);
	else
		frameForward = tangent;

	CSphere sphere;
	sphere.center = pos;
	sphere.radius = 0.9f;
	RenderSphereAsCross(&sphere, tangentCol, nil);
	drawArrow(pos, tangent, 9.0f, tangentCol);
	drawArrow(pos, frameForward, 5.5f, frameCol);
	if(car.hasLastRenderedPos && length(car.lastMotionDir) >= 0.001f)
		drawArrow(pos, car.lastMotionDir, 7.0f, { 255, 160, 0, 255 });
}

static void
drawSelectedPreviewTrafficCarsDebugOverlay(const NodeAddress &source, const NodeAddress &target,
                                           CarPathLinkAddress naviAddr)
{
	DiskCarPathLink *navi = getPreviewTrafficNavi(naviAddr);
	Node *sourceNode = getNode(source);
	Node *targetNode = getNode(target);
	if(navi == nil || sourceNode == nil || targetNode == nil)
		return;

	float z = (sourceNode->z() + targetNode->z()) * 0.5f;
	rw::V3d laneA = getPreviewTrafficLanePointAtNavi(source, target, *navi, false, 0, z);
	rw::V3d laneB = laneA;
	bool hasLaneSegment = false;
	bool sameDirection = false;
	int laneCount = 0;
	if(getPreviewDirectedVehicleLink(source, target, nil, nil, &sameDirection, &laneCount) && laneCount > 0){
		laneA = getPreviewTrafficLanePointAtNavi(source, target, *navi, sameDirection, 0, z);
		laneB = getPreviewTrafficLanePointAtNavi(source, target, *navi, sameDirection, laneCount - 1, z);
		hasLaneSegment = true;
	}

	bool foundTouching = false;
	float bestDistance = 999999.0f;
	const PreviewTrafficCar *nearest = nil;
	for(size_t i = 0; i < gPreviewTrafficCars.size(); i++){
		const PreviewTrafficCar &car = gPreviewTrafficCars[i];
		if(!car.active || car.clump == nil)
			continue;
		if(car.currentLinkAddr.raw == naviAddr.raw || car.nextLinkAddr.raw == naviAddr.raw){
			drawPreviewTrafficCarDebugOverlay(car, red, green);
			foundTouching = true;
			continue;
		}
		if(hasLaneSegment){
			float t = getPreviewTrafficCurveTForDistance(car, car.distanceOnCurve);
			rw::V3d pos = quadraticBezierV3d(car.curveP0, car.curveP1, car.curveP2, t);
			float distance = distancePointToSegment2D(pos, laneA, laneB);
			if(distance < bestDistance){
				bestDistance = distance;
				nearest = &car;
			}
		}
	}

	if(!foundTouching && nearest != nil)
		drawPreviewTrafficCarDebugOverlay(*nearest, red, green);
}

static void
drawSelectedPreviewTrafficDebugOverlay(void)
{
	if(selectedNode == nil || !isVehicleNode(selectedNode))
		return;

	AreaData *area = getArea(selectedNode->ownerAreaId);
	if(area == nil || gSelectedLinkIndex < 0 || gSelectedLinkIndex >= selectedNode->numLinks())
		return;

	int slot = selectedNode->raw.baseLinkId + gSelectedLinkIndex;
	if(slot < 0 || slot >= (int)area->nodeLinks.size() || slot >= (int)area->naviLinks.size())
		return;

	CarPathLinkAddress naviAddr = area->naviLinks[slot];
	if(!naviAddr.isValid())
		return;

	NodeAddress source = selectedNode->address();
	NodeAddress target = area->nodeLinks[slot];
	drawPreviewTrafficLinkOverlayOneDirection(source, target, naviAddr, cyan, white);
	drawSelectedPreviewTrafficCarsDebugOverlay(source, target, naviAddr);

	uint16 reciprocalAreaId = 0xFFFF;
	int reciprocalSlot = -1;
	if(findReciprocalLinkSlot(source, target, &reciprocalAreaId, &reciprocalSlot)){
		AreaData *recArea = getArea(reciprocalAreaId);
		if(recArea && reciprocalSlot >= 0 && reciprocalSlot < (int)recArea->naviLinks.size()){
			CarPathLinkAddress recNaviAddr = recArea->naviLinks[reciprocalSlot];
			if(recNaviAddr.isValid())
				drawPreviewTrafficLinkOverlayOneDirection(target, source, recNaviAddr, yellow, magenta);
		}
	}
}

static uint8
directionToOctant(const rw::V3d &dir)
{
	float angle = std::atan2(dir.x, dir.y);
	int octant = (int)std::floor((angle + PREVIEW_PI/8.0f) / (PREVIEW_PI/4.0f));
	octant %= 8;
	if(octant < 0)
		octant += 8;
	return (uint8)octant;
}

static bool
chooseNextPreviewPedNode(const NodeAddress &currentAddr, const NodeAddress &previousAddr, uint8 direction,
                        NodeAddress *outTarget, uint8 *outDirection)
{
	Node *current = getNode(currentAddr);
	if(current == nil || current->numLinks() <= 0)
		return false;
	*outTarget = { 0xFFFF, 0xFFFF };

	AreaData *area = getArea(current->ownerAreaId);
	if(area == nil)
		return false;

	float angle = direction * (PREVIEW_PI/4.0f);
	rw::V3d wantedDir = { std::sin(angle), std::cos(angle), 0.0f };
	float bestScore = -999999.0f;
	NodeAddress fallback = { 0xFFFF, 0xFFFF };
	rw::V3d fallbackDir = { 0.0f, 1.0f, 0.0f };

	for(int li = 0; li < current->numLinks(); li++){
		int slot = current->raw.baseLinkId + li;
		if(slot < 0 || slot >= (int)area->nodeLinks.size())
			continue;
		NodeAddress linkedAddr = area->nodeLinks[slot];
		Node *linked = getNode(linkedAddr);
		if(linked == nil)
			continue;
		if(!current->isSwitchedOff() && linked->isSwitchedOff())
			continue;
		if(!current->dontWander() && linked->dontWander())
			continue;

		rw::V3d delta = sub(getNodePosition(*linked), getNodePosition(*current));
		delta.z = 0.0f;
		float len = length(delta);
		if(len < 0.001f)
			continue;
		rw::V3d normalized = scale(delta, 1.0f/len);
		if(!fallback.isValid()){
			fallback = linkedAddr;
			fallbackDir = normalized;
		}
		float score = dot(normalized, wantedDir);
		if(score >= bestScore){
			bestScore = score;
			*outTarget = linkedAddr;
			if(outDirection)
				*outDirection = directionToOctant(normalized);
		}
	}

	if(!outTarget->isValid() && fallback.isValid()){
		*outTarget = fallback;
		if(outDirection)
			*outDirection = directionToOctant(fallbackDir);
	}

	if(outTarget->isValid() &&
	   outTarget->areaId == previousAddr.areaId &&
	   outTarget->nodeId == previousAddr.nodeId &&
	   fallback.isValid()){
		*outTarget = fallback;
		if(outDirection)
			*outDirection = directionToOctant(fallbackDir);
	}

	return outTarget->isValid();
}

static bool
pickPreviewSpawnNode(uint32 &seed, NodeAddress *outAddr)
{
	std::vector<NodeAddress> candidates;
	std::vector<float> weights;
	candidates.reserve(256);
	weights.reserve(256);

	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData &area = gAreas[areaId];
		if(!area.loaded || !areaInDrawRange(areaId))
			continue;
		for(uint32 i = area.numVehicleNodes; i < area.numNodes; i++){
			Node &node = area.nodes[i];
			if(node.numLinks() <= 0 || node.dontWander() || node.waterNode())
				continue;
			rw::V3d pos = getNodePosition(node);
			if(TheCamera.distanceTo(pos) > PATH_DRAW_DIST*0.75f)
				continue;
			candidates.push_back(node.address());
			float weight = 1.0f;
			const PreviewZoneState *state = nil;
			const PreviewPopcycleSlot *slot = getPreviewPopcycleSlotForPosition(pos, &state);
			if(slot)
				weight = max(1.0f, (float)slot->maxPeds);
			weights.push_back(weight);
		}
	}

	if(candidates.empty())
		return false;

	float totalWeight = 0.0f;
	for(size_t i = 0; i < weights.size(); i++)
		totalWeight += weights[i];
	float roll = previewSeedFloat01(seed) * totalWeight;
	int index = 0;
	for(size_t i = 0; i < candidates.size(); i++){
		if(roll < weights[i]){
			index = (int)i;
			break;
		}
		roll -= weights[i];
		index = (int)i;
	}
	*outAddr = candidates[index];
	return true;
}

static void
updatePreviewWalkerEndpoints(PreviewWalker &walker)
{
	Node *current = getNode(walker.current);
	Node *target = getNode(walker.target);
	if(current == nil || target == nil){
		walker.active = false;
		return;
	}

	uint32 fromSeed = walker.seed ^ (walker.current.areaId << 16) ^ walker.current.nodeId;
	uint32 toSeed = walker.seed ^ (walker.target.areaId << 16) ^ walker.target.nodeId;
	walker.fromPos = add(getNodePosition(*current), getPedWanderOffset(*current, fromSeed));
	walker.toPos = add(getNodePosition(*target), getPedWanderOffset(*target, toSeed));
}

static void
applyPreviewWalkerAnimation(PreviewWalker &walker)
{
	if(walker.clump == nil || walker.assetIndex < 0 || walker.assetIndex >= (int)gPreviewPedAssetCache.size())
		return;
	PreviewPedAssets &assets = gPreviewPedAssetCache[walker.assetIndex];
	if(!assets.loaded)
		return;

	rw::HAnimHierarchy *hier = getHAnimHierarchyFromClump(walker.clump);
	if(hier == nil || hier->numNodes <= 0)
		return;

	float animTime = walker.animTime;
	if(assets.animationDuration > 0.001f)
		animTime = std::fmod(animTime, assets.animationDuration);

	rw::Matrix rootMat;
	rw::Frame *hierRoot = hier->parentFrame;
	rw::Frame *rootParent = hierRoot ? hierRoot->getParent() : nil;
	if(hierRoot && rootParent && !(hier->flags & rw::HAnimHierarchy::LOCALSPACEMATRICES))
		rootMat = *rootParent->getLTM();
	else
		rootMat.setIdentity();

	rw::Matrix *parentMat = &rootMat;
	rw::Matrix *stack[64];
	rw::Matrix **sp = stack;
	*sp++ = parentMat;

	for(int i = 0; i < hier->numNodes; i++){
		rw::Matrix local = assets.baseLocalMatrices[i];
		const PreviewAnimNode &track = assets.tracksByNode[i];
		if(!track.keyFrames.empty()){
			rw::Quat rotation;
			rw::V3d translation;
			if(samplePreviewTrack(track, animTime, &rotation, &translation)){
				rw::V3d localPos = local.pos;
				local.rotate(rotation, rw::COMBINEREPLACE);
				local.pos = localPos;
				if(track.type & PREVIEW_HAS_TRANS){
					if(i == 0){
						local.pos.x = 0.0f;
						local.pos.y = 0.0f;
						local.pos.z = translation.z;
					}else
						local.pos = translation;
				}
			}
		}

		rw::Matrix::mult(&hier->matrices[i], &local, parentMat);
		if(hier->nodeInfo[i].flags & rw::HAnimHierarchy::PUSH){
			if(sp < stack + 64)
				*sp++ = parentMat;
		}
		parentMat = &hier->matrices[i];
		if(hier->nodeInfo[i].flags & rw::HAnimHierarchy::POP){
			if(sp > stack)
				parentMat = *--sp;
			else
				parentMat = &rootMat;
		}
	}
}

static bool
resetPreviewWalker(PreviewWalker &walker, uint32 seed)
{
	destroyPreviewWalker(walker);
	if(!loadPreviewMetadata() && gPreviewPedDefs.empty())
		return false;

	walker.seed = seed;
	walker.active = true;
	walker.previous = { 0xFFFF, 0xFFFF };
	walker.current = { 0xFFFF, 0xFFFF };
	walker.target = { 0xFFFF, 0xFFFF };
	walker.assetIndex = -1;
	walker.direction = (uint8)(advancePreviewSeed(walker.seed) & 7);
	walker.segmentT = previewSeedFloat01(walker.seed);
	walker.speed = 1.0f + previewSeedFloat01(walker.seed)*0.45f;

	if(!pickPreviewSpawnNode(walker.seed, &walker.current))
		return false;
	if(!chooseNextPreviewPedNode(walker.current, walker.previous, walker.direction, &walker.target, &walker.direction))
		return false;

	rw::V3d spawnPos = getNodePosition(*getNode(walker.current));
	for(int attempts = 0; attempts < 20; attempts++){
		int pedIndex = choosePreviewPedDefForPosition(spawnPos, walker.seed);
		if(pedIndex < 0){
			pedIndex = (int)(previewSeedFloat01(walker.seed) * gPreviewPedDefs.size());
			pedIndex = clamp(pedIndex, 0, (int)gPreviewPedDefs.size()-1);
		}
		walker.assetIndex = loadPreviewPedAssets(pedIndex);
		if(walker.assetIndex >= 0)
			break;
	}
	if(walker.assetIndex < 0)
		return false;

	PreviewPedAssets &assets = gPreviewPedAssetCache[walker.assetIndex];
	walker.clump = assets.clump->clone();
	if(walker.clump == nil)
		return false;
	setupPreviewClump(walker.clump);
	walker.animTime = previewSeedFloat01(walker.seed) * assets.animationDuration;

	updatePreviewWalkerEndpoints(walker);
	return true;
}

static void
advancePreviewWalkerSegment(PreviewWalker &walker)
{
	walker.previous = walker.current;
	walker.current = walker.target;
	walker.target = { 0xFFFF, 0xFFFF };
	walker.segmentT = 0.0f;
	if(!chooseNextPreviewPedNode(walker.current, walker.previous, walker.direction, &walker.target, &walker.direction))
		walker.active = false;
	else
		updatePreviewWalkerEndpoints(walker);
}

static void
updatePreviewWalker(PreviewWalker &walker)
{
	if(!walker.active){
		resetPreviewWalker(walker, walker.seed + 1);
		return;
	}

	rw::V3d approxPos = lerpV3d(walker.fromPos, walker.toPos, clamp(walker.segmentT, 0.0f, 1.0f));
	if(TheCamera.distanceTo(approxPos) > PATH_DRAW_DIST*1.5f){
		walker.active = false;
		resetPreviewWalker(walker, walker.seed + 31);
		return;
	}

	if(gPlayAnimations)
		walker.animTime += timeStep;

	for(int steps = 0; steps < 4; steps++){
		rw::V3d delta = sub(walker.toPos, walker.fromPos);
		float segmentLength = length(delta);
		if(segmentLength < 0.01f){
			advancePreviewWalkerSegment(walker);
			if(!walker.active){
				resetPreviewWalker(walker, walker.seed + 17);
				return;
			}
			continue;
		}

		walker.segmentT += (walker.speed * timeStep) / segmentLength;
		if(walker.segmentT < 1.0f)
			break;
		walker.segmentT -= 1.0f;
		advancePreviewWalkerSegment(walker);
		if(!walker.active){
			resetPreviewWalker(walker, walker.seed + 17);
			return;
		}
	}

	rw::V3d pos = lerpV3d(walker.fromPos, walker.toPos, clamp(walker.segmentT, 0.0f, 1.0f));
	pos.z += PREVIEW_PED_Z_OFFSET;
	rw::V3d dir = sub(walker.toPos, walker.fromPos);
	dir.z = 0.0f;
	float dirLen = length(dir);
	if(dirLen < 0.001f)
		dir = { 0.0f, 1.0f, 0.0f };
	else
		dir = scale(dir, 1.0f/dirLen);

	rw::Matrix world;
	world.setIdentity();
	world.lookAt({ 0.0f, 0.0f, 1.0f }, dir);
	world.pos = pos;
	walker.clump->getFrame()->matrix = world;
	walker.clump->getFrame()->updateObjects();
	applyPreviewWalkerAnimation(walker);
}

static void
renderPreviewWalkers(void)
{
	if(!gRenderSaPedPathWalkers || gSaPedPathWalkerCount <= 0)
		return;
	if(!loadPreviewMetadata() && gPreviewPedDefs.empty())
		return;

	int wantedCount = clamp(gSaPedPathWalkerCount, 0, 32);
	while((int)gPreviewWalkers.size() > wantedCount){
		destroyPreviewWalker(gPreviewWalkers.back());
		gPreviewWalkers.pop_back();
	}
	while((int)gPreviewWalkers.size() < wantedCount){
		PreviewWalker walker = {};
		walker.seed = 0x12345678u + (uint32)gPreviewWalkers.size()*0x1020304u;
		resetPreviewWalker(walker, walker.seed);
		gPreviewWalkers.push_back(walker);
	}

	rw::SetRenderState(rw::ZTESTENABLE, 1);
	rw::SetRenderState(rw::ZWRITEENABLE, 1);
	rw::SetRenderState(rw::FOGENABLE, 0);
	rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
	gPreviewTrafficLightTimeMs += timeStep * (1000.0f/60.0f);
	rw::RGBAf savedAmbient = pAmbient->color;
	rw::RGBAf savedDirect = pDirect->color;
	pAmbient->setColor(0.75f, 0.75f, 0.75f);
	pDirect->setColor(0.55f, 0.55f, 0.55f);

	for(size_t i = 0; i < gPreviewWalkers.size(); i++){
		updatePreviewWalker(gPreviewWalkers[i]);
		if(gPreviewWalkers[i].active && gPreviewWalkers[i].clump)
			gPreviewWalkers[i].clump->render();
	}

	pAmbient->setColor(savedAmbient.red, savedAmbient.green, savedAmbient.blue);
	pDirect->setColor(savedDirect.red, savedDirect.green, savedDirect.blue);
	rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
}

static bool
updatePreviewTrafficCarCurve(PreviewTrafficCar &car)
{
	Node *previous = getNode(car.previous);
	Node *current = getNode(car.current);
	Node *target = getNode(car.target);
	if(previous == nil || current == nil || target == nil){
		car.active = false;
		return false;
	}

	DiskCarPathLink *currentNavi = getPreviewTrafficNavi(car.currentLinkAddr);
	DiskCarPathLink *nextNavi = getPreviewTrafficNavi(car.nextLinkAddr);
	if(currentNavi == nil || nextNavi == nil){
		car.active = false;
		return false;
	}

	car.currentLaneCount = car.currentSameDirection ? getNaviSameLanes(*currentNavi) : getNaviOppositeLanes(*currentNavi);
	car.nextLaneCount = car.nextSameDirection ? getNaviSameLanes(*nextNavi) : getNaviOppositeLanes(*nextNavi);
	if(car.currentLaneCount <= 0 || car.nextLaneCount <= 0){
		car.active = false;
		return false;
	}
	car.currentLaneIndex = clamp(car.currentLaneIndex, 0, car.currentLaneCount - 1);
	car.nextLaneIndex = clamp(car.nextLaneIndex, 0, car.nextLaneCount - 1);

	rw::V3d currentDir = getPreviewTrafficTravelDirection(car.previous, car.current, *currentNavi);
	rw::V3d nextDir = getPreviewTrafficTravelDirection(car.current, car.target, *nextNavi);
	float startZ, endZ;
	rw::V3d startDir, endDir;
	if(!car.traverseReversed){
		startZ = (previous->z() + current->z()) * 0.5f;
		endZ = (current->z() + target->z()) * 0.5f;
		car.curveP0 = getPreviewTrafficLanePointAtNavi(car.previous, car.current, *currentNavi,
			car.currentSameDirection, car.currentLaneIndex, startZ);
		car.curveP2 = getPreviewTrafficLanePointAtNavi(car.current, car.target, *nextNavi,
			car.nextSameDirection, car.nextLaneIndex, endZ);
		startDir = currentDir;
		endDir = nextDir;
	}else{
		startZ = (current->z() + target->z()) * 0.5f;
		endZ = (previous->z() + current->z()) * 0.5f;
		car.curveP0 = getPreviewTrafficLanePointAtNavi(car.current, car.target, *nextNavi,
			car.nextSameDirection, car.nextLaneIndex, startZ);
		car.curveP2 = getPreviewTrafficLanePointAtNavi(car.previous, car.current, *currentNavi,
			car.currentSameDirection, car.currentLaneIndex, endZ);
		startDir = nextDir;
		endDir = currentDir;
	}
	float controlZ = (startZ + endZ) * 0.5f;
	car.curveP1 = getPreviewTrafficCurveControlPoint(car.curveP0, startDir, car.curveP2, endDir, controlZ);
	buildPreviewTrafficCurveSamples(car);
	return true;
}

static bool
previewTrafficCarTouchesDirtyArea(const PreviewTrafficCar &car)
{
	auto areaIsDirty = [](uint16 areaId) {
		AreaData *area = getArea(areaId);
		return area && area->loaded && area->dirty;
	};

	return (car.previous.isValid() && areaIsDirty(car.previous.areaId)) ||
	       (car.current.isValid() && areaIsDirty(car.current.areaId)) ||
	       (car.target.isValid() && areaIsDirty(car.target.areaId)) ||
	       (car.currentLinkAddr.isValid() && areaIsDirty(car.currentLinkAddr.areaId())) ||
	       (car.nextLinkAddr.isValid() && areaIsDirty(car.nextLinkAddr.areaId()));
}

static bool
isPreviewTrafficCarPathStateValid(const PreviewTrafficCar &car)
{
	if(!car.previous.isValid() || !car.current.isValid() || !car.target.isValid())
		return false;

	CarPathLinkAddress resolvedCurrentLinkAddr = { 0xFFFF };
	bool resolvedCurrentSameDirection = false;
	int resolvedCurrentLaneCount = 0;
	if(!getPreviewDirectedVehicleLink(car.previous, car.current, &resolvedCurrentLinkAddr, nil,
		&resolvedCurrentSameDirection, &resolvedCurrentLaneCount))
		return false;
	if(resolvedCurrentLinkAddr.raw != car.currentLinkAddr.raw ||
	   resolvedCurrentSameDirection != car.currentSameDirection ||
	   resolvedCurrentLaneCount <= 0)
		return false;

	CarPathLinkAddress resolvedNextLinkAddr = { 0xFFFF };
	bool resolvedNextSameDirection = false;
	int resolvedNextLaneCount = 0;
	if(!getPreviewDirectedVehicleLink(car.current, car.target, &resolvedNextLinkAddr, nil,
		&resolvedNextSameDirection, &resolvedNextLaneCount))
		return false;
	if(resolvedNextLinkAddr.raw != car.nextLinkAddr.raw ||
	   resolvedNextSameDirection != car.nextSameDirection ||
	   resolvedNextLaneCount <= 0)
		return false;

	return true;
}

static void
refreshPreviewTrafficCarForLiveEdit(PreviewTrafficCar &car)
{
	if(!car.active || !previewTrafficCarTouchesDirtyArea(car))
		return;

	if(!isPreviewTrafficCarPathStateValid(car)){
		resetPreviewTrafficCar(car, getPreviewTrafficResetSeed(car, 53));
		return;
	}

	float distanceRatio = car.curveLength > 0.001f ? car.distanceOnCurve / car.curveLength : 0.0f;
	if(!updatePreviewTrafficCarCurve(car)){
		resetPreviewTrafficCar(car, getPreviewTrafficResetSeed(car, 53));
		return;
	}
	car.distanceOnCurve = clamp(distanceRatio * car.curveLength, 0.0f, car.curveLength);
}

static void
refreshPreviewTrafficCarsForLiveEdit(void)
{
	for(size_t i = 0; i < gPreviewTrafficCars.size(); i++)
		refreshPreviewTrafficCarForLiveEdit(gPreviewTrafficCars[i]);
}

static float
choosePreviewTrafficSpeed(const PreviewVehicleAssets &assets, const Node *current, uint32 &seed)
{
	float minSpeed = assets.heavy ? 2.4f : 3.2f;
	float maxSpeed = assets.heavy ? 4.2f : 5.6f;
	if(current){
		if(current->highway()){
			minSpeed += 1.1f;
			maxSpeed += 1.6f;
		}else if(current->notHighway()){
			minSpeed -= 0.4f;
			maxSpeed -= 0.6f;
		}
	}
	if(maxSpeed < minSpeed)
		maxSpeed = minSpeed;
	return (minSpeed + previewSeedFloat01(seed) * (maxSpeed - minSpeed)) *
		PREVIEW_TRAFFIC_SPEED_MULTIPLIER;
}

static float
getPreviewTrafficSegmentSpeedScale(const PreviewTrafficCar &car)
{
	Node *current = getNode(car.current);
	DiskCarPathLink *currentNavi = getPreviewTrafficNavi(car.currentLinkAddr);
	DiskCarPathLink *nextNavi = getPreviewTrafficNavi(car.nextLinkAddr);
	if(current == nil || currentNavi == nil || nextNavi == nil)
		return 1.0f;

	float scale = 1.0f;

	int currentTotalLanes = getNaviSameLanes(*currentNavi) + getNaviOppositeLanes(*currentNavi);
	int nextTotalLanes = getNaviSameLanes(*nextNavi) + getNaviOppositeLanes(*nextNavi);
	int laneCount = max(currentTotalLanes, nextTotalLanes);
	float roadWidth = current->width();
	if(current->highway())
		scale *= 1.12f;
	else if(current->notHighway())
		scale *= 0.92f;
	if(laneCount >= 4 || roadWidth >= 12.0f)
		scale *= 1.08f;
	else if(laneCount <= 2 || roadWidth <= 7.5f)
		scale *= 0.90f;

	rw::V3d currentDir = getPreviewTrafficTravelDirection(car.previous, car.current, *currentNavi);
	rw::V3d nextDir = getPreviewTrafficTravelDirection(car.current, car.target, *nextNavi);
	if(car.traverseReversed){
		rw::V3d tmp = currentDir;
		currentDir = nextDir;
		nextDir = tmp;
	}
	float turnDot = clamp(dot(currentDir, nextDir), -1.0f, 1.0f);
	if(turnDot < 0.35f)
		scale *= 0.58f;
	else if(turnDot < 0.60f)
		scale *= 0.72f;
	else if(turnDot < 0.82f)
		scale *= 0.84f;
	else if(turnDot > 0.97f)
		scale *= 1.04f;

	float curveLengthFactor = car.curveLength > 24.0f ? 1.04f : car.curveLength < 12.0f ? 0.92f : 1.0f;
	scale *= curveLengthFactor;

	if(car.heavy)
		scale *= turnDot < 0.82f ? 0.88f : 0.94f;

	return clamp(scale, 0.45f, 1.35f);
}

static bool
resetPreviewTrafficCar(PreviewTrafficCar &car, uint32 seed)
{
	destroyPreviewTrafficCar(car);
	if(!loadPreviewVehicleMetadata() || gPreviewVehicleDefs.empty())
		return false;

	car.seed = seed;
	car.active = true;
	car.previous = { 0xFFFF, 0xFFFF };
	car.current = { 0xFFFF, 0xFFFF };
	car.target = { 0xFFFF, 0xFFFF };
	car.currentLinkAddr = { 0xFFFF };
	car.nextLinkAddr = { 0xFFFF };
	car.currentSameDirection = false;
	car.nextSameDirection = false;
	car.currentLaneIndex = 0;
	car.currentLaneCount = 0;
	car.nextLaneIndex = 0;
	car.nextLaneCount = 0;
	car.traverseReversed = false;
	car.hasLastRenderedPos = false;
	car.lastRenderedPos = { 0.0f, 0.0f, 0.0f };
	car.lastMotionDir = { 0.0f, 0.0f, 0.0f };
	car.colorIndices[0] = 1;
	car.colorIndices[1] = 1;
	car.colorIndices[2] = 1;
	car.colorIndices[3] = 1;
	car.materialColorRoles.clear();
	car.assetIndex = -1;
	car.distanceOnCurve = 0.0f;
	car.curveLength = 0.01f;
	if(car.preferredSpawnDistance <= 0.0f){
		float preferredMin = PATH_DRAW_DIST*0.28f;
		float preferredMax = PATH_DRAW_DIST*0.72f;
		car.preferredSpawnDistance = preferredMin + previewSeedFloat01(car.seed) * (preferredMax - preferredMin);
	}

	bool foundPathState = false;
	for(int pathAttempts = 0; pathAttempts < 24; pathAttempts++){
		NodeAddress spawnNode = { 0xFFFF, 0xFFFF };
		NodeAddress outgoingTarget = { 0xFFFF, 0xFFFF };
		NodeAddress incomingSource = { 0xFFFF, 0xFFFF };
		CarPathLinkAddress currentLinkAddr = { 0xFFFF };
		CarPathLinkAddress nextLinkAddr = { 0xFFFF };
		int currentLaneIndex = 0;
		int currentLaneCount = 0;
		int nextLaneIndex = 0;
		int nextLaneCount = 0;
		bool currentSameDirection = false;
		bool nextSameDirection = false;

		if(!pickPreviewTrafficSpawnNode(car.seed, &spawnNode, car.preferredSpawnDistance, 25.0f))
			continue;
		if(!chooseNextPreviewTrafficLink(spawnNode, { 0xFFFF, 0xFFFF }, car.seed,
			&outgoingTarget, &nextLinkAddr, &nextLaneIndex, &nextLaneCount, &nextSameDirection))
			continue;
		if(!choosePreviewIncomingTrafficLink(spawnNode, outgoingTarget, car.seed,
			&incomingSource, &currentLinkAddr, &currentLaneIndex,
			nextLaneIndex, nextLaneCount, &currentLaneCount, &currentSameDirection))
			continue;

		car.previous = incomingSource;
		car.current = spawnNode;
		car.target = outgoingTarget;
		car.currentLinkAddr = currentLinkAddr;
		car.nextLinkAddr = nextLinkAddr;
		car.currentSameDirection = currentSameDirection;
		car.nextSameDirection = nextSameDirection;
		car.currentLaneIndex = currentLaneIndex;
		car.currentLaneCount = currentLaneCount;
		car.nextLaneIndex = nextLaneIndex;
		car.nextLaneCount = nextLaneCount;
		DiskCarPathLink *resolvedCurrentNavi = getPreviewTrafficNavi(car.currentLinkAddr);
		DiskCarPathLink *resolvedNextNavi = getPreviewTrafficNavi(car.nextLinkAddr);
		car.traverseReversed =
			resolvedCurrentNavi && resolvedNextNavi &&
			isPreviewTrafficSegmentTravelReversed(car.previous, car.current, *resolvedCurrentNavi) &&
			isPreviewTrafficSegmentTravelReversed(car.current, car.target, *resolvedNextNavi);
		foundPathState = true;
		break;
	}
	if(!foundPathState)
		return false;

	rw::V3d spawnPos = getNodePosition(*getNode(car.current));
	Node *spawnNode = getNode(car.current);
	DiskCarPathLink *spawnNavi = getPreviewTrafficNavi(car.nextLinkAddr);
	int chosenVehicleIndex = -1;
	for(int attempts = 0; attempts < 24; attempts++){
		int vehicleIndex = choosePreviewVehicleDefForTrafficContext(spawnPos, spawnNode, spawnNavi, car.seed);
		if(vehicleIndex < 0){
			vehicleIndex = (int)(previewSeedFloat01(car.seed) * gPreviewVehicleDefs.size());
			vehicleIndex = clamp(vehicleIndex, 0, (int)gPreviewVehicleDefs.size() - 1);
		}
		car.assetIndex = loadPreviewVehicleAssets(vehicleIndex);
		if(car.assetIndex >= 0){
			chosenVehicleIndex = vehicleIndex;
			break;
		}
	}
	if(car.assetIndex < 0 || chosenVehicleIndex < 0)
		return false;

	PreviewVehicleAssets &assets = gPreviewVehicleAssetCache[car.assetIndex];
	choosePreviewVehicleColorIndices(gPreviewVehicleDefs[chosenVehicleIndex], car.seed, car.colorIndices);
	car.heavy = assets.heavy;
	car.speed = choosePreviewTrafficSpeed(assets, getNode(car.current), car.seed);
	car.clump = assets.clump->clone();
	if(car.clump == nil)
		return false;
	car.materialColorRoles = assets.materialColorRoles;
	setupPreviewClump(car.clump);
	if(!updatePreviewTrafficCarCurve(car))
		return false;
	car.distanceOnCurve = previewSeedFloat01(car.seed) * car.curveLength;
	return true;
}

static bool
resetPreviewParkedCar(PreviewParkedCar &car, uint32 seed)
{
	destroyPreviewParkedCar(car);
	if(!loadPreviewVehicleMetadata() || gPreviewVehicleDefs.empty())
		return false;

	car.seed = seed;
	car.active = true;
	car.current = { 0xFFFF, 0xFFFF };
	car.target = { 0xFFFF, 0xFFFF };
	car.naviAddr = { 0xFFFF };
	car.sameDirection = false;
	car.sideSign = 1.0f;
	car.colorIndices[0] = 1;
	car.colorIndices[1] = 1;
	car.colorIndices[2] = 1;
	car.colorIndices[3] = 1;
	car.materialColorRoles.clear();
	car.assetIndex = -1;
	if(car.preferredSpawnDistance <= 0.0f){
		float preferredMin = PATH_DRAW_DIST*0.30f;
		float preferredMax = PATH_DRAW_DIST*0.75f;
		car.preferredSpawnDistance = preferredMin + previewSeedFloat01(car.seed) * (preferredMax - preferredMin);
	}

	PreviewParkedSpawnState spawn = {};
	if(!pickPreviewParkedSpawnState(car.seed, &spawn, car.preferredSpawnDistance, 5.0f))
		return false;

	car.current = spawn.current;
	car.target = spawn.target;
	car.naviAddr = spawn.naviAddr;
	car.sameDirection = spawn.sameDirection;
	car.sideSign = spawn.sideSign;
	car.pos = spawn.pos;
	car.forward = spawn.forward;

	Node *spawnNode = getNode(car.current);
	DiskCarPathLink *spawnNavi = getPreviewTrafficNavi(car.naviAddr);
	int chosenVehicleIndex = -1;
	for(int attempts = 0; attempts < 24; attempts++){
		int vehicleIndex = choosePreviewVehicleDefForTrafficContext(car.pos, spawnNode, spawnNavi, car.seed);
		if(vehicleIndex < 0){
			vehicleIndex = (int)(previewSeedFloat01(car.seed) * gPreviewVehicleDefs.size());
			vehicleIndex = clamp(vehicleIndex, 0, (int)gPreviewVehicleDefs.size() - 1);
		}
		car.assetIndex = loadPreviewVehicleAssets(vehicleIndex);
		if(car.assetIndex >= 0){
			chosenVehicleIndex = vehicleIndex;
			break;
		}
	}
	if(car.assetIndex < 0 || chosenVehicleIndex < 0)
		return false;

	PreviewVehicleAssets &assets = gPreviewVehicleAssetCache[car.assetIndex];
	choosePreviewVehicleColorIndices(gPreviewVehicleDefs[chosenVehicleIndex], car.seed, car.colorIndices);
	car.heavy = assets.heavy;
	car.clump = assets.clump->clone();
	if(car.clump == nil)
		return false;
	car.materialColorRoles = assets.materialColorRoles;
	setupPreviewClump(car.clump);
	return true;
}

static void
advancePreviewTrafficCarSegment(PreviewTrafficCar &car)
{
	if(car.traverseReversed){
		NodeAddress oldPrevious = car.previous;
		NodeAddress oldCurrent = car.current;
		CarPathLinkAddress oldCurrentLinkAddr = car.currentLinkAddr;
		bool oldCurrentSameDirection = car.currentSameDirection;
		int oldCurrentLaneIndex = car.currentLaneIndex;
		int oldCurrentLaneCount = car.currentLaneCount;

		car.target = oldCurrent;
		car.current = oldPrevious;
		car.nextLinkAddr = oldCurrentLinkAddr;
		car.nextSameDirection = oldCurrentSameDirection;
		car.nextLaneIndex = oldCurrentLaneIndex;
		car.nextLaneCount = oldCurrentLaneCount;
		car.previous = { 0xFFFF, 0xFFFF };
		car.currentLinkAddr = { 0xFFFF };
		car.currentSameDirection = false;
		car.currentLaneIndex = 0;
		car.currentLaneCount = 0;
		car.distanceOnCurve = 0.0f;

		if(!choosePreviewIncomingTrafficLink(car.current, car.target, car.seed,
			&car.previous, &car.currentLinkAddr, &car.currentLaneIndex,
			car.nextLaneIndex, car.nextLaneCount, &car.currentLaneCount, &car.currentSameDirection)){
			car.active = false;
			return;
		}

		DiskCarPathLink *resolvedCurrentNavi = getPreviewTrafficNavi(car.currentLinkAddr);
		DiskCarPathLink *resolvedNextNavi = getPreviewTrafficNavi(car.nextLinkAddr);
		car.traverseReversed =
			resolvedCurrentNavi && resolvedNextNavi &&
			isPreviewTrafficSegmentTravelReversed(car.previous, car.current, *resolvedCurrentNavi) &&
			isPreviewTrafficSegmentTravelReversed(car.current, car.target, *resolvedNextNavi);
		updatePreviewTrafficCarCurve(car);
		return;
	}

	car.previous = car.current;
	car.current = car.target;
	car.currentLinkAddr = car.nextLinkAddr;
	car.currentSameDirection = car.nextSameDirection;
	car.currentLaneIndex = car.nextLaneIndex;
	car.currentLaneCount = car.nextLaneCount;
	car.target = { 0xFFFF, 0xFFFF };
	car.distanceOnCurve = 0.0f;
	if(!chooseNextPreviewTrafficLinkFromCurrentLink(car.current, car.previous,
		car.currentLinkAddr, car.currentSameDirection, car.seed,
		&car.target, &car.nextLinkAddr, &car.nextLaneIndex, &car.nextLaneCount, &car.nextSameDirection,
		car.currentLaneIndex, car.currentLaneCount))
		car.active = false;
	else{
		DiskCarPathLink *resolvedCurrentNavi = getPreviewTrafficNavi(car.currentLinkAddr);
		DiskCarPathLink *resolvedNextNavi = getPreviewTrafficNavi(car.nextLinkAddr);
		car.traverseReversed =
			resolvedCurrentNavi && resolvedNextNavi &&
			isPreviewTrafficSegmentTravelReversed(car.previous, car.current, *resolvedCurrentNavi) &&
			isPreviewTrafficSegmentTravelReversed(car.current, car.target, *resolvedNextNavi);
		updatePreviewTrafficCarCurve(car);
	}
}

static void
updatePreviewParkedCar(PreviewParkedCar &car)
{
	if(!car.active){
		resetPreviewParkedCar(car, car.seed + 1);
		return;
	}
	if(TheCamera.distanceTo(car.pos) > PATH_DRAW_DIST*1.55f){
		resetPreviewParkedCar(car, car.seed + 17);
		return;
	}

	rw::V3d dir = car.forward;
	dir.z = 0.0f;
	float dirLen = length(dir);
	if(dirLen < 0.001f)
		dir = { 0.0f, 1.0f, 0.0f };
	else
		dir = scale(dir, 1.0f/dirLen);

	rw::V3d groundNormal = { 0.0f, 0.0f, 1.0f };
	rw::V3d right = cross(dir, groundNormal);
	float rightLen = length(right);
	if(rightLen < 0.001f)
		right = { 1.0f, 0.0f, 0.0f };
	else
		right = scale(right, 1.0f/rightLen);
	rw::V3d forward = cross(groundNormal, right);
	float forwardLen = length(forward);
	if(forwardLen < 0.001f)
		forward = dir;
	else
		forward = scale(forward, 1.0f/forwardLen);

	rw::Matrix world;
	world.right = right;
	world.up = forward;
	world.at = groundNormal;
	world.pos = car.pos;
	world.pos.z += PREVIEW_CAR_Z_OFFSET;
	car.clump->getFrame()->matrix = world;
	car.clump->getFrame()->updateObjects();
}

static void
updatePreviewTrafficCar(PreviewTrafficCar &car)
{
	if(!car.active){
		resetPreviewTrafficCar(car, getPreviewTrafficResetSeed(car, 1));
		return;
	}

	float approxT = getPreviewTrafficCurveTForDistance(car, car.distanceOnCurve);
	rw::V3d approxPos = quadraticBezierV3d(car.curveP0, car.curveP1, car.curveP2, approxT);
	if(TheCamera.distanceTo(approxPos) > PATH_DRAW_DIST*1.6f){
		car.active = false;
		resetPreviewTrafficCar(car, getPreviewTrafficResetSeed(car, 31));
		return;
	}

	float segmentSpeedScale = getPreviewTrafficSegmentSpeedScale(car);
	float remainingDistance = car.speed * segmentSpeedScale * gSaCarPathTrafficSpeedScale * timeStep;
	for(int steps = 0; steps < 8 && remainingDistance > 0.0f; steps++){
		float lightStopDistance = shouldPreviewTrafficCarStopForLight(car) ? getPreviewTrafficLightStopDistance(car) : car.curveLength;
		float spacingStopDistance = getPreviewTrafficSpacingStopDistance(car);
		float yieldStopDistance = shouldPreviewTrafficCarYieldAtJunction(car) ? getPreviewTrafficYieldStopDistance(car) : car.curveLength;
		float distanceLimit = min(car.curveLength, min(lightStopDistance, min(spacingStopDistance, yieldStopDistance)));
		float distanceLeftOnCurve = max(0.0f, distanceLimit - car.distanceOnCurve);
		if(distanceLeftOnCurve <= 0.001f){
			remainingDistance = 0.0f;
			break;
		}
		if(remainingDistance < distanceLeftOnCurve){
			car.distanceOnCurve += remainingDistance;
			remainingDistance = 0.0f;
			break;
		}
		remainingDistance -= distanceLeftOnCurve;
		advancePreviewTrafficCarSegment(car);
		if(!car.active){
			resetPreviewTrafficCar(car, getPreviewTrafficResetSeed(car, 17));
			return;
		}
	}

	float t = getPreviewTrafficCurveTForDistance(car, car.distanceOnCurve);
	rw::V3d pos = quadraticBezierV3d(car.curveP0, car.curveP1, car.curveP2, t);
	rw::V3d dir = quadraticBezierTangent(car.curveP0, car.curveP1, car.curveP2, t);
	dir.z = 0.0f;
	float dirLen = length(dir);
	if(dirLen < 0.001f)
		dir = { 0.0f, 1.0f, 0.0f };
	else
		dir = scale(dir, 1.0f/dirLen);

	rw::V3d groundNormal = { 0.0f, 0.0f, 1.0f };
	rw::V3d right = cross(dir, groundNormal);
	float rightLen = length(right);
	if(rightLen < 0.001f)
		right = { 1.0f, 0.0f, 0.0f };
	else
		right = scale(right, 1.0f/rightLen);
	rw::V3d forward = cross(groundNormal, right);
	float forwardLen = length(forward);
	if(forwardLen < 0.001f)
		forward = dir;
	else
		forward = scale(forward, 1.0f/forwardLen);

	rw::Matrix world;
	world.right = right;
	world.up = forward;
	world.at = groundNormal;
	world.pos = pos;
	world.pos.z += PREVIEW_CAR_Z_OFFSET;
	rw::V3d planarPos = world.pos;
	planarPos.z = 0.0f;
	if(car.hasLastRenderedPos){
		rw::V3d motion = sub(planarPos, car.lastRenderedPos);
		motion.z = 0.0f;
		float motionLen = length(motion);
		if(motionLen >= 0.001f)
			car.lastMotionDir = scale(motion, 1.0f/motionLen);
	}
	car.lastRenderedPos = planarPos;
	car.hasLastRenderedPos = true;
	car.clump->getFrame()->matrix = world;
	car.clump->getFrame()->updateObjects();
}

static void
renderPreviewTrafficCars(void)
{
	if(!gRenderSaCarPathTraffic || gSaCarPathTrafficCount <= 0){
		clearPreviewTrafficCars();
		return;
	}
	if(!loadPreviewVehicleMetadata() || gPreviewVehicleDefs.empty())
		return;

	if(gPreviewTrafficLastFreezeRoutes != gSaCarPathTrafficFreezeRoutes){
		clearPreviewTrafficCars();
		gPreviewTrafficLastFreezeRoutes = gSaCarPathTrafficFreezeRoutes;
	}

	int wantedCount = clamp(gSaCarPathTrafficCount, 0, 32);
	while((int)gPreviewTrafficCars.size() > wantedCount){
		destroyPreviewTrafficCar(gPreviewTrafficCars.back());
		gPreviewTrafficCars.pop_back();
	}
	while((int)gPreviewTrafficCars.size() < wantedCount){
		PreviewTrafficCar car = {};
		car.stableId = (uint32)gPreviewTrafficCars.size();
		car.seed = 0x2468ACE1u + (uint32)gPreviewTrafficCars.size()*0x01020305u;
		float preferredMin = PATH_DRAW_DIST*0.28f;
		float preferredMax = PATH_DRAW_DIST*0.72f;
		float slotT = wantedCount > 1 ? (float)gPreviewTrafficCars.size() / (float)(wantedCount - 1) : 0.5f;
		car.preferredSpawnDistance = preferredMin + slotT * (preferredMax - preferredMin);
		resetPreviewTrafficCar(car, car.seed);
		gPreviewTrafficCars.push_back(car);
	}

	uint32 latestChangeSeq = GetLatestChangeSeq();
	if(gPreviewTrafficLastSeenChangeSeq != latestChangeSeq){
		refreshPreviewTrafficCarsForLiveEdit();
		gPreviewTrafficLastSeenChangeSeq = latestChangeSeq;
	}

	rw::SetRenderState(rw::ZTESTENABLE, 1);
	rw::SetRenderState(rw::ZWRITEENABLE, 1);
	rw::SetRenderState(rw::FOGENABLE, 0);
	rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
	rw::RGBAf savedAmbient = pAmbient->color;
	rw::RGBAf savedDirect = pDirect->color;
	pAmbient->setColor(0.80f, 0.80f, 0.80f);
	pDirect->setColor(0.65f, 0.65f, 0.65f);

	for(size_t i = 0; i < gPreviewTrafficCars.size(); i++){
		updatePreviewTrafficCar(gPreviewTrafficCars[i]);
		if(gPreviewTrafficCars[i].active && gPreviewTrafficCars[i].clump){
			applyPreviewVehicleColorIndices(gPreviewTrafficCars[i].clump,
				gPreviewTrafficCars[i].materialColorRoles,
				gPreviewTrafficCars[i].colorIndices);
			gPreviewTrafficCars[i].clump->render();
		}
	}

	pAmbient->setColor(savedAmbient.red, savedAmbient.green, savedAmbient.blue);
	pDirect->setColor(savedDirect.red, savedDirect.green, savedDirect.blue);
	rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
}

static void
renderPreviewParkedCars(void)
{
	if(!gRenderSaCarPathParkedCars || gSaCarPathParkedCarCount <= 0){
		clearPreviewParkedCars();
		return;
	}
	if(!loadPreviewVehicleMetadata() || gPreviewVehicleDefs.empty())
		return;

	uint32 latestChangeSeq = GetLatestChangeSeq();
	if(gPreviewParkedLastSeenChangeSeq != latestChangeSeq){
		clearPreviewParkedCars();
		gPreviewParkedLastSeenChangeSeq = latestChangeSeq;
	}

	int wantedCount = clamp(gSaCarPathParkedCarCount, 0, 24);
	while((int)gPreviewParkedCars.size() > wantedCount){
		destroyPreviewParkedCar(gPreviewParkedCars.back());
		gPreviewParkedCars.pop_back();
	}
	while((int)gPreviewParkedCars.size() < wantedCount){
		PreviewParkedCar car = {};
		car.stableId = (uint32)gPreviewParkedCars.size();
		car.seed = 0x3579BDF1u + (uint32)gPreviewParkedCars.size()*0x01040811u;
		float preferredMin = PATH_DRAW_DIST*0.30f;
		float preferredMax = PATH_DRAW_DIST*0.75f;
		float slotT = wantedCount > 1 ? (float)gPreviewParkedCars.size() / (float)(wantedCount - 1) : 0.5f;
		car.preferredSpawnDistance = preferredMin + slotT * (preferredMax - preferredMin);
		resetPreviewParkedCar(car, car.seed);
		gPreviewParkedCars.push_back(car);
	}

	rw::SetRenderState(rw::ZTESTENABLE, 1);
	rw::SetRenderState(rw::ZWRITEENABLE, 1);
	rw::SetRenderState(rw::FOGENABLE, 0);
	rw::SetRenderState(rw::CULLMODE, rw::CULLBACK);
	rw::RGBAf savedAmbient = pAmbient->color;
	rw::RGBAf savedDirect = pDirect->color;
	pAmbient->setColor(0.80f, 0.80f, 0.80f);
	pDirect->setColor(0.65f, 0.65f, 0.65f);

	for(size_t i = 0; i < gPreviewParkedCars.size(); i++){
		updatePreviewParkedCar(gPreviewParkedCars[i]);
		if(gPreviewParkedCars[i].active && gPreviewParkedCars[i].clump){
			applyPreviewVehicleColorIndices(gPreviewParkedCars[i].clump,
				gPreviewParkedCars[i].materialColorRoles,
				gPreviewParkedCars[i].colorIndices);
			gPreviewParkedCars[i].clump->render();
		}
	}

	pAmbient->setColor(savedAmbient.red, savedAmbient.green, savedAmbient.blue);
	pDirect->setColor(savedDirect.red, savedDirect.green, savedDirect.blue);
	rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);
}

bool
DumpZoneSettings(const char *path)
{
	loadPreviewPopulationData();
	FILE *f = fopen(path, "w");
	if(f == nil)
		return false;
	if(gPreviewZoneSettingsApplied < 0)
		fprintf(f, "settings none (%s)\n", strcmp(gPreviewZoneSettingsSource, "not read") != 0 ?
			gPreviewZoneSettingsSource : gPreviewPopulationFailureReason);
	else
		fprintf(f, "settings %d (%s)\n", gPreviewZoneSettingsApplied, gPreviewZoneSettingsSource);
	// label popType raceMask noCops dealer gang0..gang9
	for(const PreviewZoneState &z : gPreviewZoneStates){
		fprintf(f, "%s %d %d %d %d", z.label, z.popType, z.raceMask, z.noCops ? 1 : 0, z.dealerStrength);
		for(int i = 0; i < 10; i++)
			fprintf(f, " %d", z.gangStrength[i]);
		fputc('\n', f);
	}
	fclose(f);
	return true;
}

void
RenderCarPaths(void)
{
	EnsureLoaded();
	if(!gLoadSucceeded)
		return;
	drawNodeSet(true);
	drawVehicleLanes();
	drawSelectedPreviewTrafficDebugOverlay();
	renderPreviewTrafficCars();
	renderPreviewParkedCars();
}

void
RenderPedPaths(void)
{
	EnsureLoaded();
	if(!gLoadSucceeded)
		return;
	drawNodeSet(false);
	renderPreviewWalkers();
}

void
RenderAreaGrid(void)
{
	EnsureLoaded();
	if(!gLoadSucceeded)
		return;

	static const rw::RGBA gridCol = { 80, 180, 255, 255 };
	static const rw::RGBA selectedAreaCol = { 255, 200, 50, 255 };
	static const float GRID_Z = 5.0f;

	int selectedAreaId = selectedNode ? selectedNode->ownerAreaId : -1;

	// draw vertical lines (constant X, varying Y)
	for(int gx = 0; gx <= 8; gx++){
		float x = -3000.0f + gx * AREA_SIZE;
		// only draw segments near the camera
		for(int gy = 0; gy < 8; gy++){
			float y0 = -3000.0f + gy * AREA_SIZE;
			float y1 = y0 + AREA_SIZE;
			rw::V3d mid = { x, (y0 + y1) * 0.5f, GRID_Z };
			if(TheCamera.distanceTo(mid) > PATH_DRAW_DIST * 1.5f)
				continue;
			// highlight edges of selected area
			bool highlight = false;
			if(selectedAreaId >= 0){
				int selGx = getAreaGridX(selectedAreaId);
				int selGy = getAreaGridY(selectedAreaId);
				if((gx == selGx || gx == selGx + 1) && gy == selGy)
					highlight = true;
			}
			rw::RGBA c = highlight ? selectedAreaCol : gridCol;
			rw::V3d a = { x, y0, GRID_Z };
			rw::V3d b = { x, y1, GRID_Z };
			RenderLine(a, b, c, c);
		}
	}
	// draw horizontal lines (constant Y, varying X)
	for(int gy = 0; gy <= 8; gy++){
		float y = -3000.0f + gy * AREA_SIZE;
		for(int gx = 0; gx < 8; gx++){
			float x0 = -3000.0f + gx * AREA_SIZE;
			float x1 = x0 + AREA_SIZE;
			rw::V3d mid = { (x0 + x1) * 0.5f, y, GRID_Z };
			if(TheCamera.distanceTo(mid) > PATH_DRAW_DIST * 1.5f)
				continue;
			bool highlight = false;
			if(selectedAreaId >= 0){
				int selGx = getAreaGridX(selectedAreaId);
				int selGy = getAreaGridY(selectedAreaId);
				if((gy == selGy || gy == selGy + 1) && gx == selGx)
					highlight = true;
			}
			rw::RGBA c = highlight ? selectedAreaCol : gridCol;
			rw::V3d a = { x0, y, GRID_Z };
			rw::V3d b = { x1, y, GRID_Z };
			RenderLine(a, b, c, c);
		}
	}
}

static void
ensureSelectedLinkIndex(void)
{
	if(selectedNode == nil){
		gSelectedLinkIndex = -1;
		return;
	}
	if(selectedNode->numLinks() <= 0){
		gSelectedLinkIndex = -1;
		return;
	}
	if(gSelectedLinkIndex < 0 || gSelectedLinkIndex >= selectedNode->numLinks())
		gSelectedLinkIndex = 0;
}

static void
selectLinkedNode(int slot)
{
	if(selectedNode == nil)
		return;
	AreaData *area = getArea(selectedNode->ownerAreaId);
	if(area == nil || slot < 0 || slot >= (int)area->nodeLinks.size())
		return;
	Node *other = getNode(area->nodeLinks[slot]);
	if(other){
		selectedNode = other;
		gSelectedLinkIndex = 0;
	}
}

static const char *behaviourTypeLabels[] = {
	N_("0 - Default"),
	N_("1 - Roadblock"),
	N_("2 - Parking"),
	N_("3 - Unknown"),
	N_("4 - Unknown"),
	N_("5 - Unknown"),
	N_("6 - Unknown"),
	N_("7 - Unknown"),
	N_("8 - Unknown"),
	N_("9 - Unknown"),
	N_("10 - Unknown"),
	N_("11 - Unknown"),
	N_("12 - Unknown"),
	N_("13 - Unknown"),
	N_("14 - Unknown"),
	N_("15 - Unknown"),
};

static const char *trafficLightStateLabels[] = {
	N_("0 - Disabled (no traffic light)"),
	N_("1 - North-South phase"),
	N_("2 - West-East phase"),
	N_("3 - Unused (undefined in vanilla)"),
};

} // namespace SAPaths

// Panel layout helpers, defined in maptools.cpp.
float MapToolsButtonWidth(int n);
float MapToolsWidthBeforeButton(const char *label);

namespace SAPaths {

// Checkboxes stacked in the right-hand column, after a name in the left one.
static float gFlagColumn;
static void
beginFlagColumn(const char *name)
{
	char id[64];
	UiFieldLabel(name, id, sizeof(id));
	gFlagColumn = ImGui::GetCursorPosX();
}
static void
nextFlagRow(void)
{
	ImGui::SetCursorPosX(gFlagColumn);
}

static void
drawNodeEditor(void)
{
	ensureSelectedLinkIndex();
	if(selectedNode == nil)
		return;

	AreaData *area = getArea(selectedNode->ownerAreaId);
	if(area == nil)
		return;

	bool isVehicle = isVehicleNode(selectedNode);
	ImVec4 nodeTypeColor = isVehicle ? ImVec4(1.0f, 0.3f, 0.3f, 1.0f) : ImVec4(1.0f, 0.3f, 1.0f, 1.0f);
	// The node in the viewport's colour for its kind, its stream area in
	// the tooltip; the file it came from in one quiet line.
	ImGui::TextColored(nodeTypeColor, isVehicle ? _("Vehicle Node  |  Area %d  Node %d") : _("Ped Node  |  Area %d  Node %d"),
		selectedNode->raw.areaId, selectedNode->raw.nodeId);
	ImGui::SetItemTooltip(_("Stream area: %d  (grid %d, %d)  |  bounds X [%.0f, %.0f]  Y [%.0f, %.0f]"),
		selectedNode->ownerAreaId,
		getAreaGridX(selectedNode->ownerAreaId), getAreaGridY(selectedNode->ownerAreaId),
		getAreaMinX(selectedNode->ownerAreaId), getAreaMaxX(selectedNode->ownerAreaId),
		getAreaMinY(selectedNode->ownerAreaId), getAreaMaxY(selectedNode->ownerAreaId));
	ImGui::TextDisabled(_("Source: %s"), area->sourcePath[0] ? area->sourcePath : _("(unknown)"));
	ImVec4 warning = UiSemanticColor(UI_COLOR_WARNING);
	if(area->dirty)
		ImGui::TextColored(warning, "%s", _("Area has unsaved edits"));
	ImGui::PushStyleColor(ImGuiCol_Text, warning);
	if(gBlockedCrossAreaNodeMove)
		ImGui::TextWrapped("%s", _("Blocked: nodes cannot cross SA streamed area boundaries yet."));
	if(gBlockedCrossAreaNaviMove)
		ImGui::TextWrapped("%s", _("Blocked: moving this car node would push attached navis into another streamed area."));
	ImGui::PopStyleColor();
	ImGui::Spacing();

	float pos[3] = { selectedNode->x(), selectedNode->y(), selectedNode->z() };
	if(UiDragFloat3(L("Position"), pos, 0.125f)){
		SetSelectedNodePosition({ pos[0], pos[1], pos[2] }, true);
	}
	ImGui::SetItemTooltip("%s", _("World position of this node.\nDrag to move, or use the translate gizmo (W key) in the viewport.\nQuantized to 0.125 units (1/8). Nodes cannot cross area boundaries."));

	float width = selectedNode->width();
	if(UiDragFloat(L("Path Width"), &width, 0.0625f, 0.0f, 16.0f)){
		selectedNode->setWidth(width);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip("%s", _("Width of the path at this node, in game units.\nAffects how far from the center vehicles/peds can deviate.\nQuantized to 0.0625 units (1/16)."));

	int spawn = selectedNode->spawnProbability();
	if(UiSliderInt(L("Spawn Probability"), &spawn, 0, 15)){
		selectedNode->setSpawnProbability(spawn);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip(_("Traffic/ped spawn weight at this node (0-15).\n"
		"SA uses: (rand & 0xF) > min(nodeA, nodeB) to skip spawning.\n"
		"0 = very rare (~6%% chance), 15 = guaranteed spawn.\n"
		"The minimum of both connected nodes is used."));

	int behaviour = selectedNode->behaviourType();
	const char *behaviourNames[IM_ARRAYSIZE(behaviourTypeLabels)];
	for(int i = 0; i < IM_ARRAYSIZE(behaviourTypeLabels); i++)
		behaviourNames[i] = _(behaviourTypeLabels[i]);
	if(UiCombo(L("Behaviour Type"), &behaviour, behaviourNames, IM_ARRAYSIZE(behaviourTypeLabels))){
		selectedNode->setBehaviourType(behaviour);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip("%s", _("Special behaviour assigned to this node.\n"
		"0 = Default (normal path node)\n"
		"1 = Roadblock (police can set up roadblocks here)\n"
		"2 = Parking (vehicles may park at this node)"));

	// The flags: one under another in the value column, after their name.
	beginFlagColumn(_("Flags"));
	bool onDeadEnd = selectedNode->onDeadEnd();
	if(UiCheckbox(L("Dead End"), &onDeadEnd)){
		selectedNode->setOnDeadEnd(onDeadEnd);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip("%s", _("This node is at a dead end.\nVehicles will turn around here rather than continuing."));
	nextFlagRow();
	bool switchedOff = selectedNode->isSwitchedOff();
	if(UiCheckbox(L("Switched Off"), &switchedOff)){
		selectedNode->setSwitchedOff(switchedOff);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip("%s", _("Soft-disables this node. Not a hard block:\n"
		"- Excluded from low-traffic node selection\n"
		"- AI cannot enter from a non-switched node (directional barrier)\n"
		"- Skipped as vehicle spawn point in some contexts\n"
		"Used by missions/scripts to close roads via SwitchRoadsOffInArea."));
	nextFlagRow();
	bool roadBlocks = selectedNode->roadBlocks();
	if(UiCheckbox(L("Road Block"), &roadBlocks)){
		selectedNode->setRoadBlocks(roadBlocks);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip("%s", _("Road block flag on this node.\nNote: actual roadblock placement in vanilla SA is driven by\ndata/paths/roadblox.dat, not this flag alone.\nExact vanilla effect of this bit is not fully confirmed."));
	nextFlagRow();
	bool water = selectedNode->waterNode();
	if(UiCheckbox(L("Water Node"), &water)){
		selectedNode->setWaterNode(water);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip("%s", _("This is a boat/water path node.\nOnly boats will use this node for navigation."));
	nextFlagRow();
	bool dontWander = selectedNode->dontWander();
	if(UiCheckbox(L("Dont Wander"), &dontWander)){
		selectedNode->setDontWander(dontWander);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip("%s", _("Peds will not wander to this node.\nPrevents idle pedestrians from walking here."));
	nextFlagRow();
	bool highway = selectedNode->highway();
	if(UiCheckbox(L("Highway"), &highway)){
		selectedNode->setHighway(highway);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip("%s", _("Marks this node as a highway node.\nPresent in vanilla path data but no confirmed gameplay\neffect found in the reversed SA source."));
	nextFlagRow();
	bool notHighway = selectedNode->notHighway();
	if(UiCheckbox(L("Not Highway"), &notHighway)){
		selectedNode->setNotHighway(notHighway);
		markAreaDirty(selectedNode->ownerAreaId);
	}
	ImGui::SetItemTooltip("%s", _("Marks this node as explicitly not a highway.\nPresent in vanilla path data but no confirmed gameplay\neffect found in the reversed SA source."));
	nextFlagRow();
	bool switchedOffOriginal = selectedNode->switchedOffOriginal();
	ImGui::BeginDisabled();
	UiCheckbox(L("Orig Switched Off"), &switchedOffOriginal);
	ImGui::EndDisabled();
	ImGui::SetItemTooltip("%s", _("Read-only. The original value of 'Switched Off' when the game loaded this area.\nSA copies this from the Switched Off flag at load time."));
}

// A navi node's settings: the fields, then its on/off options.
static void
drawNaviFields(DiskCarPathLink &navi, CarPathLinkAddress naviAddr)
{
	float naviPos[2] = { navi.x * NAVI_POS_SCALE, navi.y * NAVI_POS_SCALE };
	if(UiDragFloat2(L("Navi Pos"), naviPos, 0.125f)){
		navi.x = (int16)(naviPos[0] / NAVI_POS_SCALE);
		navi.y = (int16)(naviPos[1] / NAVI_POS_SCALE);
		Node *attached = getNode({ navi.attachedAreaId, navi.attachedNodeId });
		if(attached)
			alignNaviDirectionToAttachedNode(navi, *attached);
		markAreaDirty(naviAddr.areaId());
	}
	ImGui::SetItemTooltip("%s", _("2D position (X, Y) of this navi waypoint.\nUsually placed at the midpoint between two path nodes.\nQuantized to 0.125 units."));

	// The direction, with its button to point it at the node at the end of
	// the row.
	int naviDir[2] = { navi.dirX, navi.dirY };
	char id[128];
	ImGui::SetNextItemWidth(MapToolsWidthBeforeButton(L("Point Dir To Node")));
	UiFieldLabel(L("Navi Direction"), id, sizeof(id));
	if(ImGui::SliderInt2(id, naviDir, -100, 100)){
		navi.dirX = (int8)clamp(naviDir[0], -128, 127);
		navi.dirY = (int8)clamp(naviDir[1], -128, 127);
		markAreaDirty(naviAddr.areaId());
	}
	ImGui::SetItemTooltip("%s", _("Direction vector of traffic flow (X, Y).\nScaled to -100..100. Determines which way vehicles drive.\nUse 'Point Dir To Node' to auto-calculate from geometry."));
	ImGui::SameLine();
	if(ImGui::Button(L("Point Dir To Node"))){
		Node *attached = getNode({ navi.attachedAreaId, navi.attachedNodeId });
		if(attached){
			alignNaviDirectionToAttachedNode(navi, *attached);
			markAreaDirty(naviAddr.areaId());
		}
	}
	ImGui::SetItemTooltip("%s", _("Auto-compute direction vector pointing from this navi toward its attached node."));

	float naviWidth = getNaviWidth(navi);
	if(UiDragFloat(L("Navi Width"), &naviWidth, 0.0625f, 0.0f, 16.0f)){
		navi.pathWidth = (int8)clamp((int)(naviWidth / NAVI_WIDTH_SCALE + 0.5f), -128, 127);
		markAreaDirty(naviAddr.areaId());
	}
	ImGui::SetItemTooltip("%s", _("Total road width at this navi waypoint.\nAffects lane positioning and vehicle lateral offset."));

	int same = getNaviSameLanes(navi);
	if(UiSliderInt(L("Same Dir Lanes"), &same, 0, 7)){
		setNaviSameLanes(navi, same);
		markAreaDirty(naviAddr.areaId());
	}
	ImGui::SetItemTooltip("%s", _("Number of lanes going in the same direction as the navi direction.\nThese are the 'right side' lanes (following traffic flow)."));

	int opposite = getNaviOppositeLanes(navi);
	if(UiSliderInt(L("Opposite Dir Lanes"), &opposite, 0, 7)){
		setNaviOppositeLanes(navi, opposite);
		markAreaDirty(naviAddr.areaId());
	}
	ImGui::SetItemTooltip("%s", _("Number of lanes going opposite to the navi direction.\nThese are the 'left side' / oncoming traffic lanes.\nSet to 0 for one-way roads."));

	int tlState = getNaviTrafficLightState(navi);
	const char *tlNames[IM_ARRAYSIZE(trafficLightStateLabels)];
	for(int i = 0; i < IM_ARRAYSIZE(trafficLightStateLabels); i++)
		tlNames[i] = _(trafficLightStateLabels[i]);
	if(UiCombo(L("Traffic Light State"), &tlState, tlNames, IM_ARRAYSIZE(trafficLightStateLabels))){
		setNaviTrafficLightState(navi, tlState);
		markAreaDirty(naviAddr.areaId());
	}
	ImGui::SetItemTooltip("%s", _("Which traffic light phase controls this road segment.\n"
		"0 = Disabled (cars pass freely, no light)\n"
		"1 = North-South phase (uses LightForCars1)\n"
		"2 = West-East phase (uses LightForCars2)\n"
		"3 = Unused in vanilla SA (undefined behavior)"));

	bool tlDir = getNaviTrafficLightDir(navi);
	if(UiCheckbox(L("Traffic Light Direction"), &tlDir)){
		setNaviTrafficLightDir(navi, tlDir);
		markAreaDirty(naviAddr.areaId());
	}
	ImGui::SetItemTooltip("%s", _("Whether this navi's traffic flow matches the traffic light cycle.\nUsed to sync vehicle stopping with light phases."));
	bool bridge = getNaviBridgeLights(navi);
	if(UiCheckbox(L("Bridge Lights"), &bridge)){
		setNaviBridgeLights(navi, bridge);
		markAreaDirty(naviAddr.areaId());
	}
	ImGui::SetItemTooltip("%s", _("Bridge/train crossing signal flag.\nIn vanilla SA, train crossing objects set this flag via\nSetLinksBridgeLights when a train approaches.\nVehicles read it (ShouldCarStopForBridge) and stop\nif the flag transitions from unset to set on their next navi."));
}

static void
drawLinksEditor(void)
{
	if(selectedNode == nil)
		return;
	AreaData *area = getArea(selectedNode->ownerAreaId);
	if(area == nil || selectedNode->numLinks() <= 0)
		return;

	ensureSelectedLinkIndex();
	char title[128];
	snprintf(title, sizeof(title), _("Links (%d)"), selectedNode->numLinks());
	strncat(title, "###sa_links", sizeof(title) - strlen(title) - 1);
	bool linksOpen = UiSection(title, ImGuiTreeNodeFlags_DefaultOpen);
	ImGui::SetItemTooltip("%s", _("Outgoing connections from this node to other path nodes.\nEach link can have a navi node (lane waypoint) between the two endpoints.\nClick a row to inspect/edit that link's details below."));
	if(linksOpen && ImGui::BeginTable("SAPathLinks", 8, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg)){
		ImGui::TableSetupColumn("#");
		ImGui::TableSetupColumn(_("Target Node"));
		ImGui::TableSetupColumn(_("Length"));
		ImGui::TableSetupColumn(_("Road Cross"));
		ImGui::TableSetupColumn(_("Ped Light"));
		ImGui::TableSetupColumn(_("Navi Node"));
		ImGui::TableSetupColumn(_("Same Lanes"));
		ImGui::TableSetupColumn(_("Opp Lanes"));
		ImGui::TableHeadersRow();
		for(int li = 0; li < selectedNode->numLinks(); li++){
			int slot = selectedNode->raw.baseLinkId + li;
			if(slot < 0 || slot >= (int)area->nodeLinks.size())
				continue;
			NodeAddress target = area->nodeLinks[slot];
			CarPathLinkAddress naviAddr = slot < (int)area->naviLinks.size() ? area->naviLinks[slot] : CarPathLinkAddress{ 0xFFFF };
			DiskCarPathLink *navi = nil;
			AreaData *naviArea = nil;
			if(naviAddr.isValid()){
				naviArea = getArea(naviAddr.areaId());
				if(naviArea && naviAddr.nodeId() < naviArea->naviNodes.size())
					navi = &naviArea->naviNodes[naviAddr.nodeId()];
			}

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			char label[32];
			snprintf(label, sizeof(label), "%d", li);
			if(ImGui::Selectable(label, li == gSelectedLinkIndex, ImGuiSelectableFlags_SpanAllColumns))
				gSelectedLinkIndex = li;

			ImGui::TableSetColumnIndex(1);
			if(target.isValid()){
				char targetLabel[32];
				snprintf(targetLabel, sizeof(targetLabel), "%d:%d##sa_link_%d", target.areaId, target.nodeId, li);
				if(ImGui::SmallButton(targetLabel))
					selectLinkedNode(slot);
			}else{
				ImGui::TextDisabled("%s", _("none"));
			}
			ImGui::TableSetColumnIndex(2);
			ImGui::Text("%u", area->linkLengths[slot]);
			ImGui::TableSetColumnIndex(3);
			ImGui::TextUnformatted(getRoadCross(area->intersections[slot]) ? "Y" : "-");
			ImGui::TableSetColumnIndex(4);
			ImGui::TextUnformatted(getPedTrafficLight(area->intersections[slot]) ? "Y" : "-");
			ImGui::TableSetColumnIndex(5);
			if(navi)
				ImGui::Text("%d:%d", naviAddr.areaId(), naviAddr.nodeId());
			else
				ImGui::TextDisabled("-");
			ImGui::TableSetColumnIndex(6);
			if(navi) ImGui::Text("%d", getNaviSameLanes(*navi)); else ImGui::TextDisabled("-");
			ImGui::TableSetColumnIndex(7);
			if(navi) ImGui::Text("%d", getNaviOppositeLanes(*navi)); else ImGui::TextDisabled("-");
		}
		ImGui::EndTable();
	}

	if(gSelectedLinkIndex < 0 || gSelectedLinkIndex >= selectedNode->numLinks())
		return;

	int slot = selectedNode->raw.baseLinkId + gSelectedLinkIndex;
	if(slot < 0 || slot >= (int)area->nodeLinks.size())
		return;
	NodeAddress sourceAddr = selectedNode->address();
	NodeAddress targetAddr = area->nodeLinks[slot];
	uint16 reciprocalAreaId = 0xFFFF;
	int reciprocalSlot = -1;
	bool hasReciprocal = targetAddr.isValid() &&
		findReciprocalLinkSlot(sourceAddr, targetAddr, &reciprocalAreaId, &reciprocalSlot);

	snprintf(title, sizeof(title), _("Selected Link %d"), gSelectedLinkIndex);
	strncat(title, "###sa_selected_link", sizeof(title) - strlen(title) - 1);
	bool linkOpen = UiSection(title, ImGuiTreeNodeFlags_DefaultOpen);
	// Whether the edits reach the way back too: the section title's tooltip.
	if(hasReciprocal)
		ImGui::SetItemTooltip("%s", _("Reciprocal link found. Length and intersection flags are mirrored;\nnavi edits below apply only to this direction."));
	else if(targetAddr.isValid())
		ImGui::SetItemTooltip("%s", _("No reciprocal link found (one-way connection)."));
	if(!linkOpen)
		return;

	int length = area->linkLengths[slot];
	if(UiSliderInt(L("Link Length"), &length, 0, 255)){
		area->linkLengths[slot] = (uint8)length;
		markAreaDirty(selectedNode->ownerAreaId);
		if(hasReciprocal){
			AreaData *recArea = getArea(reciprocalAreaId);
			if(recArea && reciprocalSlot >= 0 && reciprocalSlot < (int)recArea->linkLengths.size()){
				recArea->linkLengths[reciprocalSlot] = (uint8)length;
				setAreaDirty(reciprocalAreaId, false);
			}
		}
	}
	ImGui::SetItemTooltip("%s", _("Precomputed distance between the two nodes (0-255).\nUsed by the AI pathfinder to pick shortest routes.\nAutomatically recomputed when you move nodes with the gizmo."));

	bool roadCross = getRoadCross(area->intersections[slot]);
	if(UiCheckbox(L("Crosses Road"), &roadCross)){
		setRoadCross(area->intersections[slot], roadCross);
		markAreaDirty(selectedNode->ownerAreaId);
		if(hasReciprocal){
			AreaData *recArea = getArea(reciprocalAreaId);
			if(recArea && reciprocalSlot >= 0 && reciprocalSlot < (int)recArea->intersections.size()){
				setRoadCross(recArea->intersections[reciprocalSlot], roadCross);
				setAreaDirty(reciprocalAreaId, false);
			}
		}
	}
	ImGui::SetItemTooltip("%s", _("This link crosses a road.\nPeds will look both ways before crossing here."));
	bool pedLight = getPedTrafficLight(area->intersections[slot]);
	if(UiCheckbox(L("Ped Traffic Light"), &pedLight)){
		setPedTrafficLight(area->intersections[slot], pedLight);
		markAreaDirty(selectedNode->ownerAreaId);
		if(hasReciprocal){
			AreaData *recArea = getArea(reciprocalAreaId);
			if(recArea && reciprocalSlot >= 0 && reciprocalSlot < (int)recArea->intersections.size()){
				setPedTrafficLight(recArea->intersections[reciprocalSlot], pedLight);
				setAreaDirty(reciprocalAreaId, false);
			}
		}
	}
	ImGui::SetItemTooltip("%s", _("Pedestrian traffic light present at this crossing.\nPeds will wait for the light before crossing."));

	if(isVehicleNode(selectedNode) && slot < (int)area->naviLinks.size()){
		CarPathLinkAddress naviAddr = area->naviLinks[slot];
		if(naviAddr.isValid()){
			AreaData *naviArea = getArea(naviAddr.areaId());
			if(naviArea && naviAddr.nodeId() < naviArea->naviNodes.size()){
				DiskCarPathLink &navi = naviArea->naviNodes[naviAddr.nodeId()];

				snprintf(title, sizeof(title), _("Navi Node  (%d:%d)"), naviAddr.areaId(), naviAddr.nodeId());
				strncat(title, "###sa_navi", sizeof(title) - strlen(title) - 1);
				bool naviOpen = UiSection(title, ImGuiTreeNodeFlags_DefaultOpen);
				ImGui::SetItemTooltip("%s", _("Navi nodes are lane waypoints placed between two path nodes.\n"
					"They define road width, lane count, and traffic direction\n"
					"for the road segment between this node and the target."));
				if(!naviOpen)
					return;
				drawNaviFields(navi, naviAddr);
				// The debug dump last, out of the way of the settings.
				ImGui::Spacing();
				if(ImGui::Button(L("Dump Preview Traffic Debug"), ImVec2(-FLT_MIN, 0.0f))){
					dumpPreviewTrafficLinkDebug(sourceAddr, targetAddr, slot, naviAddr);
					if(hasReciprocal){
						AreaData *recArea = getArea(reciprocalAreaId);
						if(recArea && reciprocalSlot >= 0 &&
						   reciprocalSlot < (int)recArea->naviLinks.size()){
							CarPathLinkAddress recNaviAddr = recArea->naviLinks[reciprocalSlot];
							NodeAddress reciprocalSource = targetAddr;
							NodeAddress reciprocalTarget = sourceAddr;
							if(recNaviAddr.isValid())
								dumpPreviewTrafficLinkDebug(reciprocalSource, reciprocalTarget, reciprocalSlot, recNaviAddr);
						}
					}
				}
				ImGui::SetItemTooltip("%s", _("Logs the selected link, its reciprocal direction when present, and any active or nearest preview cars.\nUse this on a problematic highway segment, then inspect the app log/terminal output."));
			}
		}
	}
}

int
GetDirtyAreaCount(void)
{
	int count = 0;
	for(int i = 0; i < NUM_PATH_AREAS; i++)
		if(gAreas[i].dirty)
			count++;
	return count;
}

bool
HasDirtyAreas(void)
{
	return GetDirtyAreaCount() > 0;
}

static bool
buildAreaLogicalPathForActiveSource(int areaId, char *dst, size_t size)
{
	switch(gActiveLoadSource){
	case ACTIVE_LOAD_SOURCE_LOOSE:
		return buildAreaLegacyLogicalPath(areaId, dst, size);
	case ACTIVE_LOAD_SOURCE_IMG:
		if(areaId >= 0 && areaId < NUM_PATH_AREAS && gAreas[areaId].logicalPath[0] != '\0'){
			int written = snprintf(dst, size, "%s", gAreas[areaId].logicalPath);
			return written >= 0 && (size_t)written < size;
		}
		return buildAreaPathsImgLogicalPath(areaId, dst, size);
	default:
		return buildAreaGta3ImgLogicalPath(areaId, dst, size);
	}
}

static bool
writeBufferToPath(const char *path, const std::vector<uint8> &data)
{
	if(path == nil || path[0] == '\0' || !EnsureParentDirectoriesForPath(path))
		return false;
	FILE *f = fopen(path, "wb");
	if(f == nil)
		return false;
	bool ok = data.empty() ? true : writeExact(f, &data[0], data.size());
	fclose(f);
	return ok;
}

bool
CollectDirtyAreaBackupFiles(std::vector<BackupFile> &files)
{
	EnsureLoaded();
	if(!gLoadSucceeded)
		return false;

	files.clear();
	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData &area = gAreas[areaId];
		if(!area.loaded || !area.dirty)
			continue;

		BackupFile file;
		if(!buildAreaLogicalPathForActiveSource(areaId, file.logicalPath, sizeof(file.logicalPath)))
			return false;
		strncpy(file.sourcePath, area.sourcePath, sizeof(file.sourcePath)-1);
		file.sourcePath[sizeof(file.sourcePath)-1] = '\0';
		buildAreaFileData(area, file.data);
		files.push_back(file);
	}
	return true;
}

bool
HasInfoToShow(void)
{
	EnsureLoaded();
	return isSA();
}

// Where the SA paths load from, and reloading them: rarely changed, so
// below the node's settings.
static void
drawSourceSettings(int dirtyAreas)
{
	const char *modeLabels[] = {
		_("Auto"),
		_("IMG (models/paths.img or models/gta3.img)"),
		_("Loose (data/Paths)")
	};
	int mode = (int)gLoadSourceMode;
	bool canChangeSource = dirtyAreas == 0;
	ImGui::BeginDisabled(!canChangeSource);
	if(UiCombo(L("SA Path Source"), &mode, modeLabels, IM_ARRAYSIZE(modeLabels))){
		gLoadSourceMode = (LoadSourceMode)mode;
		Reset();
		EnsureLoaded();
	}
	if(!canChangeSource)
		ImGui::SetItemTooltip("%s", _("Save or discard SA path edits before switching source."));
	if(ImGui::Button(L("Reload SA Paths"), ImVec2(-FLT_MIN, 0.0f))){
		Reset();
		EnsureLoaded();
	}
	if(!canChangeSource)
		ImGui::SetItemTooltip("%s", _("Save or discard SA path edits before switching source."));
	ImGui::EndDisabled();
	ImGui::TextDisabled(gUsedLenientImgRead ? _("Active: %s (lenient IMG read)") : _("Active: %s"),
	                    gActiveLoadSourceDetail[0] ? gActiveLoadSourceDetail : _(activeLoadSourceLabel(gActiveLoadSource)));
}

void
DrawInfoPanel(void)
{
	EnsureLoaded();

	int dirtyAreas = GetDirtyAreaCount();
	if(gLoadFailed){
		ImGui::TextColored(UiSemanticColor(UI_COLOR_ERROR), "%s", _("Failed to load streamed SA path areas"));
		if(gLastLoadFailureArea >= 0)
			ImGui::TextDisabled(_("First failure: area %d (%s)"), gLastLoadFailureArea,
			                    gLastLoadFailureReason[0] ? gLastLoadFailureReason : _("unknown"));
		if(gLastLoadFailurePath[0] != '\0')
			ImGui::TextDisabled(_("Path: %s"), gLastLoadFailurePath);
		ImGui::Spacing();
		drawSourceSettings(dirtyAreas);
		return;
	}

	// Unsaved areas only when there are some; where to save them in the
	// tooltip.
	if(dirtyAreas > 0){
		ImGui::TextColored(UiSemanticColor(UI_COLOR_WARNING), _("Changed areas: %d"), dirtyAreas);
		ImGui::SetItemTooltip("%s", _("Save them from Game > Nodes. The game's own files are never changed."));
	}

	// The guide, folded, above the fields it talks about.
	if(ImGui::TreeNode(L("How to Use"))){
		ImGui::TextWrapped(
			"%s", _("SA uses a streamed path network split into 64 areas (8x8 grid, 750 units each). "
			"The path system has three layers:"));
		ImGui::BulletText("%s", _("Nodes: intersections and waypoints on the road/sidewalk network"));
		ImGui::BulletText("%s", _("Links: connections between nodes (each node can have up to 15)"));
		ImGui::BulletText("%s", _("Navi nodes: lane waypoints on vehicle links that define road width,\n"
			"lane count, and traffic direction between two nodes"));
		ImGui::Spacing();
		ImGui::TextWrapped("%s", _("Controls:"));
		ImGui::BulletText("%s", _("Left-click a node in the viewport to select it"));
		ImGui::BulletText("%s", _("Press W to activate the translate gizmo, then drag to move"));
		ImGui::BulletText("%s", _("Vehicle nodes are shown as red boxes, ped nodes as magenta spheres"));
		ImGui::BulletText("%s", _("Link lines match node color (red/magenta), white when selected,\nyellow = road crossings, green = vehicle lanes"));
		ImGui::BulletText("%s", _("Hover over any field below for a description of what it does in-game"));
		ImGui::Spacing();
		ImGui::TextWrapped(
			"%s", _("Nodes cannot be moved across area boundaries. "
			"Edits are held in memory until you save them from the Nodes window."));
		ImGui::TreePop();
	}
	if(selectedNode == nil){
		ImGui::TextDisabled("%s", _("Select a streamed SA path node in the viewport to begin editing."));
	}else{
		drawNodeEditor();
		drawLinksEditor();
	}

	ImGui::Spacing();
	drawSourceSettings(dirtyAreas);
}


// ---- Editing for the open.mp Nodes tool ----
//
// open.mp NPCs read NODES<id>.DAT with NPC_PlayNode. A point id there is the
// node's index in its file, vehicle nodes first, so adding or deleting a node
// renumbers the nodes after it and every link and navi that points at them.

static bool
sameAddress(const NodeAddress &a, const NodeAddress &b)
{
	return a.areaId == b.areaId && a.nodeId == b.nodeId;
}

static void
afterStructureChange(NodeAddress select)
{
	hoveredNode = nil;
	selectedNode = select.isValid() ? getNode(select) : nil;
	gSelectedLinkIndex = -1;
	clearPreviewWalkers();
	clearPreviewTrafficCars();
	clearPreviewParkedCars();
	touchChangeSeq();
}

static void
reindexArea(AreaData &area, uint16 areaId)
{
	for(uint32 i = 0; i < area.nodes.size(); i++){
		area.nodes[i].index = i;
		area.nodes[i].ownerAreaId = areaId;
		area.nodes[i].raw.areaId = areaId;
		area.nodes[i].raw.nodeId = (uint16)i;
	}
	area.numNodes = (uint32)area.nodes.size();
}

// Shifts references to nodes of areaId with an id >= from by delta.
static void
remapNodeReferences(uint16 areaId, uint32 from, int delta)
{
	for(int ai = 0; ai < NUM_PATH_AREAS; ai++){
		AreaData &area = gAreas[ai];
		if(!area.loaded)
			continue;
		bool changed = false;
		for(uint32 slot = 0; slot < area.numAddresses && slot < area.nodeLinks.size(); slot++){
			NodeAddress &link = area.nodeLinks[slot];
			if(link.isValid() && link.areaId == areaId && link.nodeId >= from){
				link.nodeId = (uint16)(link.nodeId + delta);
				changed = true;
			}
		}
		for(uint32 i = 0; i < area.naviNodes.size(); i++){
			DiskCarPathLink &navi = area.naviNodes[i];
			if(navi.attachedAreaId == areaId && navi.attachedNodeId != 0xFFFF && navi.attachedNodeId >= from){
				navi.attachedNodeId = (uint16)(navi.attachedNodeId + delta);
				changed = true;
			}
		}
		if(changed)
			markAreaEdited(area);
	}
}

static int
findLinkSlot(const Node &from, const NodeAddress &to)
{
	AreaData *area = getArea(from.ownerAreaId);
	if(area == nil)
		return -1;
	for(int li = 0; li < from.numLinks(); li++){
		int slot = from.raw.baseLinkId + li;
		if(slot >= 0 && slot < (int)area->numAddresses && sameAddress(area->nodeLinks[slot], to))
			return slot;
	}
	return -1;
}

static void
removeLinkSlot(AreaData &area, Node &node, int slot)
{
	area.nodeLinks.erase(area.nodeLinks.begin() + slot);
	area.linkLengths.erase(area.linkLengths.begin() + slot);
	area.intersections.erase(area.intersections.begin() + slot);
	if(slot < (int)area.naviLinks.size())
		area.naviLinks.erase(area.naviLinks.begin() + slot);
	area.numAddresses--;
	for(uint32 i = 0; i < area.nodes.size(); i++)
		if(&area.nodes[i] != &node && area.nodes[i].raw.baseLinkId > slot)
			area.nodes[i].raw.baseLinkId--;
	node.setNumLinks(node.numLinks() - 1);
	if(area.numAddresses == 0){
		// An area without links stores no link sections at all.
		area.nodeLinks.clear();
		area.linkLengths.clear();
		area.intersections.clear();
		area.naviLinks.clear();
		for(uint32 i = 0; i < area.nodes.size(); i++)
			area.nodes[i].raw.baseLinkId = 0;
	}
	markAreaEdited(area);
}

static bool
insertLinkSlot(AreaData &area, Node &node, const NodeAddress &target, uint8 length)
{
	if(node.numLinks() >= 15 || area.numAddresses >= 32000)
		return false;
	if(area.numAddresses == 0){
		// The game keeps 192 spare link slots after the used ones.
		NodeAddress none = { 0xFFFF, 0xFFFF };
		area.nodeLinks.assign(NUM_DYNAMIC_LINK_SLOTS, none);
		area.linkLengths.assign(NUM_DYNAMIC_LINK_SLOTS, 0);
		area.intersections.assign(NUM_DYNAMIC_LINK_SLOTS, 0);
		area.naviLinks.clear();
	}
	int slot = node.numLinks() == 0 ? (int)area.numAddresses : node.raw.baseLinkId + node.numLinks();
	for(uint32 i = 0; i < area.nodes.size(); i++)
		if(&area.nodes[i] != &node && area.nodes[i].raw.baseLinkId >= slot)
			area.nodes[i].raw.baseLinkId++;
	area.nodeLinks.insert(area.nodeLinks.begin() + slot, target);
	area.linkLengths.insert(area.linkLengths.begin() + slot, length);
	area.intersections.insert(area.intersections.begin() + slot, (uint8)0);
	CarPathLinkAddress noNavi = { 0xFFFF };
	area.naviLinks.insert(area.naviLinks.begin() + min(slot, (int)area.naviLinks.size()), noNavi);
	area.numAddresses++;
	if(node.numLinks() == 0)
		node.raw.baseLinkId = (int16)slot;
	node.setNumLinks(node.numLinks() + 1);
	markAreaEdited(area);
	return true;
}

bool
IsVehicleNode(const Node *node)
{
	return isVehicleNode(node);
}

bool
GetNodeInfo(const Node *node, int *areaId, int *pointId, bool *vehicle, rw::V3d *pos)
{
	if(node == nil)
		return false;
	if(areaId) *areaId = node->ownerAreaId;
	if(pointId) *pointId = (int)node->index;
	if(vehicle) *vehicle = isVehicleNode(node);
	if(pos) *pos = getNodePosition(*node);
	return true;
}

int
GetNodeLinks(const Node *node, Node **targets, int maxTargets)
{
	if(node == nil)
		return 0;
	AreaData *area = getArea(node->ownerAreaId);
	if(area == nil)
		return 0;
	int n = 0;
	for(int li = 0; li < node->numLinks() && n < maxTargets; li++){
		int slot = node->raw.baseLinkId + li;
		if(slot < 0 || slot >= (int)area->nodeLinks.size())
			continue;
		Node *other = getNode(area->nodeLinks[slot]);
		if(other)
			targets[n++] = other;
	}
	return n;
}

Node*
FindNode(int areaId, int pointId)
{
	EnsureLoaded();
	if(areaId < 0 || areaId >= NUM_PATH_AREAS || pointId < 0 || pointId > 0xFFFF)
		return nil;
	return getNode({ (uint16)areaId, (uint16)pointId });
}

void
GetAreaCounts(int areaId, int *vehicleNodes, int *pedNodes, int *links)
{
	AreaData *area = getArea((uint16)areaId);
	bool ok = area && area->loaded;
	if(vehicleNodes) *vehicleNodes = ok ? (int)area->numVehicleNodes : 0;
	if(pedNodes) *pedNodes = ok ? (int)area->numPedNodes : 0;
	if(links) *links = ok ? (int)area->numAddresses : 0;
}

bool
IsAreaDirty(int areaId)
{
	AreaData *area = getArea((uint16)areaId);
	return area && area->dirty;
}

bool
NodesLoaded(void)
{
	EnsureLoaded();
	return gLoadSucceeded;
}

bool
AreNodesLinked(const Node *a, const Node *b)
{
	if(a == nil || b == nil)
		return false;
	return findLinkSlot(*a, b->address()) >= 0 || findLinkSlot(*b, a->address()) >= 0;
}

bool
LinkNodes(Node *a, Node *b, const char **reason)
{
	const char *dummy;
	if(reason == nil) reason = &dummy;
	*reason = nil;
	if(a == nil || b == nil || a == b){
		*reason = N_("pick two different nodes");
		return false;
	}
	if(isVehicleNode(a) != isVehicleNode(b)){
		*reason = N_("vehicle nodes link only to vehicle nodes, ped nodes to ped nodes");
		return false;
	}
	NodeAddress addrA = a->address();
	NodeAddress addrB = b->address();
	bool needAB = findLinkSlot(*a, addrB) < 0;
	bool needBA = findLinkSlot(*b, addrA) < 0;
	if(!needAB && !needBA){
		*reason = N_("already linked");
		return false;
	}
	if((needAB && a->numLinks() >= 15) || (needBA && b->numLinks() >= 15)){
		*reason = N_("a node can have at most 15 links");
		return false;
	}
	uint8 length = computeLinkLength(*a, *b);
	// Nodes live in vectors that don't change size here, so the pointers stay valid.
	if(needAB && !insertLinkSlot(gAreas[a->ownerAreaId], *a, addrB, length)){
		*reason = N_("the area has no room for more links");
		return false;
	}
	if(needBA && !insertLinkSlot(gAreas[b->ownerAreaId], *b, addrA, length)){
		*reason = N_("the area has no room for more links");
		return false;
	}
	afterStructureChange(selectedNode ? selectedNode->address() : NodeAddress{ 0xFFFF, 0xFFFF });
	return true;
}

bool
UnlinkNodes(Node *a, Node *b)
{
	if(a == nil || b == nil)
		return false;
	bool removed = false;
	int slot = findLinkSlot(*a, b->address());
	if(slot >= 0){
		removeLinkSlot(gAreas[a->ownerAreaId], *a, slot);
		removed = true;
	}
	slot = findLinkSlot(*b, a->address());
	if(slot >= 0){
		removeLinkSlot(gAreas[b->ownerAreaId], *b, slot);
		removed = true;
	}
	if(removed)
		afterStructureChange(selectedNode ? selectedNode->address() : NodeAddress{ 0xFFFF, 0xFFFF });
	return removed;
}

Node*
AddNode(const rw::V3d &pos, bool vehicle, Node *linkTo, const char **reason)
{
	const char *dummy;
	if(reason == nil) reason = &dummy;
	*reason = nil;
	EnsureLoaded();
	if(!gLoadSucceeded){
		*reason = N_("the node files aren't loaded");
		return nil;
	}
	if(pos.x < -3000.0f || pos.x >= 3000.0f || pos.y < -3000.0f || pos.y >= 3000.0f ||
	   pos.z < -4096.0f || pos.z >= 4096.0f){
		*reason = N_("nodes must be inside the map (-3000 to 3000)");
		return nil;
	}
	uint16 areaId = (uint16)findAreaIdForPosition(pos.x, pos.y);
	AreaData &area = gAreas[areaId];
	if(area.nodes.size() >= 0xFFFE){
		*reason = N_("the area is full");
		return nil;
	}

	// New nodes copy the flags of a node of the same kind.
	const Node *templ = nil;
	if(linkTo && isVehicleNode(linkTo) == vehicle)
		templ = linkTo;
	else if(selectedNode && isVehicleNode(selectedNode) == vehicle)
		templ = selectedNode;
	NodeAddress linkAddr = linkTo ? linkTo->address() : NodeAddress{ 0xFFFF, 0xFFFF };
	NodeAddress selAddr = selectedNode ? selectedNode->address() : NodeAddress{ 0xFFFF, 0xFFFF };

	Node node = {};
	if(templ){
		node.raw = templ->raw;
		node.setNumLinks(0);
	}else{
		node.raw.floodFill = 1;
		node.setSpawnProbability(15);
	}
	node.raw.next = 0;
	node.raw.prev = 0;
	node.raw.totalDistFromOrigin = 0x7FFE;
	node.raw.baseLinkId = (int16)area.numAddresses;
	node.setPosition(pos.x, pos.y, pos.z);

	uint32 insertAt = vehicle ? area.numVehicleNodes : area.numNodes;
	remapNodeReferences(areaId, insertAt, 1);
	if(linkAddr.isValid() && linkAddr.areaId == areaId && linkAddr.nodeId >= insertAt)
		linkAddr.nodeId++;
	if(selAddr.isValid() && selAddr.areaId == areaId && selAddr.nodeId >= insertAt)
		selAddr.nodeId++;
	area.nodes.insert(area.nodes.begin() + insertAt, node);
	if(vehicle)
		area.numVehicleNodes++;
	else
		area.numPedNodes++;
	reindexArea(area, areaId);
	markAreaEdited(area);

	NodeAddress newAddr = { areaId, (uint16)insertAt };
	if(linkAddr.isValid()){
		Node *a = getNode(newAddr);
		Node *b = getNode(linkAddr);
		const char *linkReason = nil;
		if(a && b && isVehicleNode(a) == isVehicleNode(b) && !LinkNodes(a, b, &linkReason))
			*reason = linkReason;
	}
	afterStructureChange(newAddr);
	return selectedNode;
}

bool
DeleteNode(Node *node)
{
	if(node == nil)
		return false;
	NodeAddress dead = node->address();
	uint16 areaId = dead.areaId;
	bool vehicle = isVehicleNode(node);
	NodeAddress selAddr = selectedNode && selectedNode != node ? selectedNode->address() : NodeAddress{ 0xFFFF, 0xFFFF };

	// Links to the node, then its own links. Remember the navis they used.
	std::vector<uint16> droppedNavis;
	for(int ai = 0; ai < NUM_PATH_AREAS; ai++){
		AreaData &area = gAreas[ai];
		if(!area.loaded)
			continue;
		for(uint32 i = 0; i < area.nodes.size(); i++){
			Node &n = area.nodes[i];
			bool own = sameAddress(n.address(), dead);
			for(int li = n.numLinks() - 1; li >= 0; li--){
				int slot = n.raw.baseLinkId + li;
				if(slot < 0 || slot >= (int)area.numAddresses)
					continue;
				if(!own && !sameAddress(area.nodeLinks[slot], dead))
					continue;
				if(slot < (int)area.naviLinks.size() && area.naviLinks[slot].isValid())
					droppedNavis.push_back(area.naviLinks[slot].raw);
				removeLinkSlot(area, n, slot);
			}
		}
	}

	// Navis attached to the node, or no longer used by any link, go too.
	for(int ai = 0; ai < NUM_PATH_AREAS; ai++){
		AreaData &area = gAreas[ai];
		if(!area.loaded || area.naviNodes.empty())
			continue;
		std::vector<int> newIndex(area.naviNodes.size(), -1);
		std::vector<DiskCarPathLink> kept;
		for(uint32 i = 0; i < area.naviNodes.size(); i++){
			const DiskCarPathLink &navi = area.naviNodes[i];
			bool remove = navi.attachedAreaId == dead.areaId && navi.attachedNodeId == dead.nodeId;
			uint16 raw = (uint16)((ai << 10) | (i & 0x3FF));
			if(!remove && std::find(droppedNavis.begin(), droppedNavis.end(), raw) != droppedNavis.end()){
				remove = true;
				for(int bi = 0; bi < NUM_PATH_AREAS && remove; bi++)
					for(uint32 s = 0; s < gAreas[bi].naviLinks.size() && s < gAreas[bi].numAddresses; s++)
						if(gAreas[bi].naviLinks[s].raw == raw){
							remove = false;
							break;
						}
			}
			if(!remove){
				newIndex[i] = (int)kept.size();
				kept.push_back(navi);
			}
		}
		if(kept.size() == area.naviNodes.size())
			continue;
		for(int bi = 0; bi < NUM_PATH_AREAS; bi++){
			AreaData &other = gAreas[bi];
			for(uint32 s = 0; s < other.naviLinks.size(); s++){
				CarPathLinkAddress &addr = other.naviLinks[s];
				if(!addr.isValid() || addr.areaId() != ai)
					continue;
				int ni = addr.nodeId() < newIndex.size() ? newIndex[addr.nodeId()] : -1;
				addr.raw = ni < 0 ? 0xFFFF : (uint16)((ai << 10) | (ni & 0x3FF));
				markAreaEdited(other);
			}
		}
		area.naviNodes = kept;
		area.numCarPathLinks = (uint32)kept.size();
		markAreaEdited(area);
	}

	AreaData &area = gAreas[areaId];
	area.nodes.erase(area.nodes.begin() + dead.nodeId);
	if(vehicle)
		area.numVehicleNodes--;
	else
		area.numPedNodes--;
	reindexArea(area, areaId);
	remapNodeReferences(areaId, dead.nodeId + 1, -1);
	markAreaEdited(area);
	if(selAddr.isValid() && selAddr.areaId == areaId && selAddr.nodeId > dead.nodeId)
		selAddr.nodeId--;
	afterStructureChange(selAddr);
	return true;
}

// Absolute, with forward slashes. Missing trailing folders are kept as typed.
static std::string
resolveFolderPath(const char *path)
{
	std::string p = path ? path : "";
	for(size_t i = 0; i < p.size(); i++)
		if(p[i] == '\\')
			p[i] = '/';
	while(p.size() > 1 && p.back() == '/')
		p.pop_back();
	std::string rest;
	for(;;){
		char resolved[4096];
#ifdef _WIN32
		struct stat st;
		bool ok = _fullpath(resolved, p.c_str(), sizeof(resolved)) != nil &&
			stat(resolved, &st) == 0;
#else
		bool ok = realpath(p.c_str(), resolved) != nil;
#endif
		if(ok){
			std::string out = resolved;
			for(size_t i = 0; i < out.size(); i++)
				if(out[i] == '\\')
					out[i] = '/';
			return out + rest;
		}
		size_t cut = p.find_last_of('/');
		if(cut == std::string::npos || cut == 0)
			return std::string(path ? path : "");
		rest = p.substr(cut) + rest;
		p = p.substr(0, cut);
	}
}

static bool
pathIsInside(const std::string &path, const std::string &dir)
{
	if(dir.empty() || path.size() < dir.size())
		return false;
	for(size_t i = 0; i < dir.size(); i++)
		if(tolower((unsigned char)path[i]) != tolower((unsigned char)dir[i]))
			return false;
	return path.size() == dir.size() || path[dir.size()] == '/';
}

bool
IsGameNodesFolder(const char *dir)
{
	std::string target = resolveFolderPath(dir);
	char root[1024];
	if(GetGameRootDirectory(root, sizeof(root))){
		std::string gameRoot = resolveFolderPath(root);
		if(target.size() == gameRoot.size() && pathIsInside(target, gameRoot))
			return true;
		if(pathIsInside(target, gameRoot + "/data") || pathIsInside(target, gameRoot + "/models") ||
		   pathIsInside(target, gameRoot + "/modloader"))
			return true;
	}
	// Nor a folder the game's own node files were read from.
	std::string ownFolder = gFolderSourceDir[0] ? resolveFolderPath(gFolderSourceDir) : std::string();
	for(int i = 0; i < NUM_PATH_AREAS; i++){
		if(!gAreas[i].loaded || gAreas[i].sourcePath[0] == '\0')
			continue;
		std::string src = resolveFolderPath(gAreas[i].sourcePath);
		size_t cut = src.find_last_of('/');
		if(cut == std::string::npos)
			continue;
		std::string srcDir = src.substr(0, cut);
		if(!ownFolder.empty() && srcDir.size() == ownFolder.size() && pathIsInside(srcDir, ownFolder))
			continue;
		if(target.size() == srcDir.size() && pathIsInside(target, srcDir))
			return true;
	}
	return false;
}

bool
SaveAreasToFolder(const char *dir, int *saved, char *err, size_t errSize)
{
	if(saved) *saved = 0;
	if(err && errSize) err[0] = '\0';
	EnsureLoaded();
	if(!gLoadSucceeded){
		if(err) snprintf(err, errSize, _("the node files aren't loaded"));
		return false;
	}
	if(dir == nil || dir[0] == '\0'){
		if(err) snprintf(err, errSize, _("pick a folder first"));
		return false;
	}
	if(IsGameNodesFolder(dir)){
		if(err) snprintf(err, errSize, _("that is the game's own data; pick a server's scriptfiles/NPCs/nodes"));
		return false;
	}
	std::string base = resolveFolderPath(dir);
	int count = 0;
	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		AreaData &area = gAreas[areaId];
		if(!area.loaded)
			continue;
		char name[32];
		snprintf(name, sizeof(name), "/NODES%d.DAT", areaId);
		std::string path = base + name;
		std::vector<uint8> data;
		buildAreaFileData(area, data);
		if(!writeBufferToPath(path.c_str(), data)){
			log("SAPaths: couldn't write %s\n", path.c_str());
			if(err) snprintf(err, errSize, _("couldn't write %s"), path.c_str());
			return false;
		}
		count++;
	}
	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		if(gAreas[areaId].dirty)
			gAreaCustom[areaId] = true;
		gAreas[areaId].dirty = false;
	}
	if(saved) *saved = count;
	log("SAPaths: saved %d node files to %s\n", count, base.c_str());
	return true;
}

bool
LoadAreasFromFolder(const char *dir, int *loaded, char *err, size_t errSize)
{
	gUndoBaselineValid = false;
	if(loaded) *loaded = 0;
	if(err && errSize) err[0] = '\0';
	EnsureLoaded();
	if(!gLoadSucceeded){
		if(err) snprintf(err, errSize, _("the game's node files aren't loaded"));
		return false;
	}
	std::string base = resolveFolderPath(dir);
	AreaData parsed[NUM_PATH_AREAS];
	bool found[NUM_PATH_AREAS] = {};
	int count = 0;
	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		static const char *names[] = { "/NODES%d.DAT", "/nodes%d.dat", "/Nodes%d.dat" };
		for(int ni = 0; ni < 3 && !found[areaId]; ni++){
			char name[32];
			snprintf(name, sizeof(name), names[ni], areaId);
			std::string path = base + name;
			FILE *f = fopen(path.c_str(), "rb");
			if(f == nil)
				continue;
			std::vector<uint8> data;
			uint8 buf[65536];
			size_t n;
			while((n = fread(buf, 1, sizeof(buf), f)) > 0)
				data.insert(data.end(), buf, buf + n);
			fclose(f);
			char reason[64];
			if(!parseAreaData(areaId, data, path.c_str(), nil, &parsed[areaId], nil, reason, sizeof(reason))){
				if(err) snprintf(err, errSize, "%s: %s", path.c_str(), reason);
				return false;
			}
			found[areaId] = true;
			count++;
		}
	}
	if(count == 0){
		if(err) snprintf(err, errSize, _("no NODES*.DAT files in %s"), base.c_str());
		return false;
	}
	// Areas missing from the folder get the game's data back, not an edit or
	// another folder's. The session's go on as ours, so the others get them too.
	bool fromSession[NUM_PATH_AREAS];
	memcpy(fromSession, gAreaFromSession, sizeof(fromSession));
	ReloadGameNodes();
	if(!gLoadSucceeded){
		if(err) snprintf(err, errSize, _("the game's node files aren't loaded"));
		return false;
	}
	for(int areaId = 0; areaId < NUM_PATH_AREAS; areaId++){
		gAreaCustom[areaId] = fromSession[areaId];
		if(!found[areaId])
			continue;
		std::vector<uint8> game, folder;
		if(gAreas[areaId].loaded)
			buildAreaFileData(gAreas[areaId], game);
		buildAreaFileData(parsed[areaId], folder);
		if(game != folder)
			gAreaCustom[areaId] = true;
		gAreas[areaId] = std::move(parsed[areaId]);
		gAreas[areaId].dirty = false;
	}
	snprintf(gFolderSourceDir, sizeof(gFolderSourceDir), "%s", base.c_str());
	afterStructureChange(NodeAddress{ 0xFFFF, 0xFFFF });
	if(loaded) *loaded = count;
	log("SAPaths: loaded %d node files from %s\n", count, base.c_str());
	return true;
}

const char*
GetFolderSource(void)
{
	return gFolderSourceDir[0] ? gFolderSourceDir : nil;
}

void
ReloadGameNodes(void)
{
	Reset();
	UndoForgetKind(UNDO_NODES);	// steps of the nodes that were here
	EnsureLoaded();
}

template <typename T> static bool
sameVector(const std::vector<T> &a, const std::vector<T> &b)
{
	return a.size() == b.size() && (a.empty() || memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0);
}

// The saved-or-not flag is left out: saving is not an edit.
static bool
sameArea(const AreaData &a, const AreaData &b)
{
	return a.loaded == b.loaded && a.numNodes == b.numNodes && a.numVehicleNodes == b.numVehicleNodes &&
		a.numPedNodes == b.numPedNodes && a.numCarPathLinks == b.numCarPathLinks &&
		a.numAddresses == b.numAddresses && sameVector(a.nodes, b.nodes) &&
		sameVector(a.naviNodes, b.naviNodes) && sameVector(a.nodeLinks, b.nodeLinks) &&
		sameVector(a.naviLinks, b.naviLinks) && sameVector(a.linkLengths, b.linkLengths) &&
		sameVector(a.intersections, b.intersections);
}

void
UpdateNodesUndo(void)
{
	// Wait for a drag or a field edit to finish, so it is one step.
	if(ImGui::IsAnyItemActive() || gGizmoUsing)
		return;
	if(!gUndoBaselineValid){
		for(int i = 0; i < NUM_PATH_AREAS; i++)
			gUndoBaseline[i] = gAreas[i];
		gUndoBaselineValid = true;
		gNodesRecordedSerial = gNodesEditSerial;
		return;
	}
	if(gNodesEditSerial == gNodesRecordedSerial)
		return;
	gNodesRecordedSerial = gNodesEditSerial;
	std::vector<int> areas;
	std::vector<std::shared_ptr<void>> before, after;
	for(int i = 0; i < NUM_PATH_AREAS; i++){
		if(sameArea(gAreas[i], gUndoBaseline[i]))
			continue;
		areas.push_back(i);
		before.push_back(std::make_shared<AreaData>(gUndoBaseline[i]));
		after.push_back(std::make_shared<AreaData>(gAreas[i]));
		gUndoBaseline[i] = gAreas[i];
	}
	if(!areas.empty())
		UndoRecordNodes(areas, before, after);
}

uint64
NodesFingerprint(void)
{
	uint64 hash = 1469598103934665603ULL;
	std::vector<uint8> data;
	for(int i = 0; i < NUM_PATH_AREAS; i++){
		if(!gAreas[i].loaded)
			continue;
		buildAreaFileData(gAreas[i], data);
		for(uint8 b : data)
			hash = (hash ^ b) * 1099511628211ULL;
	}
	return hash;
}

uint32
NodesEditSerial(void)
{
	return gNodesEditSerial;
}

// Multiplayer: an area edited here, read from a folder or taken from the session goes
// to the others; one nobody touched never replaces theirs.
bool
GetSharedAreaData(int areaId, std::vector<uint8> &data)
{
	if(areaId < 0 || areaId >= NUM_PATH_AREAS || !gLoadSucceeded)
		return false;
	AreaData &area = gAreas[areaId];
	if(!area.loaded || !(area.dirty || gAreaCustom[areaId] || gAreaFromSession[areaId]))
		return false;
	buildAreaFileData(area, data);
	return true;
}

bool
SetSharedAreaData(int areaId, const std::vector<uint8> &data)
{
	EnsureLoaded();
	if(areaId < 0 || areaId >= NUM_PATH_AREAS || !gLoadSucceeded)
		return false;
	AreaData parsed;
	char reason[64];
	if(!parseAreaData(areaId, data, "multiplayer session", nil, &parsed, nil, reason, sizeof(reason))){
		log("SAPaths: the session's area %d: %s\n", areaId, reason);
		return false;
	}
	gAreas[areaId] = std::move(parsed);
	gAreas[areaId].dirty = true;	// not in any file here yet
	gAreaFromSession[areaId] = true;
	gUndoBaseline[areaId] = gAreas[areaId];	// someone else's edit: not an undo step here
	afterStructureChange(NodeAddress{ 0xFFFF, 0xFFFF });
	hoveredNode = nil;
	selectedNode = nil;
	gSelectedLinkIndex = -1;
	gNodesRecordedSerial = gNodesEditSerial;
	return true;
}

void
RestoreNodeAreas(const std::vector<int> &areas, const std::vector<std::shared_ptr<void>> &states)
{
	for(size_t i = 0; i < areas.size() && i < states.size(); i++){
		int id = areas[i];
		if(id < 0 || id >= NUM_PATH_AREAS)
			continue;
		gAreas[id] = *(const AreaData*)states[i].get();
		gAreas[id].dirty = true;	// differs from what is on disk either way
		gUndoBaseline[id] = gAreas[id];
	}
	// Node pointers may now point at other nodes, or past the end.
	hoveredNode = nil;
	selectedNode = nil;
	gSelectedLinkIndex = -1;
	gNodesRecordedSerial = gNodesEditSerial;
	touchChangeSeq();
}

}
