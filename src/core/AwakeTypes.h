#pragma once

#include "core/LocalizedError.h"

#include <cstdint>
#include <utility>

namespace awake {

// 一次最多 365 天；更久请用无限期。
constexpr std::uint64_t kMaxDurationMs = 365ull * 24 * 60 * 60 * 1000;

enum class AwakeMode {
    Passive,    // 没有本插件的请求
    Indefinite, // 一直保持
    Timed,      // 指定时长
    Until,      // 指定截止时间
};

// 查询线程只读取这份快照；它由保活线程在每次状态变化后发布。
struct Snapshot {
    AwakeMode mode = AwakeMode::Passive;
    bool displayWanted = false; // 用户希望屏幕常亮
    bool displayActual = false; // 最后一次成功申请的屏幕常亮
    bool active = false;        // 系统保持唤醒请求是否已确认
    bool locked = false;        // 当前会话是否锁屏
    bool sessionKnown = false;  // 锁屏状态是否可判断
    bool hasDeadline = false;
    std::uint64_t remainingMs = 0;
    std::int64_t deadlineUnixMs = 0; // 仅 Until 模式有值
    LocalizedError lastError;
    std::uint64_t version = 0;
};

struct ApplyResult {
    bool ok = false;
    LocalizedError error;
};

inline ApplyResult success()
{
    return ApplyResult{true, {}};
}

inline ApplyResult failure(LocalizedError error)
{
    return ApplyResult{false, std::move(error)};
}

} // namespace awake
