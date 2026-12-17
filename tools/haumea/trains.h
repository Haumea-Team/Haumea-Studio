#pragma once

// Trains as the SA-MP client makes them. AddStaticVehicle(Ex) of an engine
// reaches CGame::CreateVehicleRuntime -> ConstructVehicleSlot (reSA-MP
// 0.3.7-R5 gamehelpers.cpp, 0x100b83d0), which runs CREATE_MISSION_TRAIN:
// CTrain::CreateMissionTrain (0x6F7550), type 5 for 538, 3 for 537, 9 for 449,
// clockwise = rotation > 180. The client binds three more vehicles to the
// linked carriages (net/vehiclepool.cpp FlushQueuedVehicleCreateEntries); the
// server reserves four ids per train (open.mp Vehicles create()).
// Train type table (0x8D44F8): 3 = 537, 569 x3; 5 = 538, 570 x3; 9 = 449 alone.
//
// Placement follows CTrain::FindClosestTrackNode (0x6F6BD0),
// FindPositionOnTrackFromCoors (0x6F6CC0) and CTrain::ProcessControl on the
// user's data/Paths/tracks.dat and tracks3.dat (ReadAndInterpretTrackFile,
// 0x6F55D0); SA-MP skips tracks2.dat and tracks4.dat.

struct ObjectInst;

enum { TRAIN_MAX_CARS = 4 };

struct TrainCar
{
	int model;
	rw::V3d position;
	rw::V3d forward;
};

bool IsTrainEngineModel(int model);	// 537, 538, 449
bool IsTrainCarriageModel(int model);	// 569, 570, 590
bool IsTrainModel(int model);
// Engine first: 4 for 537 and 538, 1 for 449.
int GetTrainCarModels(int engineModel, int *models);
// Server vehicle ids used (4 for 537 and 538).
int GetTrainVehicleIds(int engineModel);

void LoadTrainTracks(void);	// from the game folder, after vehicles are defined
int GetNumTrainTracks(void);

// The client's direction for an AddStaticVehicle angle.
bool TrainAngleIsClockwise(float angle);
// Normalizes an imported angle to [0, 360) in the same direction, as written back.
float TrainImportAngle(float angle);
float TrainExportAngle(float angle);

// Cars as the client places them; 0 without tracks. offTrack: 2D distance the
// engine lands from position.
int ComputeTrainCars(int engineModel, rw::V3d position, float angle, TrainCar *cars, float *offTrack = nil);
// The engine's on-track position as the client places it. False without tracks.
bool SnapTrainToTrack(int engineModel, rw::V3d position, float angle, rw::V3d *snapped);

void TrainCarMatrix(const TrainCar &car, rw::Matrix *matrix);
float GetTrainInstAngle(const ObjectInst *inst);

// Called by RenderInst for an engine: places it as the client does and returns
// the carriages to draw after it (they pick as the engine).
int UpdateTrainVisual(ObjectInst *engine, ObjectInst **carriages);
void RenderTrainPlacementGhost(int engineModel, rw::V3d position, float angle);
void ReleaseTrainCars(ObjectInst *engine);
// Faint tracks while a train is selected or being placed.
void RenderTrainTracksOverlay(void);
