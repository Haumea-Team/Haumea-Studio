#pragma once

// Editor icons for SA-MP elements with no visible model (3D text labels, sounds,
// map icons, gang zones, NPC path points, dynamic areas) plus checkpoints (whose
// game-style marker checkpoints.cpp also draws). Camera-facing billboards of
// constant screen size, art made in code (nothing from GTA's files), drawn in the
// world and pick passes so picking, captures and thumbnails see them. The stand-in
// ObjectDef stays for bounds and undo but is never drawn, outlined or snapped to.

struct ObjectInst;

bool ElementKindUsesIcon(int kind);
bool InstUsesEditorIcon(const ObjectInst *inst);

// RenderInst queues an icon instead of drawing the model.
void ClearElementIcons(void);
void QueueElementIcon(ObjectInst *inst);
// After the transparent pass: faded where occluded, then on top.
void RenderElementIcons(void);
// So clicks and the right-click menu find them.
void RenderElementIconsColourCoded(void);
// Model draws of icon kinds this frame; always 0, checked by tests.
int GetElementProxyModelDraws(void);
void NoteElementProxyModelDraw(void);

// Where GetPlayerPos puts a player standing there, so it floats at pickup height.
const float PICKUP_PLACEMENT_HEIGHT = 1.0f;
// 0 for icon kinds (icon centre = position), PICKUP_PLACEMENT_HEIGHT for pickups, else the model's own.
float GetElementPlacementBaseOffset(int kind, int objectId);

void RenderElementIconGhost(int kind, rw::V3d position);
// For renders with their own camera (prefab thumbnails).
void RenderElementIconBillboard(int kind, rw::V3d position, rw::V3d viewDir, float worldSize);
// For SA-MP tab tiles; nil if none.
void *GetElementIconTexture(int kind);
