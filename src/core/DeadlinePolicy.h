#pragma once

#include <cstdint>
#include <optional>

namespace awake {

// 计时规则：Timed 使用单调时钟（不受改系统时间影响，包含睡眠时间）；
// Until 使用 UTC 绝对时间（改系统时间后按新时间判断）。
class DeadlinePolicy {
public:
    enum class Kind { None, Duration, Instant };

    void clear();
    void setDuration(std::uint64_t nowMonotonicMs, std::uint64_t durationMs);
    void setInstant(std::int64_t dueUnixMs);

    Kind kind() const { return m_kind; }
    bool hasDeadline() const { return m_kind != Kind::None; }

    bool expired(std::uint64_t nowMonotonicMs, std::int64_t nowUnixMs) const;
    std::uint64_t remainingMs(std::uint64_t nowMonotonicMs, std::int64_t nowUnixMs) const;

    // 下一次需要检查的时间（毫秒）；没有截止时间时为 nullopt。
    std::optional<std::uint64_t> nextCheckInMs(std::uint64_t nowMonotonicMs, std::int64_t nowUnixMs) const;

    std::int64_t instantUnixMs() const { return m_dueUnixMs; }
    std::uint64_t durationDueMonotonicMs() const { return m_dueMonotonicMs; }

private:
    Kind m_kind = Kind::None;
    std::uint64_t m_dueMonotonicMs = 0;
    std::int64_t m_dueUnixMs = 0;
};

} // namespace awake
