#pragma once

#include <string>

namespace WiiNetwork
{

// Starts the Wii network stack using the connection configured in the System
// Menu. Safe to call more than once; failed attempts may be retried.
bool initialize();
bool isReady();
const std::string &localAddress();
// Human-readable reason for the last failed initialize(), for logs/UI.
const std::string &lastError();
// Live socket bookkeeping: a link-loss reinit must not tear the stack down
// under a server-list ping or an active world connection.
void acquireSocket();
void releaseSocket();
void shutdown();

}
