// Every player gets 10 attachments (slots 0-9) and there is one plain crate: duplicating attachments needs free slots.
#include <a_samp>
stock QaSlots(playerid)
{
    CreateObject(1271, 2000.0, -3000.0, 5.0, 0.0, 0.0, 0.0);
    SetPlayerAttachedObject(playerid, 0, 1271, 6, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
    SetPlayerAttachedObject(playerid, 1, 1271, 6, 0.1, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
    SetPlayerAttachedObject(playerid, 2, 1271, 6, 0.2, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
    SetPlayerAttachedObject(playerid, 3, 1271, 6, 0.3, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
    SetPlayerAttachedObject(playerid, 4, 1271, 6, 0.4, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
    SetPlayerAttachedObject(playerid, 5, 1271, 6, 0.5, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
    SetPlayerAttachedObject(playerid, 6, 1271, 6, 0.6, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
    SetPlayerAttachedObject(playerid, 7, 1271, 6, 0.7, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
    SetPlayerAttachedObject(playerid, 8, 1271, 6, 0.8, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
    SetPlayerAttachedObject(playerid, 9, 1271, 6, 0.9, 0.0, 0.0, 0.0, 0.0, 0.0, 1.5, 1.0, 0.8, 0xFFAA0000, 0);
}
