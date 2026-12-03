#pragma once

#include <winshun.h>

namespace awake {

struct PluginSettings {
    // 还没有手动选过屏幕选项时，用这个默认值。
    bool displayDefault = false;
};

PluginSettings readSettings(const winshun::Json& settings);

} // namespace awake
