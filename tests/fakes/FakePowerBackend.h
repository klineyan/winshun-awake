#pragma once

#include "core/IPowerBackend.h"

#include <vector>

namespace awake::test {

class FakePowerBackend final : public IPowerBackend {
public:
    bool failApply = false;
    bool failClear = false;
    int applyCalls = 0;
    int clearCalls = 0;
    bool applied = false;
    bool lastDisplay = false;
    std::vector<bool> displayHistory;

    bool apply(bool displayRequired, std::string& error) override
    {
        ++applyCalls;
        lastDisplay = displayRequired;
        displayHistory.push_back(displayRequired);
        if (failApply) {
            error = "模拟设置失败";
            return false;
        }
        applied = true;
        return true;
    }

    bool clear(std::string& error) override
    {
        ++clearCalls;
        if (failClear) {
            error = "模拟释放失败";
            return false;
        }
        applied = false;
        lastDisplay = false;
        return true;
    }
};

} // namespace awake::test
