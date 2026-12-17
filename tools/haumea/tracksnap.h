// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// SA-MP tubes (poles, brackets, lights, covers) and stunt roads snap to nearby pieces.
bool IsTrackPiece(int model);
// Snap target for objectId at pos/rot (SA-MP degrees) within a few metres, or
// false. moving: the piece itself if in the map (excluded), or nil. With a
// normalized ray, nearness to the mouse ray counts too.
bool FindTrackSnap(int objectId, const ObjectInst *moving, rw::V3d pos, rw::V3d rot, rw::V3d *outPos, rw::V3d *outRot,
	const rw::V3d *rayOrigin = nullptr, const rw::V3d *rayDir = nullptr);
