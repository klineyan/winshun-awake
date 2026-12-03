#pragma once

#include <cstdint>
#include <string>

namespace awake {

// 本地日期时间。用于解析用户输入的绝对时间，也用于展示。
struct LocalDateTime {
    int year = 1970;
    int month = 1;
    int day = 1;
    int hour = 0;
    int minute = 0;
    int second = 0;
};

bool isLeapYear(int year);
int daysInMonth(int year, int month);

// 本地时间 → UTC 毫秒。时间不存在（夏令时跳变）或超出可表示范围时 ok=false。
std::int64_t localToUnixMs(const LocalDateTime& local, bool& ok);

// UTC 毫秒 → 本地时间。转换失败时返回 1970-01-01 00:00:00。
LocalDateTime unixMsToLocal(std::int64_t unixMs);

// 当前 UTC 毫秒（系统时钟）。
std::int64_t systemNowMs();

// "2026-11-10" / "18:30" / "2026-11-10 18:30"
std::string formatDate(const LocalDateTime& local);
std::string formatTime(const LocalDateTime& local);
std::string formatDateTime(const LocalDateTime& local);

// 毫秒时长 → "2 小时 5 分"、"29 分 12 秒"、"8 秒"。小于 1 秒按 1 秒显示。
std::string formatDuration(std::uint64_t milliseconds, bool chinese);

} // namespace awake
