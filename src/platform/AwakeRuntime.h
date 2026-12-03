#pragma once

#include "core/AwakeController.h"
#include "core/AwakeTypes.h"
#include "platform/ExecutionStateBackend.h"
#include "platform/SessionMonitor.h"
#include "platform/WindowsClock.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <windows.h>

namespace awake {

enum class RuntimeOp {
    StartIndefinite,
    StartTimed,
    StartUntil,
    Stop,
    ScreenOn,
    ScreenOff,
    SetDisplayDefault,
};

struct RuntimeCommand {
    RuntimeOp op = RuntimeOp::Stop;
    std::uint64_t durationMs = 0;
    std::int64_t deadlineUnixMs = 0;
    bool boolValue = false;
};

struct RuntimeResult {
    bool ok = false;
    LocalizedError error;
    Snapshot snapshot;
};

// 保活线程：拥有隐藏窗口、消息循环、计时器和全部电源 API 调用。
class AwakeRuntime {
public:
    AwakeRuntime();
    ~AwakeRuntime();

    AwakeRuntime(const AwakeRuntime&) = delete;
    AwakeRuntime& operator=(const AwakeRuntime&) = delete;

    // 启动线程并等待初始快照；失败时 ready() 为 false。
    bool start(bool displayDefault, unsigned timeoutMs = 1500);
    void stop();
    bool ready() const;
    LocalizedError startError() const;
    Snapshot snapshot() const;

    // 动作会等待有界的执行结果；超时返回失败，未执行的命令作废。
    RuntimeResult execute(const RuntimeCommand& command, unsigned timeoutMs = 900);

    // 状态变化后通知宿主刷新（SDK 的 refresh）。可在任意线程调用。
    void setChangeNotifier(std::function<void()> notifier);

private:
    struct PendingCommand;

    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    void threadMain();
    bool createWindow();
    void destroyWindow();
    void handleShutdown();
    void runCommand(PendingCommand& command);
    ApplyResult dispatch(const RuntimeCommand& command);
    void publish();
    void publishStartFailure(const LocalizedError& error);
    void rearmTimer();

    WindowsClock m_clock;
    ExecutionStateBackend m_backend;
    AwakeController m_controller;
    SessionMonitor m_session;

    mutable std::mutex m_snapshotMutex;
    std::condition_variable m_snapshotCv;
    Snapshot m_snapshot;
    bool m_started = false;
    bool m_startFailed = false;
    LocalizedError m_startError;

    std::thread m_thread;
    std::atomic<DWORD> m_threadId {0};
    std::atomic<HWND> m_window {nullptr};
    bool m_displayDefault = false;
    bool m_shutdownDone = false;
    std::function<void()> m_changeNotifier;
    std::uint64_t m_lastNotifiedVersion = static_cast<std::uint64_t>(-1);

    // 仅在保活线程访问
    HWND m_hwnd = nullptr;
    bool m_timerActive = false;
};

} // namespace awake
