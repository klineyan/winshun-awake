#include "core/CommandParser.h"

#include "core/TimeUtil.h"

#include <cctype>
#include <cstdio>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace awake {
namespace {

std::string normalize(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    bool pendingSpace = false;
    bool started = false;
    for (unsigned char c : text) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            pendingSpace = started;
            continue;
        }
        if (pendingSpace) {
            out += ' ';
            pendingSpace = false;
        }
        if (c >= 'A' && c <= 'Z')
            c = static_cast<unsigned char>(c - 'A' + 'a');
        out += static_cast<char>(c);
        started = true;
    }
    return out;
}

bool startsWith(const std::string& text, std::string_view prefix)
{
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix.data(), prefix.size()) == 0;
}

bool hasAnyPrefix(const std::string& text, std::initializer_list<std::string_view> prefixes)
{
    for (std::string_view prefix : prefixes) {
        if (startsWith(text, prefix))
            return true;
    }
    return false;
}

bool allDigits(const std::string& text)
{
    if (text.empty())
        return false;
    for (unsigned char c : text) {
        if (c < '0' || c > '9')
            return false;
    }
    return true;
}

struct Unit {
    std::string_view text;
    std::uint64_t milliseconds;
};

const Unit kUnits[] = {
    {"days", 86400000ull},    {"day", 86400000ull},     {"d", 86400000ull},      {"天", 86400000ull},
    {"hours", 3600000ull},    {"hour", 3600000ull},     {"hrs", 3600000ull},     {"hr", 3600000ull},
    {"h", 3600000ull},        {"小时", 3600000ull},     {"时", 3600000ull},      {"minutes", 60000ull},
    {"minute", 60000ull},     {"mins", 60000ull},       {"min", 60000ull},       {"m", 60000ull},
    {"分钟", 60000ull},       {"分", 60000ull},         {"seconds", 1000ull},    {"second", 1000ull},
    {"secs", 1000ull},        {"sec", 1000ull},         {"s", 1000ull},          {"秒", 1000ull},
};

const Unit* matchUnit(const std::string& text, std::size_t at)
{
    for (const Unit& unit : kUnits) {
        if (text.size() - at < unit.text.size())
            continue;
        if (text.compare(at, unit.text.size(), unit.text.data(), unit.text.size()) == 0)
            return &unit;
    }
    return nullptr;
}

std::string tomorrowHint(std::int64_t nowUnixMs)
{
    const LocalDateTime tomorrow = unixMsToLocal(nowUnixMs + 24 * 60 * 60 * 1000);
    return formatDate(tomorrow);
}

bool parseClock(const std::string& text, int& hour, int& minute, int& second)
{
    if (text.empty() || text.size() > 8)
        return false;
    int h = 0;
    int m = 0;
    int s = 0;
    int consumed = 0;
    if (std::sscanf(text.c_str(), "%d:%d:%d%n", &h, &m, &s, &consumed) == 3
        && consumed == static_cast<int>(text.size())) {
        hour = h;
        minute = m;
        second = s;
        return true;
    }
    consumed = 0;
    if (std::sscanf(text.c_str(), "%d:%d%n", &h, &m, &consumed) == 2
        && consumed == static_cast<int>(text.size())) {
        hour = h;
        minute = m;
        second = 0;
        return true;
    }
    return false;
}

bool parseCalendarDateParts(const std::string& text, int& year, int& month, int& day)
{
    int parts[3] = {0, 0, 0};
    int index = 0;
    std::size_t at = 0;
    while (at <= text.size() && index < 3) {
        std::size_t end = at;
        while (end < text.size() && text[end] >= '0' && text[end] <= '9')
            ++end;
        if (end == at || end - at > 6)
            return false;
        parts[index++] = std::stoi(text.substr(at, end - at));
        if (index == 3) {
            if (end != text.size())
                return false;
            break;
        }
        if (end >= text.size() || (text[end] != '-' && text[end] != '/'))
            return false;
        if (end + 1 >= text.size())
            return false;
        at = end + 1;
    }
    if (index != 3)
        return false;
    year = parts[0];
    month = parts[1];
    day = parts[2];
    return true;
}

ParsedCommand invalid(LocalizedError error)
{
    ParsedCommand result;
    result.kind = CommandKind::Invalid;
    result.error = std::move(error);
    return result;
}

const LocalizedError kDurationLimitError{
    "一次最多 365 天；更久请用 awake on",
    "The maximum duration is 365 days. Use awake on to keep awake indefinitely.",
};

const LocalizedError kNonPositiveDurationError{
    "时长必须大于 0",
    "The duration must be greater than zero.",
};

} // namespace

bool parseDuration(const std::string& text, std::uint64_t& outMs, LocalizedError& error)
{
    outMs = 0;
    const std::string value = normalize(text);
    if (value.empty()) {
        error = {"请写时长，例如 30m、1h30m、45分钟",
                 "Enter a duration, such as 30m, 1h30m, or 45 minutes."};
        return false;
    }

    // 只写数字时按分钟理解，符合 "awake 30" 的直觉。
    if (allDigits(value)) {
        std::uint64_t minutes = 0;
        try {
            minutes = std::stoull(value);
        } catch (...) {
            error = kDurationLimitError;
            return false;
        }
        if (minutes == 0) {
            error = kNonPositiveDurationError;
            return false;
        }
        if (minutes > kMaxDurationMs / 60000ull) {
            error = kDurationLimitError;
            return false;
        }
        outMs = minutes * 60000ull;
        return true;
    }

    std::uint64_t total = 0;
    bool any = false;
    std::size_t at = 0;
    while (at < value.size()) {
        if (value[at] == ' ') {
            ++at;
            continue;
        }
        if (value[at] < '0' || value[at] > '9') {
            error = {"无法识别的时长，例如 30m、1h30m、45分钟",
                     "Unrecognized duration. Try 30m, 1h30m, or 45 minutes."};
            return false;
        }
        std::uint64_t number = 0;
        while (at < value.size() && value[at] >= '0' && value[at] <= '9') {
            number = number * 10 + static_cast<unsigned>(value[at] - '0');
            if (number > 1000000000ull) {
                error = {"时长太长；一次最多 365 天", "The duration exceeds 365 days."};
                return false;
            }
            ++at;
        }
        while (at < value.size() && value[at] == ' ')
            ++at;
        const Unit* unit = matchUnit(value, at);
        if (!unit) {
            error = {"数字后面要带单位（m、h、d 或 分、小时、天）",
                     "Add a unit after the number, such as s, m, h, or d."};
            return false;
        }
        at += unit->text.size();
        const std::uint64_t added = number * unit->milliseconds;
        if (added > kMaxDurationMs - total) {
            error = kDurationLimitError;
            return false;
        }
        total += added;
        any = true;
    }

    if (!any || total == 0) {
        error = kNonPositiveDurationError;
        return false;
    }
    outMs = total;
    return true;
}

bool parseDeadline(const std::string& text, std::int64_t nowUnixMs, std::int64_t& outUnixMs, LocalizedError& error)
{
    const std::string value = normalize(text);
    if (value.empty()) {
        error = {"请写截止时间，例如 until 18:30、until 2026-11-11 18:30",
                 "Enter an end time, such as until 18:30 or until 2026-11-11 18:30."};
        return false;
    }

    std::string dateText;
    std::string timeText;
    const std::size_t space = value.find(' ');
    const std::size_t tseparator = value.find('t');
    if (space != std::string::npos) {
        dateText = value.substr(0, space);
        timeText = value.substr(space + 1);
    } else if (tseparator != std::string::npos && tseparator > 0) {
        dateText = value.substr(0, tseparator);
        timeText = value.substr(tseparator + 1);
    } else {
        timeText = value;
    }

    int hour = 0;
    int minute = 0;
    int second = 0;
    if (!parseClock(timeText, hour, minute, second)) {
        error = {"时间格式不对，例如 until 18:30、until 2026-11-11 18:30",
                 "Invalid time format. Try until 18:30 or until 2026-11-11 18:30."};
        return false;
    }
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
        error = {"时分秒超出范围，例如 18:30", "Time is out of range. Try a time such as 18:30."};
        return false;
    }

    const LocalDateTime nowLocal = unixMsToLocal(nowUnixMs);
    LocalDateTime target = nowLocal;
    const bool dateGiven = !dateText.empty();
    if (dateGiven) {
        int year = 0;
        int month = 0;
        int day = 0;
        if (!parseCalendarDateParts(dateText, year, month, day) || year < 1970 || year > 2200 || month < 1
            || month > 12 || day < 1 || day > daysInMonth(year, month)) {
            error = {"日期格式不对，例如 until 2026-11-11 18:30",
                     "Invalid date. Try a date and time such as until 2026-11-11 18:30."};
            return false;
        }
        target.year = year;
        target.month = month;
        target.day = day;
    }
    target.hour = hour;
    target.minute = minute;
    target.second = second;

    bool ok = false;
    const std::int64_t result = localToUnixMs(target, ok);
    if (!ok) {
        error = {"这个本地时间不存在（夏令时切换），请换一个时间",
                 "This local time is skipped by a daylight saving time change. Enter a different time."};
        return false;
    }
    if (result <= nowUnixMs) {
        if (dateGiven) {
            error = {"指定的时间已经过了", "The specified time has already passed."};
        } else {
            const std::string time = formatTime(target);
            const std::string example = "until " + tomorrowHint(nowUnixMs) + " " + time;
            error = {"今天 " + time + " 已经过了；要等到明天请写 " + example,
                     "Today's " + time + " has already passed. For tomorrow, enter " + example + "."};
        }
        return false;
    }

    outUnixMs = result;
    return true;
}

ParsedCommand parseCommand(const std::string& text, std::int64_t nowUnixMs)
{
    const std::string value = normalize(text);

    if (value.empty() || value == "status" || value == "状态" || value == "?")
        return ParsedCommand{};

    if (value == "on" || value == "开" || value == "开启" || value == "无限期" || value == "保持")
        return ParsedCommand{CommandKind::StartIndefinite};

    if (value == "off" || value == "stop" || value == "关" || value == "关闭" || value == "停止")
        return ParsedCommand{CommandKind::Stop};

    if (value == "屏幕常亮" || value == "常亮")
        return ParsedCommand{CommandKind::ScreenOn};

    if (value == "screen" || value == "display" || value == "屏幕")
        return invalid({"screen 后面要写 on 或 off，例如 awake screen on",
                        "Add on or off after screen, for example awake screen on."});

    if (hasAnyPrefix(value, {"screen ", "display ", "屏幕 ", "常亮 "})) {
        const std::size_t space = value.find(' ');
        const std::string rest = value.substr(space + 1);
        if (rest == "on" || rest == "开" || rest == "开启" || rest == "打开" || rest == "亮")
            return ParsedCommand{CommandKind::ScreenOn};
        if (rest == "off" || rest == "关" || rest == "关闭" || rest == "暗")
            return ParsedCommand{CommandKind::ScreenOff};
        return invalid({"screen 后面要写 on 或 off，例如 awake screen off",
                        "Add on or off after screen, for example awake screen off."});
    }

    if (hasAnyPrefix(value, {"until ", "到 ", "直到 "})) {
        const std::size_t space = value.find(' ');
        const std::string rest = value.substr(space + 1);
        std::int64_t deadline = 0;
        LocalizedError error;
        if (!parseDeadline(rest, nowUnixMs, deadline, error))
            return invalid(std::move(error));
        ParsedCommand result;
        result.kind = CommandKind::StartUntil;
        result.deadlineUnixMs = deadline;
        return result;
    }

    std::string durationText = value;
    if (startsWith(value, "for ")) {
        durationText = value.substr(4);
    } else if (value == "until" || value == "到" || value == "直到") {
        return invalid({"until 后面要写时间，例如 awake until 18:30",
                        "Add a time after until, for example awake until 18:30."});
    }

    std::uint64_t duration = 0;
    LocalizedError error;
    if (!parseDuration(durationText, duration, error))
        return invalid(std::move(error));

    ParsedCommand result;
    result.kind = CommandKind::StartTimed;
    result.durationMs = duration;
    return result;
}

} // namespace awake
