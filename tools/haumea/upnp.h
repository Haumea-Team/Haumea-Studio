// SPDX-License-Identifier: GPL-2.0-or-later
// Opens the multiplayer port on the router (UPnP IGD) so others can join over
// the internet without manual forwarding. Runs on its own thread.
#pragma once
#include <string>

enum UpnpState {
	UPNP_OFF,
	UPNP_WORKING,	// finding the router, asking it
	UPNP_OPEN,	// others join at UpnpExternalAddress()
	UPNP_FAILED,	// no UPnP router, or it refused (UpnpError())
};

void UpnpOpenPort(int port);	// TCP, to this computer; renewed while open
void UpnpClosePort(void);	// waits briefly for the router
int GetUpnpState(void);
std::string UpnpExternalAddress(void);	// router's internet address, once known
std::string UpnpError(void);
