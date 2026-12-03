#include "platform/SessionMonitor.h"

#include <optional>
#include <wtsapi32.h>

namespace awake {
namespace {

// 查询当前会话是否锁屏。失败时返回 nullopt。
// 注意：WTS_SESSIONSTATE_LOCK / UNLOCK 的实际取值与字面相反（LOCK = 0）。
std::optional<bool> queryLockedState()
{
    LPWSTR buffer = nullptr;
    DWORD bytes = 0;
    if (!::WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfoEx, &buffer, &bytes))
        return std::nullopt;

    std::optional<bool> result;
    if (buffer != nullptr && bytes >= sizeof(WTSINFOEXW)) {
        const auto* info = reinterpret_cast<const WTSINFOEXW*>(buffer);
        if (info->Level == 1)
            result = info->Data.WTSInfoExLevel1.SessionFlags == WTS_SESSIONSTATE_LOCK;
    }
    ::WTSFreeMemory(buffer);
    return result;
}

} // namespace

bool SessionMonitor::initialize(HWND window)
{
    m_window = window;
    m_registered = ::WTSRegisterSessionNotification(window, NOTIFY_FOR_THIS_SESSION) != FALSE;

    if (!m_registered)
        return false;

    if (const std::optional<bool> state = queryLockedState()) {
        m_available = true;
        m_locked = *state;
    }
    return m_available;
}

void SessionMonitor::shutdown()
{
    if (m_registered && m_window != nullptr)
        ::WTSUnRegisterSessionNotification(m_window);
    m_registered = false;
    m_available = false;
    m_window = nullptr;
}

bool SessionMonitor::handleMessage(UINT message, WPARAM wParam)
{
    if (message != WM_WTSSESSION_CHANGE || !m_registered)
        return false;

    bool locked = false;
    if (wParam == WTS_SESSION_LOCK)
        locked = true;
    else if (wParam == WTS_SESSION_UNLOCK)
        locked = false;
    else
        return false;

    // 第一条锁屏/解锁通知也能确立当前状态。
    const bool changed = !m_available || m_locked != locked;
    m_available = true;
    m_locked = locked;
    return changed;
}

bool SessionMonitor::refresh()
{
    if (!m_registered)
        return false;
    const std::optional<bool> state = queryLockedState();
    if (!state)
        return false; // 暂时查不到就保留最后确认的状态
    const bool changed = !m_available || m_locked != *state;
    m_available = true;
    m_locked = *state;
    return changed;
}

} // namespace awake
