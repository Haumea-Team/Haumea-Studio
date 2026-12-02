// Exported as a Texture Studio map by test_tstudio_export.py: textures and
// colours (one texture not in Texture Studio's list), text on material 0 and
// on material 1, groups, a note, draw distances, a pickup Texture Studio
// has no place for, a vehicle with a paintjob and a part, and an area removal.
#include <a_samp>
#include <streamer>

public OnGameModeInit()
{
	new tmpobjid;
	tmpobjid = CreateDynamicObject(19353, 2000.0, -3000.0, 5.0, 0.0, 0.0, 90.0, -1, -1, -1, STREAMER_OBJECT_SD, STREAMER_OBJECT_DD); // @group("Group 3") @note("north wall")
	SetDynamicObjectMaterial(tmpobjid, 0, 10101, "2notherbuildsfe", "ferry_build14", 0xFF808080);
	SetDynamicObjectMaterial(tmpobjid, 1, -1, "none", "none", 0xFFFF0000);
	SetDynamicObjectMaterial(tmpobjid, 2, 1271, "gunbox", "no_such_texture", 0);
	tmpobjid = CreateDynamicObject(1271, 2010.0, -3000.0, 5.0, 0.0, 0.0, 0.0, -1, -1, -1, STREAMER_OBJECT_SD, STREAMER_OBJECT_DD); // @group("Walls")
	SetDynamicObjectMaterialText(tmpobjid, 0, "Hello\nWorld", OBJECT_MATERIAL_SIZE_256x128, "Arial", 24, 1, 0xFFFFFFFF, 0xFF000000, 1);
	SetDynamicObjectMaterialText(tmpobjid, 1, "second", OBJECT_MATERIAL_SIZE_256x128, "Arial", 24, 1, 0xFFFFFFFF, 0, 0);
	CreateDynamicObject(1634, 2030.0, -3000.0, 5.0, 0.0, 0.0, 180.0, -1, -1, -1, STREAMER_OBJECT_SD, 150.0);
	CreateDynamicPickup(1240, 2, 2040.0, -3000.0, 5.0);
	new car = AddStaticVehicleEx(411, 2050.0, -3000.0, 5.0, 90.0, 1, 2, 100);
	ChangeVehiclePaintjob(car, 1);
	AddVehicleComponent(car, 1010);
	return 1;
}

public OnPlayerConnect(playerid)
{
	RemoveBuildingForPlayer(playerid, -1, 2100.0, -3100.0, 10.0, 25.0);
	return 1;
}
