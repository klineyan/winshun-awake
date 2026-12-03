#pragma once

#include "platform/AwakeRuntime.h"
#include "plugin/PluginSettings.h"
#include "plugin/ResultPresenter.h"

#include <winshun.h>

#include <string>

namespace awake {

class AwakePlugin final : public winshun::Plugin {
public:
    ~AwakePlugin() override;

protected:
    winshun::Items query(const winshun::Query& query) override;
    winshun::Json queryResult(const winshun::Query& query) override;
    winshun::Effects action(const winshun::ActionRequest& action) override;
    void settingsChanged(const winshun::Json& settings) override;
    void appearanceChanged() override;
    void initialized() override;
    void shuttingDown() override;
    std::string name() const override { return "awake"; }

private:
    Presentation presentText(const std::string& text) const;
    bool commandFromItem(const winshun::Json& item, RuntimeCommand& command, std::string& error) const;
    std::string successMessage(const RuntimeCommand& command, const Snapshot& snapshot, bool wasPassive) const;

    PluginSettings m_settings;
    AwakeRuntime m_runtime;
};

} // namespace awake
