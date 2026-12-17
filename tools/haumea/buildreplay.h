// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Build replay: the map's elements appear one at a time in load order (.pwn
// order, then later additions) while the camera orbits. Affects drawing only;
// saving and editing see every element.

struct ObjectInst;

void BuildReplayStart(void);
void BuildReplayStop(void);	// restores everything and the camera
bool BuildReplayActive(void);

// Per frame, after camera input.
void BuildReplayUpdate(void);
// An element the replay hasn't reached yet.
bool BuildReplayHides(const ObjectInst *inst);
// Inside the 3D view's overlay pill.
void BuildReplayControls(void);
