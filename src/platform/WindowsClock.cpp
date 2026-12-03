#include "platform/WindowsClock.h"

#include "core/TimeUtil.h"

#include <windows.h>

namespace awake {

std::uint64_t WindowsClock::monotonicMs() const
{
    // GetTickCount64 包含睡眠经过的时间；std::chrono::steady_clock 在部分机器上不包含。
    return ::GetTickCount64();
}

std::int64_t WindowsClock::unixMs() const
{
    return systemNowMs();
}

} // namespace awake
