#include "core/AwakeController.h"
#include "core/CommandParser.h"
#include "core/DeadlinePolicy.h"
#include "core/TimeUtil.h"
#include "fakes/FakeClock.h"
#include "fakes/FakePowerBackend.h"

#include <cstdint>
#include <iostream>
#include <string>

using namespace awake;

namespace {

int g_failures = 0;

#define CHECK(condition)                                                                                           \
    do {                                                                                                           \
        if (!(condition)) {                                                                                        \
            std::cerr << __FILE__ << ":" << __LINE__ << " 检查失败：" #condition "\n";                             \
            ++g_failures;                                                                                          \
        }                                                                                                          \
    } while (0)

#define CHECK_EQ(actual, expected)                                                                                 \
    do {                                                                                                           \
        const auto actualValue = (actual);                                                                         \
        const auto expectedValue = (expected);                                                                     \
        if (!(actualValue == expectedValue)) {                                                                     \
            std::cerr << __FILE__ << ":" << __LINE__ << " 期望 " << expectedValue << "，实际 " << actualValue     \
                      << "\n";                                                                                     \
            ++g_failures;                                                                                          \
        }                                                                                                          \
    } while (0)

constexpr std::uint64_t kMinute = 60ull * 1000;
constexpr std::uint64_t kHour = 60ull * kMinute;

void testParserStatusAndOptions()
{
    CHECK(parseCommand("", 1700000000000).kind == CommandKind::Status);
    CHECK(parseCommand("  ", 1700000000000).kind == CommandKind::Status);
    CHECK(parseCommand("status", 1700000000000).kind == CommandKind::Status);
    CHECK(parseCommand("状态", 1700000000000).kind == CommandKind::Status);

    CHECK(parseCommand("on", 0).kind == CommandKind::StartIndefinite);
    CHECK(parseCommand("开", 0).kind == CommandKind::StartIndefinite);
    CHECK(parseCommand("off", 0).kind == CommandKind::Stop);
    CHECK(parseCommand("停止", 0).kind == CommandKind::Stop);
    CHECK(parseCommand("screen on", 0).kind == CommandKind::ScreenOn);
    CHECK(parseCommand("screen off", 0).kind == CommandKind::ScreenOff);
    CHECK(parseCommand("屏幕常亮", 0).kind == CommandKind::ScreenOn);
    CHECK(parseCommand("screen", 0).kind == CommandKind::Invalid);
    CHECK(parseCommand("screen maybe", 0).kind == CommandKind::Invalid);

    const ParsedCommand bad = parseCommand("abc", 0);
    CHECK(bad.kind == CommandKind::Invalid);
    CHECK(!bad.error.empty());
}

void testDurationParsing()
{
    std::uint64_t ms = 0;
    LocalizedError error;

    CHECK(parseDuration("30m", ms, error));
    CHECK_EQ(ms, 30 * kMinute);
    CHECK(parseDuration("1h30m", ms, error));
    CHECK_EQ(ms, kHour + 30 * kMinute);
    CHECK(parseDuration("45分钟", ms, error));
    CHECK_EQ(ms, 45 * kMinute);
    CHECK(parseDuration("2小时", ms, error));
    CHECK_EQ(ms, 2 * kHour);
    CHECK(parseDuration("30", ms, error));
    CHECK_EQ(ms, 30 * kMinute);
    CHECK(parseDuration("1d", ms, error));
    CHECK_EQ(ms, 24 * kHour);
    CHECK(parseDuration("1h 30m", ms, error));
    CHECK_EQ(ms, kHour + 30 * kMinute);
    CHECK(parseDuration("365d", ms, error));
    CHECK_EQ(ms, 365 * 24 * kHour);

    CHECK(!parseDuration("0m", ms, error));
    CHECK(!parseDuration("1x", ms, error));
    CHECK(!parseDuration("-5m", ms, error));
    CHECK(!parseDuration("366d", ms, error));
    CHECK(!parseDuration("999999999999d", ms, error));
    CHECK(!parseDuration("999999999999999999999999", ms, error));
    CHECK(!parseDuration("1h30", ms, error));

    const std::uint64_t duration = parseCommand("1h30m", 0).durationMs;
    CHECK_EQ(duration, kHour + 30 * kMinute);
}

void testDeadlineParsing()
{
    bool ok = false;
    const std::int64_t now = localToUnixMs(LocalDateTime{2026, 11, 10, 12, 0, 0}, ok);
    CHECK(ok);

    ParsedCommand parsed = parseCommand("until 18:30", now);
    CHECK(parsed.kind == CommandKind::StartUntil);
    const LocalDateTime local = unixMsToLocal(parsed.deadlineUnixMs);
    CHECK_EQ(local.year, 2026);
    CHECK_EQ(local.month, 11);
    CHECK_EQ(local.day, 10);
    CHECK_EQ(local.hour, 18);
    CHECK_EQ(local.minute, 30);

    parsed = parseCommand("until 2026-11-11 18:30", now);
    CHECK(parsed.kind == CommandKind::StartUntil);
    CHECK_EQ(unixMsToLocal(parsed.deadlineUnixMs).day, 11);

    parsed = parseCommand("until 2026/11/12 08:00", now);
    CHECK(parsed.kind == CommandKind::StartUntil);
    CHECK_EQ(unixMsToLocal(parsed.deadlineUnixMs).day, 12);

    parsed = parseCommand("until 12:00", now);
    CHECK(parsed.kind == CommandKind::Invalid);
    CHECK(parsed.error.text(true).find("已经过了") != std::string::npos);
    CHECK(parsed.error.text(false).find("until 2026-11-11 12:00") != std::string::npos);

    parsed = parseCommand("until 2026-11-09 18:30", now);
    CHECK(parsed.kind == CommandKind::Invalid);
    CHECK(parsed.error.text(true).find("已经过了") != std::string::npos);

    CHECK(parseCommand("until 2026-02-30 10:00", now).kind == CommandKind::Invalid);
    CHECK(parseCommand("until 2026-11-11 25:00", now).kind == CommandKind::Invalid);
    CHECK(parseCommand("until 999999999999-01-01 10:00", now).kind == CommandKind::Invalid);
    CHECK(parseCommand("until 99999999999999:00", now).kind == CommandKind::Invalid);
    CHECK(parseCommand("until", now).kind == CommandKind::Invalid);
    CHECK(parseCommand("until 明天", now).kind == CommandKind::Invalid);
    CHECK(parseCommand("到 18:30", now).kind == CommandKind::StartUntil);
}

void testDeadlinePolicy()
{
    awake::DeadlinePolicy policy;
    CHECK(!policy.hasDeadline());
    CHECK(!policy.expired(0, 0));

    policy.setDuration(1000, 5000);
    CHECK(policy.hasDeadline());
    CHECK_EQ(policy.remainingMs(1000, 0), 5000ull);
    CHECK_EQ(policy.remainingMs(3000, 0), 3000ull);
    CHECK(!policy.expired(5999, 0));
    CHECK(policy.expired(6000, 0));

    policy.setInstant(10000);
    CHECK_EQ(policy.remainingMs(0, 9000), 1000ull);
    CHECK(!policy.expired(0, 9999));
    CHECK(policy.expired(0, 10000));

    policy.clear();
    CHECK(!policy.hasDeadline());
}

void testControllerBasics()
{
    awake::test::FakeClock clock;
    awake::test::FakePowerBackend power;
    awake::AwakeController controller(clock, power, false);

    awake::Snapshot snapshot = controller.snapshot();
    CHECK(snapshot.mode == awake::AwakeMode::Passive);
    CHECK(!snapshot.active);
    CHECK(!snapshot.displayWanted);

    const awake::ApplyResult result = controller.startIndefinite();
    CHECK(result.ok);
    CHECK_EQ(power.applyCalls, 1);
    CHECK(!power.lastDisplay);

    snapshot = controller.snapshot();
    CHECK(snapshot.mode == awake::AwakeMode::Indefinite);
    CHECK(snapshot.active);
    CHECK(!snapshot.hasDeadline);
    CHECK(snapshot.displayActual == false);

    CHECK(controller.stop().ok);
    CHECK_EQ(power.clearCalls, 1);
    snapshot = controller.snapshot();
    CHECK(snapshot.mode == awake::AwakeMode::Passive);
    CHECK(!snapshot.active);
}

void testDisplayOption()
{
    awake::test::FakeClock clock;
    awake::test::FakePowerBackend power;
    awake::AwakeController controller(clock, power, false);
    controller.setSessionState(true, false);

    // 关闭状态下只改选项，不调用电源 API。
    CHECK(controller.setDisplay(true).ok);
    CHECK_EQ(power.applyCalls, 0);

    CHECK(controller.startIndefinite().ok);
    CHECK(power.lastDisplay);
    CHECK(controller.snapshot().displayActual);

    // 锁屏时释放屏幕常亮，但仍保持系统唤醒。
    controller.onLockChanged(true);
    CHECK(!power.lastDisplay);
    awake::Snapshot snapshot = controller.snapshot();
    CHECK(snapshot.active);
    CHECK(snapshot.locked);
    CHECK(!snapshot.displayActual);
    CHECK(snapshot.displayWanted);

    controller.onLockChanged(false);
    CHECK(power.lastDisplay);
    CHECK(controller.snapshot().displayActual);
}

void testSessionUnavailable()
{
    awake::test::FakeClock clock;
    awake::test::FakePowerBackend power;
    awake::AwakeController controller(clock, power, false);
    controller.setSessionState(false, false);
    controller.setDisplay(true);

    CHECK(controller.startIndefinite().ok);
    CHECK(!power.lastDisplay);
    CHECK(!controller.snapshot().displayActual);
}

void testTimedCountdown()
{
    awake::test::FakeClock clock;
    awake::test::FakePowerBackend power;
    awake::AwakeController controller(clock, power, false);
    controller.setSessionState(true, false);

    CHECK(controller.startTimed(30 * kMinute).ok);
    CHECK_EQ(controller.snapshot().remainingMs, 30 * kMinute);

    clock.advance(10 * kMinute);
    CHECK_EQ(controller.snapshot().remainingMs, 20 * kMinute);

    // 改系统时间不影响相对时长。
    clock.unix += 2 * 60 * 60 * 1000;
    CHECK_EQ(controller.snapshot().remainingMs, 20 * kMinute);

    // 计时期间切换屏幕选项不重置倒计时。
    CHECK(controller.setDisplay(true).ok);
    CHECK_EQ(controller.snapshot().remainingMs, 20 * kMinute);
    CHECK(power.lastDisplay);

    clock.advance(20 * kMinute);
    controller.onTimer();
    const awake::Snapshot snapshot = controller.snapshot();
    CHECK(snapshot.mode == awake::AwakeMode::Passive);
    CHECK(!snapshot.active);
    CHECK(!power.applied);
}

void testUntilDeadline()
{
    awake::test::FakeClock clock;
    awake::test::FakePowerBackend power;
    awake::AwakeController controller(clock, power, false);
    controller.setSessionState(true, false);

    const std::int64_t deadline = clock.unixMs() + 10 * kMinute;
    CHECK(controller.startUntil(deadline).ok);
    CHECK_EQ(controller.snapshot().remainingMs, 10 * kMinute);

    // 系统时间倒回：剩余时间变长，不被误判为到期。
    clock.unix -= 5 * kMinute;
    CHECK_EQ(controller.snapshot().remainingMs, 15 * kMinute);
    controller.onSystemTimeChanged();
    CHECK(controller.snapshot().mode == awake::AwakeMode::Until);

    clock.unix = deadline;
    controller.onTimer();
    CHECK(controller.snapshot().mode == awake::AwakeMode::Passive);
}

void testReplaceAndExpiryRetry()
{
    awake::test::FakeClock clock;
    awake::test::FakePowerBackend power;
    awake::AwakeController controller(clock, power, false);

    CHECK(controller.startTimed(30 * kMinute).ok);
    CHECK(controller.snapshot().hasDeadline);
    CHECK(controller.startIndefinite().ok);
    CHECK(!controller.snapshot().hasDeadline);

    CHECK(controller.startTimed(1000).ok);
    clock.advance(1000);
    power.failClear = true;
    controller.onTimer();
    awake::Snapshot snapshot = controller.snapshot();
    CHECK(snapshot.mode == awake::AwakeMode::Timed);
    CHECK(snapshot.active);
    CHECK(!snapshot.lastError.empty());
    CHECK(controller.nextCheckDelayMs().has_value());

    power.failClear = false;
    clock.advance(5000);
    controller.onTimer();
    snapshot = controller.snapshot();
    CHECK(snapshot.mode == awake::AwakeMode::Passive);
    CHECK(snapshot.lastError.empty());
}

void testFailures()
{
    awake::test::FakeClock clock;
    awake::test::FakePowerBackend power;
    awake::AwakeController controller(clock, power, false);

    power.failApply = true;
    const awake::ApplyResult start = controller.startTimed(5 * kMinute);
    CHECK(!start.ok);
    CHECK(controller.snapshot().mode == awake::AwakeMode::Passive);
    const awake::Snapshot failedStart = controller.snapshot();
    CHECK(failedStart.lastError.text(true).find("开始保持唤醒失败") == 0);
    CHECK(failedStart.lastError.text(false).find("Could not start keeping the system awake") == 0);
    CHECK(failedStart.lastError.text(false) == start.error.text(false));

    power.failApply = false;
    CHECK(controller.startTimed(5 * kMinute).ok);

    power.failClear = true;
    const awake::ApplyResult stop = controller.stop();
    CHECK(!stop.ok);
    CHECK(controller.snapshot().mode == awake::AwakeMode::Timed);
    CHECK(controller.snapshot().active);
    CHECK(!controller.snapshot().lastError.empty());

    power.failClear = false;
    CHECK(controller.stop().ok);
}

void testDisplayDefault()
{
    awake::test::FakeClock clock;
    awake::test::FakePowerBackend power;
    awake::AwakeController controller(clock, power, true);
    controller.setSessionState(true, false);

    CHECK(controller.snapshot().displayWanted);
    CHECK(controller.startIndefinite().ok);
    CHECK(power.lastDisplay);

    controller.stop();
    CHECK(controller.setDisplay(false).ok);
    // 用户手动选过之后，默认值不再覆盖。
    controller.setDisplayDefault(true);
    CHECK(!controller.snapshot().displayWanted);
}

} // namespace

int main()
{
    testParserStatusAndOptions();
    testDurationParsing();
    testDeadlineParsing();
    testDeadlinePolicy();
    testControllerBasics();
    testDisplayOption();
    testSessionUnavailable();
    testTimedCountdown();
    testUntilDeadline();
    testReplaceAndExpiryRetry();
    testFailures();
    testDisplayDefault();

    if (g_failures != 0) {
        std::cerr << g_failures << " 项检查失败\n";
        return 1;
    }
    std::cout << "全部检查通过\n";
    return 0;
}
