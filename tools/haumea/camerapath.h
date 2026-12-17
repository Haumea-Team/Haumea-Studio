// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

// Camera Path (Windows > Camera Path): camera shots for a cutscene or a login
// screen. Each key is a view, the camera's position and the point it looks
// at, taken from the 3D view; between two keys the camera moves (CAMERA_MOVE)
// or cuts (CAMERA_CUT) over a time. It previews in the 3D view and becomes
// Pawn: InterpolateCameraPos and InterpolateCameraLookAt, one pair a key,
// chained with SetTimerEx. The keys are kept in the config folder, so they
// are there again after a restart.

void DrawCameraPathWindow(bool *open);
// Every frame: moves the editor camera while a preview plays.
void CameraPathUpdate(float timeStep);
bool CameraPathPreviewing(void);

// For tests and the code view: the path's Pawn, and where the keys are kept.
std::string BuildCameraPathCode(void);
int CameraPathKeyCount(void);
void CameraPathAddCurrentView(void);
void CameraPathClear(void);
