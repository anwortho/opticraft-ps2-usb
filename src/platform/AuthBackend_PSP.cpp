// AuthBackend_PSP.cpp -- Microsoft/Mojang login transport for the PSP.
//
// Offline stub: the PSP carries no TLS stack in-tree (no Mbed TLS port and no
// curl portlib yet), so microsoftLoginSupported() reports false and the login
// UI stays hidden (see GuiScreenServerList / GameSettings), leaving the flow
// on the classic offline identity. If a PSP TLS port ever lands, wire it
// through MbedtlsAuthTransport like the PS2/Wii backends do
// (src/platform/AuthBackend_PS2.cpp).

#include "platform/PlatformAuth.h"

bool PlatformAuth::microsoftLoginSupported()
{
	return false;
}

bool PlatformAuth::httpsRequest(const HttpRequest &request, HttpResponse &response)
{
	response.transportError = TransportError::Network;
	response.transportDetail = "no TLS stack on PSP (offline stub)";
	return false;
}
