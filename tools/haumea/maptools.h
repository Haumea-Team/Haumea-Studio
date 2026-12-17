// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <vector>

// Transform tools, as in Texture Studio and MTA's editor. Each is one undo step
// and returns how many objects it changed or made, or -1 with *error set.

struct MapArrayParams {
	int count;	// copies, excluding the selection
	bool radial;	// false: linear
	// Linear: copy k moved k * offset and turned k * rotate (degrees, world axes)
	// around the selection's centre.
	rw::V3d offset;
	rw::V3d rotate;
	// Radial: copies spread over angle degrees around a vertical axis through
	// centre (360: full circle including the selection).
	rw::V3d centre;
	float angle;
	// Linear only: repeat the line rows times, row_offset metres apart, for a grid.
	int rows = 1;
	rw::V3d rowOffset = { 5.0f, 0.0f, 0.0f };
};

// Preview: for each copy, the selection's objects in selection order (position, stored rotation).
bool MapToolsArrayPreview(const MapArrayParams &params, std::vector<rw::V3d> &positions,
	std::vector<rw::Quat> &rotations, std::string *error);
int MapToolsArray(const MapArrayParams &params, std::string *error);

// MapToolsMirror: axis 0 = X (flip east-west), 1 = Y (north-south); plane through
// *at on that axis, or the selection's centre if nil. keepOriginal mirrors a copy.
// Duplicate (Ctrl+D) offset: fixed or random within ranges, in world axes or
// the first selected object's.
struct MapCloneOffset {
	bool enabled = false;
	bool random = false;
	bool local = false;
	float fixed[6] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };	// x y z metres, rx ry rz degrees
	float low[6] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, high[6] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
};
MapCloneOffset &MapToolsCloneOffset(void);
// Duplicates the selection, offsetting copies when enabled. Returns the copies, or -1.
int MapToolsDuplicate(std::string *error);

int MapToolsMirror(int axis, const float *at, bool keepOriginal, std::string *error);
// Preview: target positions (selection order) and the mirror plane's coordinate.
bool MapToolsMirrorPreview(int axis, const float *at, std::vector<rw::V3d> &positions,
	std::vector<rw::Quat> &rotations, float *plane, std::string *error);

// axis 0-2 (X, Y, Z); mode 0 min, 1 centre, 2 max of the bounding boxes, to the first selected.
int MapToolsAlign(int axis, int mode, std::string *error);
// axes is an XYZ bitmask; anchor is min/centre/max/origin (0..3).
// With an end, project or distribute anchors along the ruler; without, align
// the whole selection to the pin.
int MapToolsAlignToGuide(const rw::V3d &start, const rw::V3d *end, int axes, int anchor,
	bool distribute, bool faceDirection, std::string *error);
// Even centre spacing between the two outermost objects along axis.
int MapToolsDistribute(int axis, std::string *error);
int MapToolsSnapRotations(float step, std::string *error);

int MapToolsDropToGround(std::string *error);
// The selection relative to the first selected, as Pawn: AttachObjectToObject
// calls (attach) or a table of offsets.
std::string MapToolsRelativeOffsetsPawn(bool attach, std::string *error);

// Copies of model every spacing metres along the polyline (0: model length),
// facing heading + headingOffset; alongLength turns X-long models (most fences)
// along the line; followSlope tilts them; optionally ground-dropped.
int MapToolsLayAlong(const std::vector<rw::V3d> &points, int model, float spacing,
	float headingOffset, bool alongLength, bool followSlope, bool toGround, std::string *error);
bool MapToolsLayAlongPreview(const std::vector<rw::V3d> &points, int model, float spacing,
	float headingOffset, bool alongLength, bool followSlope, bool toGround,
	std::vector<rw::V3d> &positions, std::vector<rw::V3d> &degrees);

// The model's length along its longer sideways axis, and whether that is X.
float MapToolsModelLength(int model, bool *alongX);

struct MapToolsLineFeedback {
	int points = 0, markers = 0;
	bool picking = false, cursorVisible = false;
	rw::V3d cursor = {0, 0, 0};
};
const MapToolsLineFeedback &GetMapToolsLineFeedback();
bool MapToolsPickingLine();
void MapToolsLineOverlay(bool enabled);
void ResetMapToolsLine();

// Viewport clicks while picking a line for "Along a line"; true when used.
bool MapToolsHandleViewportClick(void);
// Sections of a Tools tab: 0 placing, 1 arranging, 2 making more.
void MapToolsTab(int tab);
int MapToolsRequestedTab(void);	// tab MapToolsOpenSection asked for, or -1
// Opens a Tools section by English name ("Array", "Coordinate pin"...) and
// scrolls to it next draw.
void MapToolsOpenSection(const char *name);
// A Tools section header MapToolsOpenSection can open.
bool MapToolsHeader(const char *name, int flags = 0);
rw::V3d MapToolsSelectionCentre();
int MapToolsCenterParent(std::string *error);
