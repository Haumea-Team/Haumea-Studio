#pragma once

// Dynamic areas in the 3D view (areas.cpp): drawing, handles and polygon points.

// CreateDynamic*'s own test, with its z limits.
bool IsPointInDynamicArea(const ObjectInst *area, const rw::V3d &p);
// Instances limited to the area with this variable name.
int CountItemsInArea(const char *areaName);

// Outline, plus handles when selected.
void DrawDynamicAreaOverlay(const ObjectInst *area, bool selected);
// Runs first in viewport click handling: drags a handle of the selected area or
// adds polygon points. True when it took the mouse.
bool DynamicAreaHandleViewport(void);
// Shift+click keeps adding; Esc or right click stops.
void StartAreaPointPicking(ObjectInst *area);
bool IsAreaPointPicking(const ObjectInst *area);
void StopAreaPointPicking(void);
