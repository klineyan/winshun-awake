#pragma once

#include "core/AwakeTypes.h"
#include "core/DeadlinePolicy.h"

#include <cstdint>
#include <optional>

namespace awake {

class IClock;
class IPowerBackend;

// 四种模式的领域状态机。只能由保活线程调用；查询线程读取 snapshot() 的副本。
class AwakeController {
public:
    AwakeController(IClock& clock, IPowerBackend& power, bool displayDefault);

    ApplyResult startIndefinite();
    ApplyResult startTimed(std::uint64_t durationMs);
    ApplyResult startUntil(std::int64_t deadlineUnixMs);
    ApplyResult stop();

    // 只改屏幕选项；关闭状态下不会启动保活，也不会重置现有倒计时。
    ApplyResult setDisplay(bool on);
    void setDisplayDefault(bool on);

    // 锁屏状态。known=false 时屏幕常亮不可用，只保持系统唤醒。
    void setSessionState(bool known, bool locked);
    void onLockChanged(bool locked);
    void onResume();
    void onSystemTimeChanged();
    void onTimer();

    Snapshot snapshot() const;
    std::optional<std::uint64_t> nextCheckDelayMs() const;

private:
    ApplyResult beginMode(AwakeMode mode);
    ApplyResult applyCurrent();
    ApplyResult expire();
    void resetToPassive();
    bool wantDisplayNow() const;

    IClock& m_clock;
    IPowerBackend& m_power;

    AwakeMode m_mode = AwakeMode::Passive;
    DeadlinePolicy m_deadline;
    bool m_displayWanted = false;
    bool m_displayChosen = false;
    bool m_displayActual = false;
    bool m_active = false;
    bool m_locked = false;
    bool m_sessionKnown = false;
    std::uint64_t m_retryAtMonotonic = 0;
    LocalizedError m_lastError;
    std::uint64_t m_version = 0;
};

} // namespace awake
