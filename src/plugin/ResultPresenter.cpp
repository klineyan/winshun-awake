#include "plugin/ResultPresenter.h"

#include "core/TimeUtil.h"
#include "plugin/ItemData.h"

#include <vector>

namespace awake {
namespace {

constexpr char kClockIcon[] = "glyph:U+E823";
constexpr char kScreenIcon[] = "glyph:U+E706";
constexpr char kStopIcon[] = "glyph:U+E711";
constexpr char kWarningIcon[] = "glyph:U+E7BA";

constexpr char kStatusId[] = "awake.status";
constexpr char kIndefiniteId[] = "awake.start.indefinite";
constexpr char kTimed30mId[] = "awake.start.30m";
constexpr char kTimed1hId[] = "awake.start.1h";
constexpr char kTimed2hId[] = "awake.start.2h";
constexpr char kScreenRowId[] = "awake.screen";
constexpr char kStopId[] = "awake.stop";
constexpr char kPreviewId[] = "awake.preview";
constexpr char kErrorId[] = "awake.error";

winshun::Action copyAction(const LocalizedText& tr)
{
    return winshun::Action{"copy", tr("复制当前状态", "Copy current status"), "Ctrl+Enter"};
}

winshun::Action executeAction(const std::string& title)
{
    return winshun::Action{"execute", title, "Enter"};
}

std::string deadlineSummary(const Snapshot& snapshot, std::int64_t nowUnixMs)
{
    if (snapshot.mode == AwakeMode::Until)
        return formatDateTime(unixMsToLocal(snapshot.deadlineUnixMs));
    if (snapshot.mode == AwakeMode::Timed)
        return formatDateTime(unixMsToLocal(nowUnixMs + static_cast<std::int64_t>(snapshot.remainingMs)));
    return {};
}

std::string statusTitle(const Snapshot& snapshot, const LocalizedText& tr)
{
    switch (snapshot.mode) {
    case AwakeMode::Passive:
        return tr("保持唤醒：已关闭", "Keep awake: Off");
    case AwakeMode::Indefinite:
        return tr("保持唤醒：无限期", "Keep awake: Indefinite");
    case AwakeMode::Timed:
        return tr("保持唤醒：剩余 ", "Time remaining: ") + formatDuration(snapshot.remainingMs, tr.chinese());
    case AwakeMode::Until:
        return tr("保持唤醒：到 ", "Keep awake until ") + formatDateTime(unixMsToLocal(snapshot.deadlineUnixMs))
               + tr("（剩余 ", " (") + formatDuration(snapshot.remainingMs, tr.chinese())
               + tr("）", " remaining)");
    }
    return tr("保持唤醒", "Keep awake");
}

std::string screenState(const Snapshot& snapshot, const LocalizedText& tr)
{
    return tr("屏幕常亮：", "Keep display on: ") + (snapshot.displayWanted ? tr("开", "On") : tr("关", "Off"));
}

std::string statusSubtitle(const Snapshot& snapshot, const LocalizedText& tr)
{
    std::string text;
    if (snapshot.mode == AwakeMode::Passive) {
        text = tr("系统按电源计划休眠；本插件没有申请保持唤醒", "Windows follows its power plan while Keep awake is off");
    } else {
        if (snapshot.mode == AwakeMode::Until)
            text = tr("到 ", "Until ") + formatDateTime(unixMsToLocal(snapshot.deadlineUnixMs)) + tr.separator();
        text += screenState(snapshot, tr);
        if (snapshot.displayWanted && !snapshot.sessionKnown)
            text += tr("；锁屏状态未知，屏幕常亮不可用", "; lock status is unknown, so the display request is unavailable");
        else if (snapshot.displayWanted && snapshot.locked)
            text += tr("；已锁屏，屏幕常亮暂时释放", "; display request paused while Windows is locked");
        else if (snapshot.displayWanted && !snapshot.displayActual)
            text += tr("；屏幕常亮未生效", "; display request did not take effect");
    }
    if (!snapshot.lastError.empty())
        text += tr("。上次操作失败：", ". Last error: ") + snapshot.lastError.text(tr.chinese());
    return text;
}

winshun::Json opData(const char* op)
{
    return winshun::Json::Object{{"op", op}};
}

winshun::Json timedData(std::uint64_t milliseconds)
{
    return winshun::Json::Object{{"op", opdata::kStartTimed}, {"ms", static_cast<double>(milliseconds)}};
}

winshun::Json untilData(std::int64_t unixMs)
{
    return winshun::Json::Object{{"op", opdata::kStartUntil}, {"epochMs", static_cast<double>(unixMs)}};
}

winshun::Json screenData(bool on)
{
    return winshun::Json::Object{{"op", opdata::kScreen}, {"on", on}};
}

winshun::Item makeStatusItem(const Snapshot& snapshot, const std::string& copyText, const LocalizedText& tr)
{
    return winshun::Item(kStatusId, statusTitle(snapshot, tr), statusSubtitle(snapshot, tr))
        .withIcon(kClockIcon)
        .withCopy(copyText)
        .withActions({copyAction(tr)});
}

std::string startReplaceNote(const Snapshot& snapshot, const LocalizedText& tr)
{
    return snapshot.active ? tr("；会替换当前的保活任务", "; replaces the current session") : "";
}

winshun::Item makeStartItem(const std::string& id, const std::string& title, const std::string& subtitle,
                            const std::string& actionTitle, winshun::Json data, const LocalizedText& tr)
{
    return winshun::Item(id, title, subtitle)
        .withIcon(kClockIcon)
        .withData(std::move(data))
        .withActions({executeAction(actionTitle), copyAction(tr)});
}

std::string futureTime(std::int64_t nowUnixMs, std::uint64_t milliseconds)
{
    const LocalDateTime target = unixMsToLocal(nowUnixMs + static_cast<std::int64_t>(milliseconds));
    return milliseconds >= 86400000ull ? formatDateTime(target) : formatTime(target);
}

} // namespace

std::string ResultPresenter::statusText(const Snapshot& snapshot, std::int64_t nowUnixMs) const
{
    const LocalizedText& tr = m_text;
    std::string text = statusTitle(snapshot, tr);
    text += "\n" + screenState(snapshot, tr);
    const std::string deadline = deadlineSummary(snapshot, nowUnixMs);
    if (!deadline.empty())
        text += tr("\n截止时间：", "\nEnds at: ") + deadline;
    text += tr("\n锁屏：", "\nLocked: ");
    text += !snapshot.sessionKnown ? tr("未知", "Unknown") : (snapshot.locked ? tr("是", "Yes") : tr("否", "No"));
    if (!snapshot.lastError.empty())
        text += tr("\n上次错误：", "\nLast error: ") + snapshot.lastError.text(tr.chinese());
    return text;
}

winshun::Items ResultPresenter::defaultItems(const Snapshot& snapshot, std::int64_t nowUnixMs) const
{
    const LocalizedText& tr = m_text;
    const std::string screen = screenState(snapshot, tr);
    const std::string replaceNote = startReplaceNote(snapshot, tr);
    const std::string start = tr("开始保活", "Start keeping awake");
    const std::string copyText = statusText(snapshot, nowUnixMs);
    winshun::Items items;
    items.push_back(makeStatusItem(snapshot, copyText, tr));

    if (snapshot.mode != AwakeMode::Indefinite) {
        items.push_back(
            makeStartItem(kIndefiniteId, tr("无限期保持唤醒", "Keep awake indefinitely"),
                          tr("一直保持，直到手动停止", "Runs until you stop it") + tr.separator() + screen + replaceNote,
                          start, opData(opdata::kStartIndefinite), tr));
    }

    const auto addPreset = [&](const char* id, std::string title, std::uint64_t milliseconds) {
        items.push_back(makeStartItem(id, title,
                                      tr("到 ", "Until ") + futureTime(nowUnixMs, milliseconds) + tr.separator()
                                          + screen + replaceNote,
                                      start, timedData(milliseconds), tr));
    };
    addPreset(kTimed30mId, tr("保持唤醒 30 分钟", "Keep awake for 30 minutes"), 30ull * 60 * 1000);
    addPreset(kTimed1hId, tr("保持唤醒 1 小时", "Keep awake for 1 hour"), 60ull * 60 * 1000);
    addPreset(kTimed2hId, tr("保持唤醒 2 小时", "Keep awake for 2 hours"), 120ull * 60 * 1000);

    const bool wantScreen = !snapshot.displayWanted;
    const std::string screenTitle = wantScreen ? tr("开启屏幕常亮", "Keep display on")
                                               : tr("关闭屏幕常亮", "Allow display to turn off");
    winshun::Item screenRow = makeStartItem(
        kScreenRowId, screenTitle,
        wantScreen ? (snapshot.active ? tr("保活期间屏幕不关闭；倒计时不变", "Keeps the display on without resetting the timer")
                                      : tr("只记住选项，不会开始保活；开始保活后屏幕不关闭",
                                           "Keeps the display on the next time you start a session"))
                   : tr("保活期间仍可关屏；系统保持唤醒不变", "The system can stay awake while the display turns off"),
        screenTitle, screenData(wantScreen), tr);
    screenRow.icon = kScreenIcon;
    if (!snapshot.sessionKnown)
        screenRow.invalid();
    items.push_back(std::move(screenRow));

    if (snapshot.active) {
        items.push_back(winshun::Item(kStopId, tr("停止保持唤醒", "Stop keeping awake"),
                                     tr("释放本插件的电源请求；其他程序的保活不受影响",
                                        "Releases this plugin's power request. Other apps can still keep Windows awake"))
                            .withIcon(kStopIcon)
                            .withData(opData(opdata::kStop))
                            .withActions({executeAction(tr("停止保活", "Stop keeping awake")), copyAction(tr)}));
    }
    return items;
}

Presentation ResultPresenter::present(const Snapshot& snapshot, const ParsedCommand& parsed,
                                      std::int64_t nowUnixMs) const
{
    const LocalizedText& tr = m_text;
    Presentation result;
    // 只在状态列表上自动刷新；预览列表不刷新，避免动作后又被旧文字重新查成预览。
    result.rerunSeconds = parsed.kind == CommandKind::Status && snapshot.active ? 1 : 0;

    if (parsed.kind == CommandKind::Status) {
        result.items = defaultItems(snapshot, nowUnixMs);
        return result;
    }

    result.items.push_back(makeStatusItem(snapshot, statusText(snapshot, nowUnixMs), tr));

    if (parsed.kind == CommandKind::Invalid) {
        const std::string& error = parsed.error.text(tr.chinese());
        result.items.push_back(
            winshun::Item(kErrorId, tr("无法执行：", "Cannot run: ") + error,
                          tr("示例：awake 30m、awake 1h30m、awake until 18:30",
                             "Examples: awake 30m, awake 1h30m, awake until 18:30"))
                .withIcon(kWarningIcon)
                .withCopy(error)
                .invalid());
        return result;
    }

    const std::string start = tr("开始保活", "Start keeping awake");
    const std::string startHint = tr("按 Enter 开始", "Press Enter to start") + tr.separator()
                                  + screenState(snapshot, tr) + startReplaceNote(snapshot, tr);
    switch (parsed.kind) {
    case CommandKind::StartIndefinite:
        result.items.push_back(makeStartItem(
            kPreviewId, tr("无限期保持唤醒", "Keep awake indefinitely"), startHint,
            start, opData(opdata::kStartIndefinite), tr));
        break;
    case CommandKind::StartTimed:
        result.items.push_back(makeStartItem(
            kPreviewId, tr("保持唤醒 ", "Keep awake for ") + formatDuration(parsed.durationMs, tr.chinese()),
            tr("到 ", "Until ") + futureTime(nowUnixMs, parsed.durationMs) + tr.separator() + startHint,
            start, timedData(parsed.durationMs), tr));
        break;
    case CommandKind::StartUntil:
        result.items.push_back(makeStartItem(
            kPreviewId, tr("保持唤醒到 ", "Keep awake until ") + formatDateTime(unixMsToLocal(parsed.deadlineUnixMs)),
            tr("剩余 ", "Time remaining: ")
                + formatDuration(static_cast<std::uint64_t>(parsed.deadlineUnixMs - nowUnixMs), tr.chinese())
                + tr.separator() + startHint,
            start, untilData(parsed.deadlineUnixMs), tr));
        break;
    case CommandKind::Stop:
        result.items.push_back(
            winshun::Item(kPreviewId, tr("停止保持唤醒", "Stop keeping awake"),
                          snapshot.active ? tr("按 Enter 释放本插件的电源请求；其他程序的保活不受影响",
                                               "Press Enter to release this plugin's power request")
                                          : tr("当前已关闭；按 Enter 刷新状态",
                                               "Keep awake is already off. Press Enter to refresh"))
                .withIcon(kStopIcon)
                .withData(opData(opdata::kStop))
                .withActions({executeAction(tr("停止保活", "Stop keeping awake")), copyAction(tr)}));
        break;
    case CommandKind::ScreenOn:
        result.items.push_back(makeStartItem(
            kPreviewId, tr("开启屏幕常亮", "Keep display on"),
            snapshot.active ? tr("按 Enter 开启；保活期间屏幕不关闭，倒计时不变",
                                 "Press Enter to keep the display on without resetting the timer")
                            : tr("按 Enter 记住这个选项；不会开始保活",
                                 "Press Enter to save this option for the next session"),
            tr("开启屏幕常亮", "Keep display on"), screenData(true), tr)
                               .withIcon(kScreenIcon));
        break;
    case CommandKind::ScreenOff:
        result.items.push_back(makeStartItem(
            kPreviewId, tr("关闭屏幕常亮", "Allow display to turn off"),
            snapshot.active ? tr("按 Enter 关闭；系统保持唤醒不受影响，倒计时不变",
                                 "Press Enter to let the display turn off without resetting the timer")
                            : tr("按 Enter 记住这个选项；不会开始保活",
                                 "Press Enter to save this option for the next session"),
            tr("关闭屏幕常亮", "Allow display to turn off"), screenData(false), tr)
                               .withIcon(kScreenIcon));
        break;
    case CommandKind::Status:
    case CommandKind::Invalid:
        break;
    }
    return result;
}

} // namespace awake
