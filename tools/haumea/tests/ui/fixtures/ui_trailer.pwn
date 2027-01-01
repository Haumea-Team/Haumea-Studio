// Out at sea: a lorry, its trailer, a wall and a label behind it, and a zone.
#include <a_samp>

stock UiFloor()
{
	CreateObject(19377, 2000.000000, -3000.000000, 4.000000, 0.000000, 90.000000, 0.000000);
	CreateObject(1271, 2020.0, -3020.0, 5.0, 0.0, 0.0, 0.0);
	new lorry = AddStaticVehicleEx(411, 2020.0, -3000.0, 4.8, 0.0, 1, 1, 100);
	new trailer = AddStaticVehicleEx(411, 2000.0, -3000.0, 4.8, 0.0, 1, 1, 100);
}
