#include "core/AwakeController.h"

#include "core/IClock.h"
#include "core/IPowerBackend.h"

namespace awake {
namespace {

LocalizedError powerError(const char* zh, const char* en, const std::string& detail)
{
    return {std::string(zh) + detail, std::string(en) + detail};
}

} // namespace

AwakeController::AwakeController(IClock& clock, IPowerBackend& power, bool displayDefault)
    : m_clock(clock)
    , m_power(power)
    , m_displayWanted(displayDefault)
{
}

bool AwakeController::wantDisplayNow() const
{
    // 锁屏状态不可判断时不碰屏幕，避免锁屏期间意外保持亮屏。
    return m_displayWanted && m_sessionKnown && !m_locked;
}

ApplyResult AwakeController::applyCurrent()
{
    std::string detail;
    if (!m_power.apply(wantDisplayNow(), detail)) {
        m_lastError = powerError("设置保持唤醒失败：", "Could not update the keep-awake request: ", detail);
        ++m_version;
        return failure(m_lastError);
    }
    m_active = true;
    m_displayActual = wantDisplayNow();
    m_lastError = {};
    ++m_version;
    return success();
}

ApplyResult AwakeController::beginMode(AwakeMode mode)
{
    std::string detail;
    if (!m_power.apply(wantDisplayNow(), detail)) {
        m_lastError = powerError("开始保持唤醒失败：", "Could not start keeping the system awake: ", detail);
        ++m_version;
        return failure(m_lastError);
    }

    m_mode = mode;
    m_active = true;
    m_displayActual = wantDisplayNow();
    m_retryAtMonotonic = 0;
    m_lastError = {};
    ++m_version;
    return success();
}

ApplyResult AwakeController::startIndefinite()
{
    const ApplyResult result = beginMode(AwakeMode::Indefinite);
    if (result.ok)
        m_deadline.clear();
    return result;
}

ApplyResult AwakeController::startTimed(std::uint64_t durationMs)
{
    if (durationMs == 0) {
        m_lastError = {"时长必须大于 0", "The duration must be greater than zero"};
        ++m_version;
        return failure(m_lastError);
    }
    if (durationMs > kMaxDurationMs) {
        m_lastError = {"一次最多 365 天；更久请用 awake on", "The maximum duration is 365 days. Use awake on for longer"};
        ++m_version;
        return failure(m_lastError);
    }

    const ApplyResult result = beginMode(AwakeMode::Timed);
    if (result.ok)
        m_deadline.setDuration(m_clock.monotonicMs(), durationMs);
    return result;
}

ApplyResult AwakeController::startUntil(std::int64_t deadlineUnixMs)
{
    if (deadlineUnixMs <= m_clock.unixMs()) {
        m_lastError = {"指定的时间已经过了", "The specified time has already passed"};
        ++m_version;
        return failure(m_lastError);
    }

    const ApplyResult result = beginMode(AwakeMode::Until);
    if (result.ok)
        m_deadline.setInstant(deadlineUnixMs);
    return result;
}

ApplyResult AwakeController::stop()
{
    if (!m_active && m_mode == AwakeMode::Passive)
        return success();

    std::string detail;
    if (!m_power.clear(detail)) {
        // 释放失败时不能显示成已停止。
        m_lastError = powerError("停止保持唤醒失败：", "Could not stop keeping the system awake: ", detail);
        ++m_version;
        return failure(m_lastError);
    }

    resetToPassive();
    m_lastError = {};
    ++m_version;
    return success();
}

ApplyResult AwakeController::setDisplay(bool on)
{
    m_displayChosen = true;
    if (m_displayWanted == on && !m_active)
        return success();

    m_displayWanted = on;
    if (!m_active) {
        // 关闭状态只记住选项，不自动开始保活。
        m_lastError = {};
        ++m_version;
        return success();
    }

    std::string detail;
    if (!m_power.apply(wantDisplayNow(), detail)) {
        m_lastError = on ? powerError("开启屏幕常亮失败：", "Could not turn on Keep display on: ", detail)
                         : powerError("关闭屏幕常亮失败：", "Could not turn off Keep display on: ", detail);
        ++m_version;
        return failure(m_lastError);
    }
    m_displayActual = wantDisplayNow();
    m_lastError = {};
    ++m_version;
    return success();
}

void AwakeController::setDisplayDefault(bool on)
{
    if (m_mode != AwakeMode::Passive || m_displayChosen || m_displayWanted == on)
        return;
    m_displayWanted = on;
    ++m_version;
}

void AwakeController::setSessionState(bool known, bool locked)
{
    const bool changed = m_sessionKnown != known || m_locked != (known && locked);
    m_sessionKnown = known;
    m_locked = known && locked;
    if (!changed)
        return;
    ++m_version;
    if (m_active)
        applyCurrent();
}

void AwakeController::onLockChanged(bool locked)
{
    if (!m_sessionKnown || m_locked == locked)
        return;
    m_locked = locked;
    ++m_version;
    if (m_active)
        applyCurrent();
}

void AwakeController::onResume()
{
    if (m_deadline.expired(m_clock.monotonicMs(), m_clock.unixMs())) {
        expire();
        return;
    }
    if (m_active)
        applyCurrent();
}

void AwakeController::onSystemTimeChanged()
{
    // 只有 Until 依赖系统时间；改时间后重新判断是否已经到期。
    if (m_mode == AwakeMode::Until && m_deadline.expired(m_clock.monotonicMs(), m_clock.unixMs()))
        expire();
}

void AwakeController::onTimer()
{
    const std::uint64_t now = m_clock.monotonicMs();
    if (m_retryAtMonotonic != 0 && now >= m_retryAtMonotonic) {
        expire();
        return;
    }
    if (m_deadline.expired(now, m_clock.unixMs()))
        expire();
}

ApplyResult AwakeController::expire()
{
    std::string detail;
    if (!m_power.clear(detail)) {
        // 到期但释放失败：保留模式并稍后重试，不谎报已停止。
        m_lastError = powerError("到期后释放保持唤醒失败：", "Could not release the expired keep-awake request: ", detail);
        m_retryAtMonotonic = m_clock.monotonicMs() + 5000;
        ++m_version;
        return failure(m_lastError);
    }

    resetToPassive();
    m_lastError = {};
    ++m_version;
    return success();
}

void AwakeController::resetToPassive()
{
    m_mode = AwakeMode::Passive;
    m_deadline.clear();
    m_active = false;
    m_displayActual = false;
    m_retryAtMonotonic = 0;
}

Snapshot AwakeController::snapshot() const
{
    Snapshot result;
    result.mode = m_mode;
    result.displayWanted = m_displayWanted;
    result.displayActual = m_displayActual;
    result.active = m_active;
    result.locked = m_locked;
    result.sessionKnown = m_sessionKnown;
    result.hasDeadline = m_deadline.hasDeadline();
    result.remainingMs = m_deadline.remainingMs(m_clock.monotonicMs(), m_clock.unixMs());
    if (m_deadline.kind() == DeadlinePolicy::Kind::Instant)
        result.deadlineUnixMs = m_deadline.instantUnixMs();
    result.lastError = m_lastError;
    result.version = m_version;
    return result;
}

std::optional<std::uint64_t> AwakeController::nextCheckDelayMs() const
{
    const std::uint64_t now = m_clock.monotonicMs();
    if (m_retryAtMonotonic != 0)
        return now >= m_retryAtMonotonic ? 0 : m_retryAtMonotonic - now;
    return m_deadline.nextCheckInMs(now, m_clock.unixMs());
}

} // namespace awake
