#pragma once

#include <cstdint>

namespace awake {

// 可替换的时间来源。monotonicMs 必须计入睡眠经过的时间（GetTickCount64）。
class IClock {
public:
    virtual ~IClock() = default;
    virtual std::uint64_t monotonicMs() const = 0;
    virtual std::int64_t unixMs() const = 0;
};

} // namespace awake
