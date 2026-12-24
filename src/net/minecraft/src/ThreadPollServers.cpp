#include "ThreadPollServers.h"

#include <chrono>
#include <cstddef>
#if defined(WII_PLATFORM)
#include <atomic>
#include <deque>
#include <mutex>
#include <new>
#include <unistd.h>
#endif
#include <thread>

#include "GuiMultiplayer.h"
#include "ServerNBTStorage.h"
#include "java/System.h"
#if defined(WII_PLATFORM)
#include "platform/Thread.h"
#endif

#if defined(WII_PLATFORM)
namespace
{
std::mutex wiiQueueMutex;
std::deque<std::shared_ptr<ServerNBTStorage>> wiiQueue;
std::atomic<bool> wiiWorkerStarted{false};

bool enqueueWiiPoll(const std::shared_ptr<ServerNBTStorage> &server)
{
    if (server == nullptr)
        return false;
    std::lock_guard<std::mutex> guard(wiiQueueMutex);
    wiiQueue.push_back(server);
    return true;
}

std::shared_ptr<ServerNBTStorage> popWiiPoll()
{
    std::lock_guard<std::mutex> guard(wiiQueueMutex);
    if (wiiQueue.empty())
        return nullptr;
    std::shared_ptr<ServerNBTStorage> server = wiiQueue.front();
    wiiQueue.pop_front();
    return server;
}
}
#endif

void ThreadPollServers::start(const std::shared_ptr<ServerNBTStorage> &server)
{
#if defined(WII_PLATFORM)
    // DNS is a blocking IOS call and libogc's resolver is not cancellable.
    // Running one row inline used to freeze the server list for the resolver's
    // timeout on every hostname. A single persistent worker keeps the list
    // responsive and serializes the resolver's global reply buffer.
    if (ensureWiiWorker())
    {
        try
        {
            if (enqueueWiiPoll(server))
                return;
        }
        catch (...)
        {
            // Fall through to the inline path; the row must still poll.
        }
    }

    // Thread creation or queue allocation failed (rare): preserve the old
    // behavior rather than dropping the row. The worker may have started but
    // the queue allocation failed; run this one on the caller.
    run(server);
#elif defined(PS2_PLATFORM)
    // Inline on the caller: the PS2 drives the list from the game loop and
    // its connects answer within bounded waits. The 3DS shares the schedule
    // (one in flight, the retry ladder below) but not this half -- its
    // single-core game thread must not absorb a row's DNS or handshake.
    run(server);
#else
    std::thread(&ThreadPollServers::run, server).detach();
#endif
}

#if defined(WII_PLATFORM)
bool ThreadPollServers::ensureWiiWorker()
{
    if (wiiWorkerStarted.load(std::memory_order_acquire))
        return true;

    static std::mutex startMutex;
    std::lock_guard<std::mutex> guard(startMutex);
    if (wiiWorkerStarted.load(std::memory_order_acquire))
        return true;

    PlatformThread *worker = new (std::nothrow) PlatformThread();
    if (worker == nullptr)
        return false;
    if (!worker->start(&ThreadPollServers::wiiWorkerEntry, nullptr, 96 * 1024, 64))
    {
        delete worker;
        return false;
    }

    // Deliberately process-lifetime: the queue is a lightweight singleton and
    // the console exits the process as a whole. Joining here would require a
    // shutdown path from Minecraft just to stop an idle 20 ms poll loop.
    wiiWorkerStarted.store(true, std::memory_order_release);
    return true;
}

void *ThreadPollServers::wiiWorkerEntry(void *)
{
    for (;;)
    {
        std::shared_ptr<ServerNBTStorage> server = popWiiPoll();
        if (server != nullptr)
        {
            run(server);
            continue;
        }
        usleep(20000);
    }
    return nullptr;
}
#endif

void ThreadPollServers::run(std::shared_ptr<ServerNBTStorage> server)
{
    if (server == nullptr)
    {
        GuiMultiplayer::decrementThreadsPending();
        return;
    }

    try
    {
        const auto startTime = std::chrono::steady_clock::now();
        GuiMultiplayer::pollServer(server);
        const auto endTime = std::chrono::steady_clock::now();
        const long_t latency = (long_t)std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();
        std::lock_guard<std::mutex> guard(server->stateMutex);
#if defined(PS2_PLATFORM)
        // One attempt per row, per list, on the PS2: this poll runs inline
        // on the render thread (start()), so an automatic retry would freeze
        // the game again within seconds -- the old 5-second ladder did
        // exactly that and kept re-blocking the network the player was
        // about to join through. A miss already wrote lag -1 and the
        // "Can't reach server" line; Refresh (a new list) is the explicit
        // way to re-arm a row.
        if (server->lag != -1)
            server->lag = latency;
        server->nextPollTime = 0;
        server->pollRetryCount = 0;
#elif defined(CTR_PLATFORM)
        // The retry ladder: a failed row re-polls every 5 s, three times,
        // then stands down until the player refreshes the list (a new
        // GuiMultiplayer re-polls everything). On the 3DS this is what
        // keeps a dead row from re-arming a handshake -- and re-claiming
        // the shared soc:U session -- forever.
        if (server->lag == -1)
        {
            if (server->pollRetryCount < 3)
            {
                ++server->pollRetryCount;
                server->nextPollTime = System::currentTimeMillis() + 5000;
            }
            else
                server->nextPollTime = 0;
        }
        else
        {
            server->lag = latency;
            server->nextPollTime = 0;
            server->pollRetryCount = 0;
        }
#else
        // -1 means the poll already diagnosed a failure; overwriting it
        // with the elapsed time (as this used to, unconditionally) turned
        // every failed ping into a fake sub-second lag reading.
        if (server->lag != -1)
            server->lag = latency;
#endif
    }
    catch (...)
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        server->lag = -1;
        server->motd = "\xC2\xA7" "4Can't reach server";
        server->playerCount.clear();
        server->playerNames.clear();
        ++server->playerNamesRevision;
#if defined(PS2_PLATFORM)
        server->nextPollTime = 0;
        server->pollRetryCount = 0;
#elif defined(CTR_PLATFORM)
        if (server->pollRetryCount < 3)
        {
            ++server->pollRetryCount;
            server->nextPollTime = System::currentTimeMillis() + 5000;
        }
        else
            server->nextPollTime = 0;
#endif
    }

    // Keep a short session-local trail for the Server Information screen.
    // The vector lives under the same mutex as the poll fields, and the
    // oldest entry is dropped once the bounded window is full.
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        ServerActivityEntry entry;
        entry.timestamp = System::currentTimeMillis();
        entry.latency = server->lag;
        entry.playerCount = server->playerCount;
        server->activity.push_back(entry);
        if (server->activity.size() > ServerNBTStorage::kMaxActivityEntries)
        {
            server->activity.erase(
                server->activity.begin(),
                server->activity.begin() +
                    static_cast<std::ptrdiff_t>(server->activity.size() - ServerNBTStorage::kMaxActivityEntries));
        }
    }

    GuiMultiplayer::decrementThreadsPending();
}
