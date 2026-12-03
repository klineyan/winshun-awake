#pragma once

#include <windows.h>

namespace awake {

// 锁屏/解锁监听。注册失败时 available() 为 false：屏幕常亮降级为系统保活。
class SessionMonitor {
public:
    bool initialize(HWND window);
    void shutdown();

    bool available() const { return m_available; }
    bool locked() const { return m_locked; }
    bool registered() const { return m_registered; }

    // 处理 WM_WTSSESSION_CHANGE；返回锁屏状态是否变化。
    bool handleMessage(UINT message, WPARAM wParam);
    // 睡眠恢复后重新查询；返回锁屏状态是否变化。
    bool refresh();

private:
    HWND m_window = nullptr;
    bool m_registered = false;
    bool m_available = false;
    bool m_locked = false;
};

} // namespace awake
