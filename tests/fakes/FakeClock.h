#pragma once

#include "core/IClock.h"

#include <cstdint>

namespace awake::test {

class FakeClock final : public IClock {
public:
    std::uint64_t monotonic = 1000;
    std::int64_t unix = 1700000000000;

    std::uint64_t monotonicMs() const override { return monotonic; }
    std::int64_t unixMs() const override { return unix; }

    void advance(std::uint64_t milliseconds)
    {
        monotonic += milliseconds;
        unix += static_cast<std::int64_t>(milliseconds);
    }
};

} // namespace awake::test
