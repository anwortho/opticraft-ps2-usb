// PlatformAuth.cpp -- the transport-contract pieces shared by every backend.
// The backends themselves are selected per platform by SourceSelection
// (exactly one AuthBackend_*.cpp per build; see PlatformAuth.h), so only the
// message translation lives here. Spec 011, Fase 1.

#include "platform/PlatformAuth.h"

#include <string>

std::string PlatformAuth::describeTransportFailure(const HttpResponse &response, const char *service)
{
	switch (response.transportError)
	{
	case TransportError::CaBundleUnavailable:
		// The only realistic path is the 3DS SD staging (the desktop bundle
		// is compiled into the binary); the backend's transportDetail
		// carries the exact reason to the diagnostic log.
		return "The security certificates (cacert.pem) are missing or unreadable on the SD card; "
		       "copy the game data again";
	case TransportError::Tls:
		return std::string("A secure connection to ") + service + " could not be established";
	case TransportError::Network:
	case TransportError::None:
		// A backend that returned false without classifying the failure
		// (the Wii/PS2 offline stubs) reads exactly like the classic
		// unreachable-service message, which is what those platforms mean.
	default:
		return std::string(service) + " could not be reached";
	}
}
