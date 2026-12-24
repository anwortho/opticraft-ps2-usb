// OptiCraftConsoleMbedtlsConfig.h -- Mbed TLS configuration overlay for the
// console builds (Wii/PS2), selected through
// -DMBEDTLS_CONFIG_FILE="OptiCraftConsoleMbedtlsConfig.h" on the three
// mbedtls targets AND on the game target (both sides of the ABI must agree).
// Loads the project default config and applies only the deltas the consoles
// need; desktop builds keep the upstream default untouched.
//
// Why the deltas:
//  - No OS entropy service exists on Broadway/EE. The auth backends supply
//    mbedtls_hardware_poll() (MBEDTLS_ENTROPY_HARDWARE_ALT), which
//    entropy_init() registers as the only strong source once the default
//    ones are off.
//  - The TLS sockets run on the consoles' own stacks through the auth
//    transport's BIO callbacks; the library's own net_sockets.c is left empty
//    by MBEDTLS_NET_C being off.
//  - timing.c wants gettimeofday/setitimer semantics these libc ports do not
//    guarantee, and a TLS-over-TCP client never configures DTLS retransmit
//    timers. The x509 date checks (the part that must keep working) run on
//    mbedtls_time()/time(), which both consoles provide.
//  - The CA bundle is compiled into the binary (no PEM files on the targets),
//    so MBEDTLS_FS_IO pulls in dead stdio paths.

#include "mbedtls/mbedtls_config.h"

#undef MBEDTLS_NET_C
#undef MBEDTLS_TIMING_C
#undef MBEDTLS_FS_IO

// Scrolls off with FS_IO: PSA's *file-backed* key storage needs a filesystem,
// and an HTTPS client keeps no persistent keys. The in-RAM dynamic key store
// (MBEDTLS_PSA_KEY_STORE_DYNAMIC, what the handshake actually uses) stays.
#undef MBEDTLS_PSA_CRYPTO_STORAGE_C
#undef MBEDTLS_PSA_ITS_FILE_C

#define MBEDTLS_NO_DEFAULT_ENTROPY_SOURCES
#define MBEDTLS_NO_PLATFORM_ENTROPY
#define MBEDTLS_ENTROPY_HARDWARE_ALT

// platform_util.c's stock mbedtls_ms_time() only knows Unix/Windows clocks;
// the console backends provide one from the game's System::currentTimeMillis.
#define MBEDTLS_PLATFORM_MS_TIME_ALT

// A TCP-only HTTPS client: UDP/DTLS code is dead weight on these targets.
#undef MBEDTLS_SSL_PROTO_DTLS
#undef MBEDTLS_SSL_DTLS_HELLO_VERIFY
#undef MBEDTLS_SSL_DTLS_SRTP
#undef MBEDTLS_SSL_DTLS_CLIENT_PORT_REUSE
#undef MBEDTLS_SSL_DTLS_BADMAC_LIMIT

// x509_crt.c chooses the platform inet_pton() whenever <arpa/inet.h>
// __has_include exposes AF_INET6. ps2ip does exactly that WITHOUT declaring
// inet_pton itself, so the PS2 link dies on an implicit declaration (and a
// real `inet_pton` cannot be assumed on the EE libc either). Force the
// upstream pure-C SAN-IP parser; the auth flow only ever parses hostnames
// (session.mojang.com), never IP-literal certificates.
#ifndef MBEDTLS_TEST_SW_INET_PTON
#define MBEDTLS_TEST_SW_INET_PTON
#endif
