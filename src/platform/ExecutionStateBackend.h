#pragma once

#include "core/IPowerBackend.h"

namespace awake {

// 唯一调用 SetThreadExecutionState 的实现。只能在保活线程使用。
class ExecutionStateBackend final : public IPowerBackend {
public:
    bool apply(bool displayRequired, std::string& error) override;
    bool clear(std::string& error) override;
};

} // namespace awake
