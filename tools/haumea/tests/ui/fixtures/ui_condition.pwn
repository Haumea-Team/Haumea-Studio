// A floor out at sea with a car on it, damaged.
#include <a_samp>

stock UiFloor()
{
	CreateObject(19377, 2000.000000, -3000.000000, 4.000000, 0.000000, 90.000000, 0.000000);
	new car = AddStaticVehicleEx(411, 2000.0, -3000.0, 4.8, 0.0, 1, 1, 100);
	SetVehicleHealth(car, 400.0);
}
