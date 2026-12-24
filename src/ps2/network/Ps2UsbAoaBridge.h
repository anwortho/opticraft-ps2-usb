#pragma once

#if defined(PS2_PLATFORM) && defined(PS2_USB_AOA_BRIDGE)

#include <cstddef>
#include <cstdint>
#include <string>

namespace Ps2UsbAoaBridge
{
bool initialize();
bool isReady();
bool isPhoneConnected();

int openSocket(bool isUdp, const std::string &host, std::uint16_t port, int timeoutMs = 10000);
int recvData(int socketId, char *buffer, int length, int timeoutMs);
bool sendData(int socketId, const char *buffer, int length);
void closeSocket(int socketId);
void interruptSocket(int socketId);
} // namespace Ps2UsbAoaBridge

#endif // PS2_PLATFORM && PS2_USB_AOA_BRIDGE
