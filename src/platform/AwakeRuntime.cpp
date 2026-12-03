#include "platform/AwakeRuntime.h"

#include "core/CommandParser.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cwchar>
#include <iterator>

namespace awake {
namespace {

constexpr UINT kCommandMessage = WM_APP + 1;
constexpr UINT kShutdownMessage = WM_APP + 2;
constexpr UINT_PTR kTimerId = 1;

std::wstring windowClassName()
{
    wchar_t buffer[64];
    std::swprintf(buffer, std::size(buffer), L"WinShunAwakeWindow_%lu",
                  static_cast<unsigned long>(::GetCurrentProcessId()));
    return buffer;
}

} // namespace

struct AwakeRuntime::PendingCommand {
    RuntimeCommand command;
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    bool abandoned = false;
    ApplyResult result;
    Snapshot snapshot;
};

AwakeRuntime::AwakeRuntime()
    : m_controller(m_clock, m_backend, false)
{
}

AwakeRuntime::~AwakeRuntime()
{
    stop();
}

bool AwakeRuntime::start(bool displayDefault, unsigned timeoutMs)
{
    if (m_thread.joinable())
        return ready();

    m_displayDefault = displayDefault;
    m_shutdownDone = false;
    {
        const std::lock_guard lock(m_snapshotMutex);
        m_started = false;
        m_startFailed = false;
        m_startError = {};
    }

    m_thread = std::thread(&AwakeRuntime::threadMain, this);

    std::unique_lock lock(m_snapshotMutex);
    m_snapshotCv.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this] { return m_started; });
    return m_started && !m_startFailed;
}

void AwakeRuntime::stop()
{
    if (!m_thread.joinable())
        return;

    const HWND window = m_window.load();
    bool posted = false;
    if (window != nullptr) {
        posted = ::PostMessageW(window, kShutdownMessage, 0, 0) != FALSE;
    }
    if (!posted) {
        const DWORD threadId = m_threadId.load();
        if (threadId != 0)
            ::PostThreadMessageW(threadId, WM_QUIT, 0, 0);
    }
    m_thread.join();
    m_window = nullptr;
}

bool AwakeRuntime::ready() const
{
    const std::lock_guard lock(m_snapshotMutex);
    return m_started && !m_startFailed;
}

LocalizedError AwakeRuntime::startError() const
{
    const std::lock_guard lock(m_snapshotMutex);
    if (!m_startError.empty())
        return m_startError;
    return {"保持唤醒后台线程没有就绪", "The keep-awake worker is not ready"};
}

Snapshot AwakeRuntime::snapshot() const
{
    const std::lock_guard lock(m_snapshotMutex);
    return m_snapshot;
}

void AwakeRuntime::setChangeNotifier(std::function<void()> notifier)
{
    m_changeNotifier = std::move(notifier);
}

void AwakeRuntime::publish()
{
    const Snapshot snapshot = m_controller.snapshot();
    bool changed = false;
    {
        const std::lock_guard lock(m_snapshotMutex);
        m_snapshot = snapshot;
        m_started = true;
        if (snapshot.version != m_lastNotifiedVersion) {
            m_lastNotifiedVersion = snapshot.version;
            changed = true;
        }
    }
    m_snapshotCv.notify_all();

    // 让开着的列表马上看到新状态；宿主没在显示列表时会忽略。
    if (changed && !m_shutdownDone && m_changeNotifier)
        m_changeNotifier();
}

void AwakeRuntime::publishStartFailure(const LocalizedError& error)
{
    {
        const std::lock_guard lock(m_snapshotMutex);
        m_startFailed = true;
        m_startError = error;
        m_started = true;
        m_snapshot.lastError = error;
    }
    m_snapshotCv.notify_all();
}

bool AwakeRuntime::createWindow()
{
    const HINSTANCE instance = ::GetModuleHandleW(nullptr);
    const std::wstring className = windowClassName();

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof windowClass;
    windowClass.lpfnWndProc = &AwakeRuntime::windowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = className.c_str();
    if (::RegisterClassExW(&windowClass) == 0 && ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return false;

    // 不可见的顶层窗口：既能接收 WM_POWERBROADCAST 等广播，又不出现在任务栏。
    const HWND window = ::CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, className.c_str(), L"WinShun Awake",
                                          WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, this);
    if (window == nullptr)
        return false;

    m_hwnd = window;
    m_window = window;
    return true;
}

void AwakeRuntime::destroyWindow()
{
    if (m_hwnd != nullptr) {
        ::KillTimer(m_hwnd, kTimerId);
        m_timerActive = false;
        m_session.shutdown();
        const HWND window = m_hwnd;
        m_hwnd = nullptr;
        m_window = nullptr;
        ::DestroyWindow(window);
    }
    ::PostQuitMessage(0);
}

void AwakeRuntime::threadMain()
{
    m_threadId = ::GetCurrentThreadId();

    if (!createWindow()) {
        const DWORD code = ::GetLastError();
        const std::string codeText = std::to_string(code);
        publishStartFailure({"无法创建后台窗口（Windows 错误 " + codeText + "）",
                             "Could not create the background window (Windows error " + codeText + ")"});
        return;
    }

    m_controller.setDisplayDefault(m_displayDefault);
    const bool sessionAvailable = m_session.initialize(m_hwnd);
    m_controller.setSessionState(sessionAvailable, m_session.locked());
    publish();
    rearmTimer();

    MSG message{};
    while (::GetMessageW(&message, nullptr, 0, 0) > 0) {
        ::TranslateMessage(&message);
        ::DispatchMessageW(&message);
    }

    // 兜底：正常路径下 handleShutdown 已经释放过请求。
    if (!m_shutdownDone) {
        m_session.shutdown();
        m_controller.stop();
        publish();
        m_hwnd = nullptr;
    }
}

LRESULT CALLBACK AwakeRuntime::windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        ::SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        return TRUE;
    }

    auto* self = reinterpret_cast<AwakeRuntime*>(::GetWindowLongPtrW(window, GWLP_USERDATA));
    if (self != nullptr)
        return self->handleMessage(window, message, wParam, lParam);
    return ::DefWindowProcW(window, message, wParam, lParam);
}

LRESULT AwakeRuntime::handleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case kCommandMessage: {
        auto* holder = reinterpret_cast<std::shared_ptr<PendingCommand>*>(lParam);
        std::shared_ptr<PendingCommand> command = *holder;
        delete holder;
        runCommand(*command);
        return 0;
    }
    case kShutdownMessage:
        handleShutdown();
        return 0;
    case WM_WTSSESSION_CHANGE:
        if (m_session.handleMessage(message, wParam)) {
            m_controller.onLockChanged(m_session.locked());
            publish();
            rearmTimer();
        }
        return 0;
    case WM_POWERBROADCAST:
        if (wParam == PBT_APMRESUMEAUTOMATIC || wParam == PBT_APMRESUMESUSPEND || wParam == PBT_APMRESUMECRITICAL) {
            if (m_session.refresh())
                m_controller.onLockChanged(m_session.locked());
            m_controller.onResume();
            publish();
            rearmTimer();
        }
        return TRUE;
    case WM_TIMECHANGE:
        m_controller.onSystemTimeChanged();
        publish();
        rearmTimer();
        return 0;
    case WM_TIMER:
        if (wParam == kTimerId) {
            m_controller.onTimer();
            publish();
            rearmTimer();
        }
        return 0;
    case WM_ENDSESSION:
        if (wParam != 0) {
            m_controller.stop();
            publish();
        }
        return 0;
    case WM_CLOSE:
        // 后台窗口不接受外部关闭；退出只走 kShutdownMessage。
        return 0;
    case WM_DESTROY:
        return 0;
    default:
        break;
    }
    return ::DefWindowProcW(window, message, wParam, lParam);
}

void AwakeRuntime::handleShutdown()
{
    if (m_shutdownDone)
        return;
    m_shutdownDone = true;

    if (m_hwnd != nullptr)
        ::KillTimer(m_hwnd, kTimerId);
    m_timerActive = false;

    m_controller.stop();
    m_session.shutdown();
    publish();
    destroyWindow();
}

void AwakeRuntime::runCommand(PendingCommand& command)
{
    std::unique_lock lock(command.mutex);
    if (command.abandoned)
        return;

    command.result = dispatch(command.command);
    command.snapshot = m_controller.snapshot();
    command.done = true;
    lock.unlock();
    command.cv.notify_all();

    publish();
    rearmTimer();
}

ApplyResult AwakeRuntime::dispatch(const RuntimeCommand& command)
{
    switch (command.op) {
    case RuntimeOp::StartIndefinite:
        return m_controller.startIndefinite();
    case RuntimeOp::StartTimed:
        return m_controller.startTimed(command.durationMs);
    case RuntimeOp::StartUntil:
        return m_controller.startUntil(command.deadlineUnixMs);
    case RuntimeOp::Stop:
        return m_controller.stop();
    case RuntimeOp::ScreenOn:
        return m_controller.setDisplay(true);
    case RuntimeOp::ScreenOff:
        return m_controller.setDisplay(false);
    case RuntimeOp::SetDisplayDefault:
        m_controller.setDisplayDefault(command.boolValue);
        return success();
    }
    return failure({"未知操作", "Unknown action"});
}

RuntimeResult AwakeRuntime::execute(const RuntimeCommand& command, unsigned timeoutMs)
{
    const HWND window = m_window.load();
    if (window == nullptr) {
        RuntimeResult result;
        result.ok = false;
        result.error = startError();
        result.snapshot = snapshot();
        return result;
    }

    auto pending = std::make_shared<PendingCommand>();
    pending->command = command;
    auto* holder = new std::shared_ptr<PendingCommand>(pending);

    if (::PostMessageW(window, kCommandMessage, 0, reinterpret_cast<LPARAM>(holder)) == FALSE) {
        delete holder;
        RuntimeResult result;
        result.ok = false;
        result.error = {"无法把操作交给保持唤醒后台线程", "Could not dispatch the action to the keep-awake worker"};
        result.snapshot = snapshot();
        return result;
    }

    std::unique_lock lock(pending->mutex);
    pending->cv.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&pending] { return pending->done; });
    if (!pending->done) {
        // 还没开始执行就作废，避免用户看到失败后状态又被改掉。
        pending->abandoned = true;
        lock.unlock();
        RuntimeResult result;
        result.ok = false;
        result.error = {"操作等待超时，没有执行", "The action timed out and did not run"};
        result.snapshot = snapshot();
        return result;
    }

    RuntimeResult result;
    result.ok = pending->result.ok;
    result.error = pending->result.error;
    result.snapshot = pending->snapshot;
    return result;
}

void AwakeRuntime::rearmTimer()
{
    if (m_hwnd == nullptr)
        return;

    if (m_timerActive) {
        ::KillTimer(m_hwnd, kTimerId);
        m_timerActive = false;
    }

    const std::optional<std::uint64_t> delay = m_controller.nextCheckDelayMs();
    if (!delay)
        return;

    // SetTimer 的上限约 49 天；更远的截止时间每天醒来一次重新安排。
    const std::uint64_t milliseconds = std::max<std::uint64_t>(1, std::min<std::uint64_t>(*delay, 86400000ull));
    if (::SetTimer(m_hwnd, kTimerId, static_cast<UINT>(milliseconds), nullptr) != 0)
        m_timerActive = true;
}

} // namespace awake
