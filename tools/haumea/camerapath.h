// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

// Camera shots for cutscenes or login screens. Each key is a camera position and
// look-at from the 3D view; between keys the camera moves (CAMERA_MOVE) or cuts
// (CAMERA_CUT). Exports as InterpolateCameraPos/LookAt pairs chained with
// SetTimerEx. Keys persist in the config folder.

void DrawCameraPathWindow(bool *open);
// Every frame: moves the editor camera while a preview plays.
void CameraPathUpdate(float timeStep);
bool CameraPathPreviewing(void);

// For tests and the code view.
std::string BuildCameraPathCode(void);
int CameraPathKeyCount(void);
void CameraPathAddCurrentView(void);
void CameraPathClear(void);
