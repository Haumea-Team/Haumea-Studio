// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Movement preview for open.mp NPCs, as the NPC component moves them.
// NPC_MoveByPath follows the path points (pathName, npcPathReversed, each point's
// pathStopRange); NPC_PlayNode walks game path nodes from npcNode/npcNodePoint,
// picking links like open.mp. Both use npcMoveType and npcMoveSpeed with the PED
// walk/jog/sprint animation. Never dirties the map or touches undo, and restores
// the NPC when stopped. Replays after a pause when the route ends.

struct ObjectInst;

bool NpcPreviewStart(ObjectInst *npc);	// false when there's nothing to walk
void NpcPreviewStop(ObjectInst *npc);
bool NpcPreviewIsActive(ObjectInst *npc);
void NpcPreviewStopAll(void);	// before saving, so the map keeps the NPCs' own places
// Once per frame, before AnimUpdate and the render list.
void NpcPreviewUpdate(float timeStep);
