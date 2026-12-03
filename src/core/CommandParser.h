#pragma once

#include "core/AwakeTypes.h"
#include "core/LocalizedError.h"

#include <cstdint>
#include <string>

namespace awake {

enum class CommandKind {
    Status,
    StartIndefinite,
    StartTimed,
    StartUntil,
    Stop,
    ScreenOn,
    ScreenOff,
    Invalid,
};

struct ParsedCommand {
    CommandKind kind = CommandKind::Status;
    std::uint64_t durationMs = 0;
    std::int64_t deadlineUnixMs = 0;
    LocalizedError error; // kind == Invalid 时给用户看的原因

    ParsedCommand() = default;
    explicit ParsedCommand(CommandKind value) : kind(value) {}
};

// 解析关键字之后的文字。只解析，不改变任何状态。
ParsedCommand parseCommand(const std::string& text, std::int64_t nowUnixMs);

// 供测试与结果展示复用。
bool parseDuration(const std::string& text, std::uint64_t& outMs, LocalizedError& error);
bool parseDeadline(const std::string& text, std::int64_t nowUnixMs, std::int64_t& outUnixMs, LocalizedError& error);

} // namespace awake
