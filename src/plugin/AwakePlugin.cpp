#include "plugin/AwakePlugin.h"

#include "core/CommandParser.h"
#include "core/TimeUtil.h"
#include "plugin/ItemData.h"

#include <cstdint>

namespace awake {

AwakePlugin::~AwakePlugin()
{
    m_runtime.stop();
}

void AwakePlugin::initialized()
{
    const LocalizedText tr(chinese());
    m_settings = readSettings(settings());
    m_runtime.setChangeNotifier([this] { refresh(); });
    if (m_runtime.start(m_settings.displayDefault))
        log("info", tr("保持唤醒后台线程已启动", "Keep-awake worker started"));
    else
        log("warn", tr("保持唤醒后台线程启动失败：", "Could not start the keep-awake worker: ")
                        + m_runtime.startError().text(tr.chinese()));
}

Presentation AwakePlugin::presentText(const std::string& text) const
{
    const std::int64_t now = systemNowMs();
    Snapshot snapshot = m_runtime.snapshot();
    if (!m_runtime.ready())
        snapshot.lastError = m_runtime.startError();
    const ParsedCommand parsed = parseCommand(text, now);
    return ResultPresenter(chinese()).present(snapshot, parsed, now);
}

winshun::Items AwakePlugin::query(const winshun::Query& request)
{
    return presentText(request.text).items;
}

winshun::Json AwakePlugin::queryResult(const winshun::Query& request)
{
    const Presentation presentation = presentText(request.text);
    return winshun::Json(winshun::Json::Object{
        {"items", winshun::itemsJson(presentation.items)},
        {"rerun", presentation.rerunSeconds},
        {"cache", 0},
    });
}

bool AwakePlugin::commandFromItem(const winshun::Json& item, RuntimeCommand& command, std::string& error) const
{
    const LocalizedText tr(chinese());
    const std::string staleResult = tr("这条结果已经过期，请重新输入关键字",
                                       "This result has expired. Enter the keyword again");
    const winshun::Json& data = item["data"];
    if (!data.isObject()) {
        error = staleResult;
        return false;
    }

    const std::string op = data["op"].toString();
    if (op == opdata::kStartIndefinite) {
        command.op = RuntimeOp::StartIndefinite;
        return true;
    }
    if (op == opdata::kStartTimed) {
        if (!data["ms"].isNumber()) {
            error = staleResult;
            return false;
        }
        const double milliseconds = data["ms"].toNumber();
        if (!(milliseconds >= 1.0) || milliseconds > static_cast<double>(kMaxDurationMs)) {
            error = tr("时长无效；一次最多 365 天", "Invalid duration. The maximum is 365 days");
            return false;
        }
        command.op = RuntimeOp::StartTimed;
        command.durationMs = static_cast<std::uint64_t>(milliseconds);
        return true;
    }
    if (op == opdata::kStartUntil) {
        if (!data["epochMs"].isNumber()) {
            error = staleResult;
            return false;
        }
        const std::int64_t deadline = static_cast<std::int64_t>(data["epochMs"].toNumber());
        if (deadline <= systemNowMs()) {
            error = tr("这个截止时间已经过了，请重新输入", "The deadline has passed. Enter a new time");
            return false;
        }
        command.op = RuntimeOp::StartUntil;
        command.deadlineUnixMs = deadline;
        return true;
    }
    if (op == opdata::kStop) {
        command.op = RuntimeOp::Stop;
        return true;
    }
    if (op == opdata::kScreen) {
        if (!data["on"].isBool()) {
            error = staleResult;
            return false;
        }
        command.op = data["on"].toBool() ? RuntimeOp::ScreenOn : RuntimeOp::ScreenOff;
        return true;
    }

    error = staleResult;
    return false;
}

std::string AwakePlugin::successMessage(const RuntimeCommand& command, const Snapshot& snapshot,
                                        bool wasPassive) const
{
    const LocalizedText tr(chinese());
    std::string message;
    switch (command.op) {
    case RuntimeOp::StartIndefinite:
        message = tr("已开始保持唤醒", "Keep awake started");
        break;
    case RuntimeOp::StartTimed:
        message = tr("保持唤醒 ", "Keeping awake for ") + formatDuration(command.durationMs, tr.chinese())
                  + tr("，到 ", ", until ")
                  + formatTime(unixMsToLocal(systemNowMs() + static_cast<std::int64_t>(command.durationMs)));
        break;
    case RuntimeOp::StartUntil:
        message = tr("保持唤醒到 ", "Keeping awake until ") + formatDateTime(unixMsToLocal(command.deadlineUnixMs));
        break;
    case RuntimeOp::Stop:
        message = wasPassive ? tr("保持唤醒已经关闭", "Keep awake is already off")
                             : tr("已停止保持唤醒", "Keep awake stopped");
        break;
    case RuntimeOp::ScreenOn:
        message = tr("屏幕常亮选项已开启", "Keep display on enabled");
        break;
    case RuntimeOp::ScreenOff:
        message = tr("屏幕常亮选项已关闭", "Keep display on disabled");
        break;
    case RuntimeOp::SetDisplayDefault:
        message = tr("设置已更新", "Settings updated");
        break;
    }

    if (snapshot.active && snapshot.displayWanted && !snapshot.displayActual) {
        if (!snapshot.sessionKnown)
            message += tr("；锁屏状态未知，屏幕常亮不可用", ". Lock status is unknown, so the display request is unavailable");
        else if (snapshot.locked)
            message += tr("；已锁屏，屏幕常亮暂时释放", ". The display request is paused while Windows is locked");
        else
            message += tr("；屏幕常亮未生效", ". The display request did not take effect");
    }
    return message;
}

winshun::Effects AwakePlugin::action(const winshun::ActionRequest& request)
{
    const LocalizedText tr(chinese());
    const ResultPresenter presenter(tr.chinese());
    const std::string actionId = request.action.empty() ? "default" : request.action;
    Snapshot before = m_runtime.snapshot();
    if (!m_runtime.ready())
        before.lastError = m_runtime.startError();

    if (actionId == "copy" || actionId == "default") {
        return {winshun::effect::copy(presenter.statusText(before, systemNowMs())),
                winshun::effect::notify(tr("已复制当前状态", "Current status copied"))};
    }

    if (actionId != "execute") {
        return {winshun::effect::notify(tr("未知操作：", "Unknown action: ") + actionId)};
    }

    RuntimeCommand command;
    std::string error;
    if (!commandFromItem(request.item, command, error)) {
        return {winshun::effect::notify(error), winshun::effect::keep(),
                winshun::effect::replace(presenter.defaultItems(before, systemNowMs()))};
    }

    const bool wasPassive = before.mode == AwakeMode::Passive;
    const RuntimeResult result = m_runtime.execute(command);
    const std::int64_t after = systemNowMs();
    winshun::Items items = presenter.defaultItems(result.snapshot, after);

    if (!result.ok) {
        const std::string message = result.error.empty() ? tr("操作失败", "The action failed")
                                                         : result.error.text(tr.chinese());
        log("warn", tr("动作失败：", "Action failed: ") + message);
        return {winshun::effect::notify(message), winshun::effect::keep(),
                winshun::effect::replace(items)};
    }

    const std::string message = successMessage(command, result.snapshot, wasPassive);
    log("info", tr("动作完成：", "Action completed: ") + message);
    return {winshun::effect::notify(message),
            winshun::effect::keep(), winshun::effect::replace(items)};
}

void AwakePlugin::settingsChanged(const winshun::Json& settings)
{
    m_settings = readSettings(settings);
    RuntimeCommand command;
    command.op = RuntimeOp::SetDisplayDefault;
    command.boolValue = m_settings.displayDefault;
    const RuntimeResult result = m_runtime.execute(command, 500);
    if (!result.ok) {
        const LocalizedText tr(chinese());
        log("warn", tr("同步屏幕常亮默认值失败：", "Could not sync the display default: ")
                        + result.error.text(tr.chinese()));
    }
}

void AwakePlugin::appearanceChanged()
{
    refresh();
}

void AwakePlugin::shuttingDown()
{
    m_runtime.stop();
}

} // namespace awake
