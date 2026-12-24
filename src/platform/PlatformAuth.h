#pragma once

#include <string>
#include <utility>
#include <vector>

// PlatformAuth -- the Microsoft/Mojang login *transport* family
// (cmake/SourceSelection.cmake selects exactly one AuthBackend_*.cpp).
//
// The account flow itself is common code -- src/net/minecraft/src/
// MicrosoftAuthFlow.cpp (device-code login worker) and MicrosoftAccount.cpp
// (token cache, refresh, session join) -- so only the TLS pipe is
// platform-specific:
//   PC    -> vendored Mbed TLS (external/mbedtls), always linked by the
//            desktop target
//   3DS   -> 3ds-curl (libcurl + Mbed TLS portlibs, the same stack the QR
//            downloader links) with chain verification ON against the
//            Mozilla CA bundle staged to <app>/cacert.pem by 3ds-data
//   Wii/PS2 -> no TLS stack in-tree; login is simply unavailable
namespace PlatformAuth
{
	// Why a transport-level exchange failed (spec 011). Only meaningful when
	// httpsRequest returned false: an HTTP 4xx carrying the server's own JSON
	// error is a *successful* exchange and stays None, so the flow keeps
	// surfacing the server's error codes (XErr etc.) instead.
	enum class TransportError
	{
		None,                // httpsRequest returned true
		Network,             // DNS, TCP, timeout, OOM -- "service unreachable"
		Tls,                 // handshake or chain/host verification failed
		CaBundleUnavailable  // the CA bundle is missing or unreadable
	};

	struct HttpRequest
	{
		std::string url;    // https:// only
		std::string method; // "GET" or "POST"
		std::vector<std::pair<std::string, std::string>> headers;
		std::string body;
	};

	struct HttpResponse
	{
		int status = 0;
		std::string body;
		// Spec 011 RF-5: the typed cause for the screen message, plus the
		// backend's raw text for the diagnostic log. Filled only when
		// httpsRequest returns false; both stay default on success.
		TransportError transportError = TransportError::None;
		std::string transportDetail; // curl/mbedtls text; log only, never the screen
	};

	// True when this build can talk to the Microsoft login endpoints at all.
	bool microsoftLoginSupported();

	// One HTTPS round-trip. Returns false only for transport-level failures
	// (DNS, TCP, TLS, truncated body); an HTTP 4xx carrying the server's own
	// JSON error counts as a *successful* exchange so the flow can surface
	// the server's error codes (XErr etc.). Blocking -- call from a worker.
	bool httpsRequest(const HttpRequest &request, HttpResponse &response);

	// Screen message for a failed exchange (spec 011 RF-5/RF-6): keeps the
	// current "could not be reached" wording for Network, names the CA
	// bundle for CaBundleUnavailable and the secure channel for Tls.
	// `service` is the endpoint family the call site names ("Microsoft's
	// login service", "Xbox Live", ...); the transportDetail never leaks to
	// the screen -- it belongs in the log.
	std::string describeTransportFailure(const HttpResponse &response, const char *service);
}
