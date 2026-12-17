#pragma once

// Checkpoints as the SA-MP client draws them (checkpoints.cpp).

struct ObjectInst;

// pickColour: solid in that colour for picking (no arrow or flag); nil = as in game.
void DrawCheckpointMarker(const ObjectInst *inst, float time, const rw::RGBA *pickColour);
// In the transparent pass (renderer.cpp), and in id colours in the pick pass.
void RenderCheckpointMarkers(float time);
void RenderCheckpointMarkersColourCoded(void);

// Drives a race as a player sees it (haumea_races.inc order): only the next
// checkpoint, Finish on the last of the last lap. Ends past the finish.
bool StartRacePreview(const char *raceName);
void StopRacePreview(void);
void AdvanceRacePreview(void);
bool RacePreviewActive(void);
const char *RacePreviewRace(void);
// Target index in GetRaceCheckpoints, its lap, total laps and checkpoint count.
int RacePreviewTarget(void);
int RacePreviewLap(void);
int RacePreviewLaps(void);
int RacePreviewCount(void);
