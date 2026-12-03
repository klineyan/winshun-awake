#pragma once

#include "core/AwakeTypes.h"
#include "core/CommandParser.h"
#include "plugin/LocalizedText.h"

#include <winshun.h>

#include <cstdint>
#include <string>

namespace awake {

struct Presentation {
    winshun::Items items;
    int rerunSeconds = 0;
};

// 把快照和解析结果转成结果行。不修改任何状态。
class ResultPresenter {
public:
    explicit ResultPresenter(bool chinese) : m_text(chinese) {}

    Presentation present(const Snapshot& snapshot, const ParsedCommand& parsed, std::int64_t nowUnixMs) const;

    // 默认列表（状态 + 预设 + 屏幕选项 + 停止），动作完成后原地替换用。
    winshun::Items defaultItems(const Snapshot& snapshot, std::int64_t nowUnixMs) const;

    std::string statusText(const Snapshot& snapshot, std::int64_t nowUnixMs) const;

private:
    LocalizedText m_text;
};

} // namespace awake
