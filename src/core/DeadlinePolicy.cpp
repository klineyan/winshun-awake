#include "core/DeadlinePolicy.h"

namespace awake {

void DeadlinePolicy::clear()
{
    m_kind = Kind::None;
    m_dueMonotonicMs = 0;
    m_dueUnixMs = 0;
}

void DeadlinePolicy::setDuration(std::uint64_t nowMonotonicMs, std::uint64_t durationMs)
{
    m_kind = Kind::Duration;
    m_dueMonotonicMs = nowMonotonicMs + durationMs;
    m_dueUnixMs = 0;
}

void DeadlinePolicy::setInstant(std::int64_t dueUnixMs)
{
    m_kind = Kind::Instant;
    m_dueUnixMs = dueUnixMs;
    m_dueMonotonicMs = 0;
}

bool DeadlinePolicy::expired(std::uint64_t nowMonotonicMs, std::int64_t nowUnixMs) const
{
    switch (m_kind) {
    case Kind::Duration:
        return nowMonotonicMs >= m_dueMonotonicMs;
    case Kind::Instant:
        return nowUnixMs >= m_dueUnixMs;
    case Kind::None:
        return false;
    }
    return false;
}

std::uint64_t DeadlinePolicy::remainingMs(std::uint64_t nowMonotonicMs, std::int64_t nowUnixMs) const
{
    switch (m_kind) {
    case Kind::Duration:
        return nowMonotonicMs >= m_dueMonotonicMs ? 0 : m_dueMonotonicMs - nowMonotonicMs;
    case Kind::Instant:
        return nowUnixMs >= m_dueUnixMs ? 0 : static_cast<std::uint64_t>(m_dueUnixMs - nowUnixMs);
    case Kind::None:
        return 0;
    }
    return 0;
}

std::optional<std::uint64_t> DeadlinePolicy::nextCheckInMs(std::uint64_t nowMonotonicMs, std::int64_t nowUnixMs) const
{
    if (!hasDeadline())
        return std::nullopt;
    return remainingMs(nowMonotonicMs, nowUnixMs);
}

} // namespace awake
