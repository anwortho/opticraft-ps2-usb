#pragma once

#include "platform/PlatformAuth.h"

#if PLATFORM_MSAUTH

#include <cstddef>
#include <cstdint>
#include <string>

// MbedtlsAuthTransport -- the platform-neutral half of the Microsoft/Mojang
// login transport (spec 012). Everything the backends agree on lives here:
// https URL parsing, the embedded Mozilla CA bundle (parsed once per
// target), the verified TLS 1.x handshake, the HTTP/1.1 request/response
// cycle with the size cap, and the spec-011 typed transport-error channel.
// A backend contributes only its socket BIO and (consoles) an entropy hook;
// AuthBackend_PC.cpp is the reference implementation over mbedtls_net.
namespace MbedtlsAuthTransport
{

struct TransportOps
{
	// Resolve + TCP-connect to host:port. Returns the BIO handle, or nullptr
	// with a human-readable transport detail (mapped to TransportError::Network
	// by the core -- the connect family is unreachable-service on every
	// backend).
	void *(*connect)(const std::string &host, const std::string &port, std::string &errorDetail);
	// mbedtls BIO contracts: return the bytes moved, 0 on orderly EOF, or a
	// negative MBEDTLS_ERR_* (SSL_WANT_READ/WRITE for transient, SSL_TIMEOUT
	// for a read that exhausted its budget, NET_* for fatal).
	int (*send)(void *handle, const unsigned char *buffer, std::size_t length);
	int (*recv)(void *handle, unsigned char *buffer, std::size_t length);
	int (*recvTimeout)(void *handle, unsigned char *buffer, std::size_t length, std::uint32_t timeoutMs);
	void (*close)(void *handle);
};

// Runs the full exchange. On false, response.transportError/transportDetail
// carry the typed family plus the mbedtls/BIO text (log-only detail -- the
// screen message comes from PlatformAuth::describeTransportFailure).
bool httpsRequest(const PlatformAuth::HttpRequest &request,
                  PlatformAuth::HttpResponse &response,
                  const TransportOps &ops,
                  const char *logTag,
                  const char *caBundlePem,
                  std::size_t caBundlePemLength);

} // namespace MbedtlsAuthTransport

#endif // PLATFORM_MSAUTH
