#pragma once

#include "core/IClock.h"

namespace awake {

class WindowsClock final : public IClock {
public:
    std::uint64_t monotonicMs() const override;
    std::int64_t unixMs() const override;
};

} // namespace awake
