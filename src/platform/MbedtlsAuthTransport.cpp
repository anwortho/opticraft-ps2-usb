// MbedtlsAuthTransport.cpp -- the platform-neutral Mbed TLS login transport
// core (spec 012). Lifted from the desktop backend (AuthBackend_PC.cpp):
// with a user-provided socket BIO the same code drives the consoles' own
// network stacks. The verification posture is non-negotiable on every
// backend: full chain + hostname against the embedded Mozilla CA bundle,
// MBEDTLS_SSL_VERIFY_REQUIRED -- this channel carries account tokens.
//
// The whole file compiles to an empty translation unit where the login
// transport is not wired (the 3DS uses its curl transport instead, see
// AuthBackend_3DS.cpp).

#include "platform/MbedtlsAuthTransport.h"

#if PLATFORM_MSAUTH

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "platform/Log.h"

namespace MbedtlsAuthTransport
{
namespace
{
constexpr std::size_t kMaxResponseBytes = 1024 * 1024;
constexpr std::uint32_t kReadTimeoutMs = 30000;
constexpr const char *kUserAgent = "OptiCraft-Heritage/1.0";

struct UrlParts
{
	std::string host;
	std::string port;
	std::string path;
};

bool parseHttpsUrl(const std::string &url, UrlParts &out)
{
	const std::string scheme = "https://";
	if (url.compare(0, scheme.size(), scheme) != 0)
		return false;
	const std::size_t authorityStart = scheme.size();
	const std::size_t pathStart = url.find('/', authorityStart);
	const std::string authority = pathStart == std::string::npos
		? url.substr(authorityStart)
		: url.substr(authorityStart, pathStart - authorityStart);
	if (authority.empty() || authority.find('[') != std::string::npos)
		return false; // the auth endpoints are plain DNS names
	out.path = pathStart == std::string::npos ? "/" : url.substr(pathStart);
	out.port = "443";
	const std::size_t colon = authority.find(':');
	if (colon != std::string::npos)
	{
		out.host = authority.substr(0, colon);
		out.port = authority.substr(colon + 1);
	}
	else
	{
		out.host = authority;
	}
	return !out.host.empty();
}

// One bundle per target: parsed on first use and kept for the process
// lifetime (every backend passes the same embedded symbol).
std::once_flag caOnce;
bool caOk = false;
mbedtls_x509_crt caBundle;

bool ensureCaBundle(const char *logTag, const char *caBundlePem, std::size_t caBundlePemLength)
{
	const char *savedPem = caBundlePem;
	if (savedPem == nullptr)
		return false;
	std::call_once(caOnce, [savedPem, caBundlePemLength, logTag]
	{
		mbedtls_x509_crt_init(&caBundle);
		// >= 0: the count of *failed* certs is tolerated; only a fatal
		// negative return means the bundle did not load at all.
		caOk = mbedtls_x509_crt_parse(&caBundle,
		                              reinterpret_cast<const unsigned char *>(savedPem),
		                              caBundlePemLength + 1) >= 0;
		if (!caOk)
		{
			mbedtls_x509_crt_free(&caBundle);
			MC_LOG_ERROR("auth", "%s: the embedded CA bundle could not be parsed\n", logTag);
		}
	});
	return caOk;
}

// Spec 011 Fase 1: the typed channel the flow turns into a screen message;
// the mbedtls text stays in the log and the detail.
void failTransport(PlatformAuth::HttpResponse &response, const char *logTag,
                   PlatformAuth::TransportError error, const char *what, int code)
{
	char buffer[256] = {0};
	mbedtls_strerror(code, buffer, sizeof buffer);
	MC_LOG_ERROR("auth", "%s: %s: %s (-0x%04x)\n", logTag, what, buffer, -code);
	response.transportError = error;
	response.transportDetail = std::string(what) + ": " + buffer;
}

void failTransportDetail(PlatformAuth::HttpResponse &response, const char *logTag,
                         PlatformAuth::TransportError error, const char *what,
                         const std::string &detail)
{
	MC_LOG_ERROR("auth", "%s: %s: %s\n", logTag, what, detail.c_str());
	response.transportError = error;
	response.transportDetail = what + std::string(": ") + detail;
}

bool containsCaseInsensitive(const std::string &text, const char *needle)
{
	const std::size_t needleLength = std::strlen(needle);
	if (text.size() < needleLength)
		return false;
	for (std::size_t i = 0; i + needleLength <= text.size(); i++)
	{
		std::size_t j = 0;
		while (j < needleLength)
		{
			const char a = text[i + j];
			const char b = needle[j];
			const char lowerA = a >= 'A' && a <= 'Z' ? static_cast<char>(a - 'A' + 'a') : a;
			const char lowerB = b >= 'A' && b <= 'Z' ? static_cast<char>(b - 'A' + 'b') : b;
			if (lowerA != lowerB)
				break;
			j++;
		}
		if (j == needleLength)
			return true;
	}
	return false;
}

// HTTP/1.1 response parsing: status line + headers + body, with both
// Content-Length and chunked transfer decoding. Deliberately minimal --
// the login endpoints speak well-formed HTTP with small bodies.
bool parseHttpResponse(const std::string &raw, int &status, std::string &body)
{
	const std::size_t headerEnd = raw.find("\r\n\r\n");
	if (headerEnd == std::string::npos || raw.compare(0, 5, "HTTP/") != 0)
		return false;
	const std::string head = raw.substr(0, headerEnd);
	std::string rest = raw.substr(headerEnd + 4);

	const std::size_t space = head.find(' ');
	if (space == std::string::npos || space + 3 >= head.size())
		return false;
	status = std::atoi(head.c_str() + space + 1);
	if (status < 100 || status > 599)
		return false;

	if (containsCaseInsensitive(head, "transfer-encoding:") &&
	    containsCaseInsensitive(head, "chunked"))
	{
		body.clear();
		std::size_t position = 0;
		for (;;)
		{
			const std::size_t lineEnd = rest.find("\r\n", position);
			if (lineEnd == std::string::npos)
				return false;
			const std::string sizeText = rest.substr(position, lineEnd - position);
			char *endPtr = nullptr;
			const unsigned long long chunkSize = std::strtoull(sizeText.c_str(), &endPtr, 16);
			if (endPtr == nullptr || endPtr == sizeText.c_str() || chunkSize == 0)
				return chunkSize == 0; // the zero chunk is the real terminator
			if (body.size() + chunkSize > kMaxResponseBytes)
				return false;
			const std::size_t chunkStart = lineEnd + 2;
			if (chunkStart + chunkSize + 2 > rest.size())
				return false;
			body.append(rest, chunkStart, chunkSize);
			position = chunkStart + chunkSize + 2; // skip chunk + trailing CRLF
		}
	}

	// Content-Length or connection-close delimited (read loop stops at EOF).
	body = std::move(rest);
	return true;
}
} // namespace

bool httpsRequest(const PlatformAuth::HttpRequest &request,
                  PlatformAuth::HttpResponse &response,
                  const TransportOps &ops,
                  const char *logTag,
                  const char *caBundlePem,
                  std::size_t caBundlePemLength)
{
	response = PlatformAuth::HttpResponse();
	UrlParts url;
	if (!parseHttpsUrl(request.url, url))
	{
		response.transportError = PlatformAuth::TransportError::Network;
		response.transportDetail = "not an https url";
		return false;
	}
	if (!ensureCaBundle(logTag, caBundlePem, caBundlePemLength))
	{
		response.transportError = PlatformAuth::TransportError::CaBundleUnavailable;
		response.transportDetail = "the embedded CA bundle could not be parsed";
		return false;
	}
	if (ops.connect == nullptr || ops.send == nullptr || ops.recvTimeout == nullptr ||
	    ops.close == nullptr)
	{
		response.transportError = PlatformAuth::TransportError::Network;
		response.transportDetail = "the platform auth BIO is incomplete";
		return false;
	}

	mbedtls_ssl_context ssl;
	mbedtls_ssl_config conf;
	mbedtls_ctr_drbg_context drbg;
	mbedtls_entropy_context entropy;
	mbedtls_ssl_init(&ssl);
	mbedtls_ssl_config_init(&conf);
	mbedtls_ctr_drbg_init(&drbg);
	mbedtls_entropy_init(&entropy);

	// RAII teardown for the whole TLS pile.
	struct Cleanup
	{
		mbedtls_ssl_context *ssl;
		mbedtls_ssl_config *conf;
		mbedtls_ctr_drbg_context *drbg;
		mbedtls_entropy_context *entropy;
		~Cleanup()
		{
			mbedtls_ssl_free(ssl);
			mbedtls_ssl_config_free(conf);
			mbedtls_ctr_drbg_free(drbg);
			mbedtls_entropy_free(entropy);
		}
	} cleanup{&ssl, &conf, &drbg, &entropy};

	const char *personalization = "opticraft-msauth";
	int rc = mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy,
	                               reinterpret_cast<const unsigned char *>(personalization),
	                               std::strlen(personalization));
	if (rc != 0)
	{
		failTransport(response, logTag, PlatformAuth::TransportError::Tls, "drbg seed failed", rc);
		return false;
	}
	if ((rc = mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT,
	                                      MBEDTLS_SSL_TRANSPORT_STREAM,
	                                      MBEDTLS_SSL_PRESET_DEFAULT)) != 0)
	{
		failTransport(response, logTag, PlatformAuth::TransportError::Tls, "ssl config failed", rc);
		return false;
	}
	// Mbed TLS 3.x returns void here (it was int in 2.x).
	mbedtls_ssl_conf_ca_chain(&conf, &caBundle, nullptr);
	mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_REQUIRED);
	mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &drbg);
	mbedtls_ssl_conf_read_timeout(&conf, kReadTimeoutMs);

	if ((rc = mbedtls_ssl_setup(&ssl, &conf)) != 0 ||
	    (rc = mbedtls_ssl_set_hostname(&ssl, url.host.c_str())) != 0)
	{
		failTransport(response, logTag, PlatformAuth::TransportError::Tls, "ssl setup failed", rc);
		return false;
	}

	std::string connectDetail;
	void *bioHandle = ops.connect(url.host, url.port, connectDetail);
	if (bioHandle == nullptr)
	{
		failTransportDetail(response, logTag, PlatformAuth::TransportError::Network,
		                    "connect failed", connectDetail);
		return false;
	}
	struct BioCleanup
	{
		const TransportOps *ops;
		void *handle;
		~BioCleanup() { ops->close(handle); }
	} bioCleanup{&ops, bioHandle};

	mbedtls_ssl_set_bio(&ssl, bioHandle, ops.send, ops.recv, ops.recvTimeout);

	while ((rc = mbedtls_ssl_handshake(&ssl)) != 0)
	{
		if (rc != MBEDTLS_ERR_SSL_WANT_READ && rc != MBEDTLS_ERR_SSL_WANT_WRITE)
		{
			failTransport(response, logTag, PlatformAuth::TransportError::Tls, "handshake failed", rc);
			return false;
		}
	}

	// Request head + body.
	std::string head;
	head += request.method;
	head += ' ';
	head += url.path;
	head += " HTTP/1.1\r\n";
	head += "Host: " + url.host + "\r\n";
	head += std::string("User-Agent: ") + kUserAgent + "\r\n";
	head += "Connection: close\r\n";
	for (const auto &header : request.headers)
		head += header.first + ": " + header.second + "\r\n";
	if (request.method == "POST")
		head += "Content-Length: " + std::to_string(request.body.size()) + "\r\n";
	head += "\r\n";
	head += request.body;

	std::size_t sent = 0;
	while (sent < head.size())
	{
		rc = mbedtls_ssl_write(&ssl,
		                       reinterpret_cast<const unsigned char *>(head.data() + sent),
		                       head.size() - sent);
		if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE)
			continue;
		if (rc <= 0)
		{
			failTransport(response, logTag, PlatformAuth::TransportError::Network, "write failed", rc);
			return false;
		}
		sent += static_cast<std::size_t>(rc);
	}

	// Connection: close means EOF delimits the body; the read loop also
	// stops on read timeouts (server closed without close_notify) -- the
	// parser is content-length agnostic there, same as curl's behavior.
	std::string raw;
	std::vector<unsigned char> chunk(16 * 1024);
	for (;;)
	{
		rc = mbedtls_ssl_read(&ssl, chunk.data(), chunk.size());
		if (rc == 0 || rc == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY ||
		    rc == MBEDTLS_ERR_SSL_TIMEOUT || rc == MBEDTLS_ERR_NET_CONN_RESET)
			break;
		if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE)
			continue;
		if (rc < 0)
		{
			failTransport(response, logTag, PlatformAuth::TransportError::Network, "read failed", rc);
			return false;
		}
		if (raw.size() + static_cast<std::size_t>(rc) > kMaxResponseBytes)
		{
			MC_LOG_ERROR("auth", "%s: response over the size cap\n", logTag);
			response.transportError = PlatformAuth::TransportError::Network;
			response.transportDetail = "response over the size cap";
			return false;
		}
		raw.append(reinterpret_cast<const char *>(chunk.data()), static_cast<std::size_t>(rc));
	}

	if (!parseHttpResponse(raw, response.status, response.body))
	{
		response.transportError = PlatformAuth::TransportError::Network;
		response.transportDetail = "truncated or malformed response";
		return false;
	}
	return true;
}

} // namespace MbedtlsAuthTransport

#endif // PLATFORM_MSAUTH
