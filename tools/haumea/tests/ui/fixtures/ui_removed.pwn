// A building removed by model, and a whole area with a building and its LOD.
#include <open.mp>

main() {}

public OnGameModeInit()
{
	CreateObject(1271, 1500.0, -1650.0, 15.0, 0.0, 0.0, 0.0);
	return 1;
}

public OnPlayerConnect(playerid)
{
	RemoveBuildingForPlayer(playerid, 4206, 1479.5547, -1639.6094, 13.648438, 0.25);
	RemoveBuildingForPlayer(playerid, -1, 1479.0, -1639.0, 13.0, 30.0);
	RemoveBuildingForPlayer(playerid, -1, 2063.0, -1731.0, 15.0, 20.0);
	return 1;
}
