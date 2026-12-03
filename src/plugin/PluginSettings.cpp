#include "plugin/PluginSettings.h"

namespace awake {

PluginSettings readSettings(const winshun::Json& settings)
{
    PluginSettings result;
    const winshun::Json& value = settings["displayDefault"];
    if (value.isBool())
        result.displayDefault = value.toBool();
    return result;
}

} // namespace awake
