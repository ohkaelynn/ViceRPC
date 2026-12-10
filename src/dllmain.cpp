#include "config.h"
#include "discord_ipc.h"
#include "game_reader.h"
#include "game_state.h"
#include "logger.h"
#include "presence_formatter.h"

#include "main.h"

#include <windows.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace {

using Clock = std::chrono::steady_clock;

HMODULE g_module = nullptr;
vicerpc::Config g_config;

std::atomic<bool> g_running{false};
std::atomic<bool> g_workerStarted{false};
std::atomic<bool> g_workerDone{false};

std::mutex g_stateMutex;
std::condition_variable g_wakeCv;
std::condition_variable g_doneCv;
vicerpc::GameState g_latestState;

// Raw Win32 thread handle (CreateThread) instead of std::thread / _beginthreadex:
// MSVC's _beginthreadex pins the DLL module refcount until the thread exits,
// which prevents ViceHook's FreeLibrary hot-reload from ever firing DLL_PROCESS_DETACH.
HANDLE g_workerHandle = nullptr;

int64_t CurrentUnixEpochSec() {
    auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
}

void IpcWorkerLoop() {
    using namespace vicerpc;

    struct DoneGuard {
        ~DoneGuard() {
            {
                std::lock_guard<std::mutex> lock(g_stateMutex);
                g_workerDone.store(true, std::memory_order_release);
            }
            g_doneCv.notify_all();
        }
    } doneGuard;

    if (!g_config.hasValidClientId()) {
        logLine("ViceRPC: dormant (set ClientId in ViceRPC.ini and press Insert to reload)");
        Logger::Instance().Warn(
            "Discord ClientId is not configured in ViceRPC.ini. "
            "Set ClientId=<your_app_id> and reload ViceRPC to enable Rich Presence.");
        return;
    }

    DiscordIpcClient ipc;
    PresenceFormatter formatter(g_config);

    constexpr int kBackoffSec[] = {2, 5, 10, 30};
    size_t backoffIdx = 0;

    int64_t sessionStartEpoch = 0;
    auto lastSendTime = Clock::time_point{};
    auto lastSlideRotateTime = Clock::time_point{};
    PriorityTier lastSentTier = PriorityTier::FreeRoam;
    int lastSentWantedLevel = 0;
    bool lastSentInVehicle = false;
    uint64_t lastSentVehicleModelKey = 0;
    std::string lastSentZone;
    DiscordActivity lastSentActivity;
    bool hasSentOnce = false;

    const uint32_t pid = static_cast<uint32_t>(GetCurrentProcessId());

    while (g_running.load(std::memory_order_acquire)) {
        if (!ipc.IsConnected()) {
            if (!ipc.Connect(g_config.clientId, &g_running)) {
                if (!g_running.load(std::memory_order_acquire)) {
                    break;
                }
                int waitSec = kBackoffSec[backoffIdx];
                if (backoffIdx + 1 < (sizeof(kBackoffSec) / sizeof(kBackoffSec[0]))) {
                    ++backoffIdx;
                }
                std::unique_lock<std::mutex> lock(g_stateMutex);
                g_wakeCv.wait_for(lock, std::chrono::seconds(waitSec), [] {
                    return !g_running.load(std::memory_order_acquire);
                });
                continue;
            }
            backoffIdx = 0;
            logLine(("ViceRPC: connected to discord-ipc-" + std::to_string(ipc.ConnectedPipeIndex())).c_str());
            if (sessionStartEpoch == 0) {
                sessionStartEpoch = CurrentUnixEpochSec();
            }
            hasSentOnce = false;
        }

        GameState snapshot;
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            snapshot = g_latestState;
        }

        if (snapshot.isOnline) {
            if (hasSentOnce) {
                ipc.ClearActivity(pid);
                hasSentOnce = false;
                lastSentActivity = {};
            }
            std::unique_lock<std::mutex> lock(g_stateMutex);
            g_wakeCv.wait_for(lock, std::chrono::seconds(2), [] {
                return !g_running.load(std::memory_order_acquire);
            });
            continue;
        }

        const auto now = Clock::now();
        const PriorityTier currentTier = formatter.ClassifyTier(snapshot);
        const bool importantChange = hasSentOnce &&
            ((currentTier != lastSentTier) ||
             (snapshot.wantedLevel != lastSentWantedLevel) ||
             (snapshot.inVehicle != lastSentInVehicle) ||
             (snapshot.inVehicle && snapshot.vehicleModelKey != lastSentVehicleModelKey) ||
             (snapshot.zoneName != lastSentZone));

        const auto sinceLastSend = hasSentOnce
            ? std::chrono::duration_cast<std::chrono::seconds>(now - lastSendTime).count()
            : 9999;
        const auto sinceLastRotate = hasSentOnce
            ? std::chrono::duration_cast<std::chrono::seconds>(now - lastSlideRotateTime).count()
            : 9999;

        const bool shouldRotateSlide =
            g_config.rotationEnabled &&
            (currentTier == PriorityTier::FreeRoam) &&
            (sinceLastRotate >= g_config.updateIntervalSec);

        const bool shouldSend =
            !hasSentOnce ||
            (importantChange && sinceLastSend >= g_config.minStateChangeSec) ||
            (sinceLastSend >= g_config.updateIntervalSec);

        if (shouldSend) {
            FormattedPresence formatted = formatter.Format(snapshot, sessionStartEpoch, shouldRotateSlide);
            if (!hasSentOnce || formatted.activity != lastSentActivity) {
                if (ipc.SendActivity(formatted.activity, pid)) {
                    lastSendTime = now;
                    if (shouldRotateSlide || !hasSentOnce) {
                        lastSlideRotateTime = now;
                    }
                    lastSentTier = formatted.tier;
                    lastSentWantedLevel = snapshot.wantedLevel;
                    lastSentInVehicle = snapshot.inVehicle;
                    lastSentVehicleModelKey = snapshot.vehicleModelKey;
                    lastSentZone = snapshot.zoneName;
                    lastSentActivity = formatted.activity;
                    hasSentOnce = true;

                    Logger::Instance().Info(
                        "RPC -> \"" + formatted.activity.details + "\" | \"" +
                        formatted.activity.state + "\" (pos=" +
                        std::to_string(static_cast<int>(snapshot.posX)) + "," +
                        std::to_string(static_cast<int>(snapshot.posY)) +
                        " zone=" + (snapshot.zoneName.empty() ? "none" : snapshot.zoneName) +
                        " wanted=" + std::to_string(snapshot.wantedLevel) +
                        " veh=" + (snapshot.inVehicle ? "1" : "0") + ")");
                } else {
                    Logger::Instance().Warn("Discord IPC disconnected (" + ipc.LastError() + "); will reconnect.");
                    continue;
                }
            } else if (shouldRotateSlide) {
                lastSlideRotateTime = now;
            }
        } else {
            ipc.PumpIncoming();
        }

        // Sleep up to 1s between checks; wakes immediately on shutdown.
        std::unique_lock<std::mutex> lock(g_stateMutex);
        g_wakeCv.wait_for(lock, std::chrono::seconds(1), [] {
            return !g_running.load(std::memory_order_acquire);
        });
    }

    if (ipc.IsConnected()) {
        ipc.ClearActivity(pid);
        ipc.Disconnect();
    }
}

DWORD WINAPI IpcWorkerThreadProc(LPVOID) {
    IpcWorkerLoop();
    return 0;
}

void StartWorkerIfNeeded() {
    bool expected = false;
    if (g_workerStarted.compare_exchange_strong(expected, true)) {
        g_running.store(true, std::memory_order_release);
        g_workerDone.store(false, std::memory_order_release);
        g_workerHandle = CreateThread(nullptr, 0, IpcWorkerThreadProc, nullptr, 0, nullptr);
        if (!g_workerHandle) {
            g_workerDone.store(true, std::memory_order_release);
            g_workerStarted.store(false, std::memory_order_release);
        }
    }
}

void scriptMain() {
    logLine("ViceRPC: ready");
    StartWorkerIfNeeded();

    vicerpc::GameReader reader;
    while (g_running.load(std::memory_order_acquire)) {
        vicerpc::GameState snapshot = reader.Poll();
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            g_latestState = std::move(snapshot);
        }
        WAIT(500);
    }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpvReserved) {
    switch (reason) {
        case DLL_PROCESS_ATTACH: {
            g_module = hModule;

            std::wstring dir = vicerpc::GetModuleDirectory(hModule);
            std::wstring iniPath = dir + L"\\ViceRPC.ini";
            std::wstring logPath = dir + L"\\ViceRPC.log";

            bool generated = false;
            g_config = vicerpc::LoadOrCreateConfig(iniPath, &generated);

            vicerpc::Logger::Instance().Init(logPath, g_config.enableLog, g_config.dumpUnknownHashes);
            vicerpc::Logger::Instance().Info("ViceRPC loaded.");
            if (generated) {
                vicerpc::Logger::Instance().Info("Generated default ViceRPC.ini next to ViceRPC.asi.");
            }

            g_running.store(true, std::memory_order_release);
            scriptRegister(hModule, scriptMain);
            break;
        }
        case DLL_PROCESS_DETACH: {
            {
                std::lock_guard<std::mutex> lock(g_stateMutex);
                g_running.store(false, std::memory_order_release);
            }
            g_wakeCv.notify_all();

            // Wait for the worker loop to clear activity & close the pipe without
            // calling WaitForSingleObject(g_workerHandle) under the Windows loader lock.
            if (lpvReserved == nullptr && g_workerStarted.load(std::memory_order_acquire)) {
                {
                    std::unique_lock<std::mutex> lock(g_stateMutex);
                    g_doneCv.wait_for(lock, std::chrono::milliseconds(1000), [] {
                        return g_workerDone.load(std::memory_order_acquire);
                    });
                }
                // Brief grace period so IpcWorkerThreadProc returns into kernel32 before unmap.
                Sleep(20);
                if (g_workerHandle) {
                    CloseHandle(g_workerHandle);
                    g_workerHandle = nullptr;
                }
            }

            scriptUnregister(hModule);
            vicerpc::Logger::Instance().Info("ViceRPC unloaded.");
            vicerpc::Logger::Instance().Shutdown();
            break;
        }
        default:
            break;
    }
    return TRUE;
}
