#include "core/TimeUtil.h"

#include <chrono>
#include <cstdio>
#include <ctime>

namespace awake {

bool isLeapYear(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int daysInMonth(int year, int month)
{
    static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12)
        return 0;
    if (month == 2 && isLeapYear(year))
        return 29;
    return kDays[month - 1];
}

std::int64_t localToUnixMs(const LocalDateTime& local, bool& ok)
{
    ok = false;
    if (local.year < 1970 || local.year > 2200 || local.month < 1 || local.month > 12)
        return 0;
    if (local.day < 1 || local.day > daysInMonth(local.year, local.month))
        return 0;
    if (local.hour < 0 || local.hour > 23 || local.minute < 0 || local.minute > 59
        || local.second < 0 || local.second > 59)
        return 0;

    std::tm value{};
    value.tm_year = local.year - 1900;
    value.tm_mon = local.month - 1;
    value.tm_mday = local.day;
    value.tm_hour = local.hour;
    value.tm_min = local.minute;
    value.tm_sec = local.second;
    value.tm_isdst = -1; // 由系统按本地时区判断

    const std::time_t seconds = std::mktime(&value);
    if (seconds == static_cast<std::time_t>(-1))
        return 0;

    // mktime 会把不存在的本地时间（夏令时跳变）顺延；回转校验能把它识别出来。
    std::tm back{};
    if (localtime_s(&back, &seconds) != 0)
        return 0;
    if (back.tm_year + 1900 != local.year || back.tm_mon + 1 != local.month || back.tm_mday != local.day
        || back.tm_hour != local.hour || back.tm_min != local.minute || back.tm_sec != local.second)
        return 0;

    ok = true;
    return static_cast<std::int64_t>(seconds) * 1000;
}

LocalDateTime unixMsToLocal(std::int64_t unixMs)
{
    LocalDateTime result;
    const std::time_t seconds = static_cast<std::time_t>(unixMs / 1000);
    std::tm local{};
    if (localtime_s(&local, &seconds) != 0)
        return result;
    result.year = local.tm_year + 1900;
    result.month = local.tm_mon + 1;
    result.day = local.tm_mday;
    result.hour = local.tm_hour;
    result.minute = local.tm_min;
    result.second = local.tm_sec;
    return result;
}

std::int64_t systemNowMs()
{
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

std::string formatDate(const LocalDateTime& local)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%04d-%02d-%02d", local.year, local.month, local.day);
    return buffer;
}

std::string formatTime(const LocalDateTime& local)
{
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%02d:%02d", local.hour, local.minute);
    return buffer;
}

std::string formatDateTime(const LocalDateTime& local)
{
    return formatDate(local) + " " + formatTime(local);
}

std::string formatDuration(std::uint64_t milliseconds, bool chinese)
{
    const char* dayUnit = chinese ? " 天" : " d";
    const char* hourUnit = chinese ? " 小时" : " h";
    const char* minuteUnit = chinese ? " 分" : " min";
    const char* secondUnit = chinese ? " 秒" : " s";

    const std::uint64_t seconds = milliseconds > 0 && milliseconds < 1000 ? 1 : milliseconds / 1000;
    const std::uint64_t minutes = seconds / 60;
    const std::uint64_t hours = minutes / 60;
    const std::uint64_t days = hours / 24;

    if (days > 0) {
        const std::uint64_t restHours = hours % 24;
        return std::to_string(days) + dayUnit + " " + std::to_string(restHours) + hourUnit;
    }
    if (hours > 0) {
        const std::uint64_t restMinutes = minutes % 60;
        return std::to_string(hours) + hourUnit + " " + std::to_string(restMinutes) + minuteUnit;
    }
    if (minutes > 0) {
        const std::uint64_t restSeconds = seconds % 60;
        if (restSeconds == 0)
            return std::to_string(minutes) + minuteUnit;
        return std::to_string(minutes) + minuteUnit + " " + std::to_string(restSeconds) + secondUnit;
    }
    return std::to_string(seconds) + secondUnit;
}

} // namespace awake
