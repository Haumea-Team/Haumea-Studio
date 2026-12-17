// An NPC with a player attachment (slot 3, scaled) and a car with an object on it, for Duplicate.
#include <open.mp>
stock QaAttach()
{
    new walker = NPC_Create("QaNPC");
    NPC_Spawn(walker);
    NPC_SetSkin(walker, 7);
    NPC_SetPos(walker, 2000.0, -3000.0, 5.0);
    new car = CreateVehicle(411, 2010.0, -3000.0, 5.0, 0.0, 1, 1, -1);
    new box = CreateObject(1337, 2010.0, -3000.0, 6.0, 0.0, 0.0, 0.0);
    AttachObjectToVehicle(box, car, 0.0, 0.0, 1.0, 0.0, 0.0, 45.0);
    SetPlayerAttachedObject(walker, 3, 1271, 6, 0.1, 0.2, 0.3, 10.0, 20.0, 30.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0xFF00AA00);
}
