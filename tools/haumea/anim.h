// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Ped skin animation in the viewport from GTA's IFPs: PED (anim/ped.ifp) and
// anim/anim.img. Library and animation names as SA-MP's ApplyAnimation,
// ApplyActorAnimation and NPC_ApplyAnimation take them.

#include <stddef.h>

struct ObjectInst;
namespace rw { struct Clump; struct Geometry; }

int AnimNumLibraries(void);
const char *AnimLibraryName(int lib);
int AnimFindLibrary(const char *name);	// -1 if unknown; case-insensitive
// Loads the library on first use.
int AnimNumInLibrary(int lib);
const char *AnimName(int lib, int index);
int AnimFindInLibrary(int lib, const char *name);
float AnimDuration(int lib, int index);	// seconds
// Animations a ped skin can't use: some only move an object's parts, others deform the skin.
enum { ANIM_PED_OK, ANIM_PED_OBJECT_ONLY, ANIM_PED_DEFORMS };
int AnimPedProblem(const char *lib, const char *name);
// Client animation ID (GetAnimationName, on-foot sync, .rec) to library and
// name; false for 0 and unknown IDs.
bool AnimFromSampId(int id, char *lib, size_t libSize, char *name, size_t nameSize);

// ApplyActorAnimation's options: delta (kept for the script; the editor plays
// at normal speed), loop, lockX/lockY (root motion moves the skin), freeze
// (hold the last frame). Non-looping ones replay after a pause so the pose
// stays visible. timeMs: stops (or freezes) after that long; 0 runs for ever
// (once if not looping). False if not a skin or the animation is unknown.
bool SetInstanceAnimation(ObjectInst *inst, const char *lib, const char *name,
	float delta, bool loop, bool lockX, bool lockY, bool freeze, int timeMs = 0);
void ClearInstanceAnimation(ObjectInst *inst);
bool InstanceHasAnimation(const ObjectInst *inst);

// What an instance plays, to restore later (NPC movement preview).
struct AnimPlayback
{
	char lib[32];
	char name[32];
	float delta;
	bool loop, lockX, lockY, freeze;
	int timeMs;
};
bool GetInstanceAnimation(const ObjectInst *inst, AnimPlayback *out);	// false: none

// Once per frame before rendering: advances and poses every animated instance
// (paused while gPlayAnimations is off).
void AnimUpdate(float timeStep);

// objectdef.cpp passes each skin here before standing it upright, so skinning
// uses the original bind pose.
void AnimNoteSkinBindPose(rw::Clump *clump);
