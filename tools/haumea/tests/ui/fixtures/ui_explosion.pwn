// A floor out at sea with an explosion on it.
#include <a_samp>

stock UiFloor()
{
	CreateObject(19377, 2000.000000, -3000.000000, 4.000000, 0.000000, 90.000000, 0.000000);
}

stock UiExplode()
{
	CreateExplosion(2000.0, -3000.0, 4.5, 2, 8.0);
}
