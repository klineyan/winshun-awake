# 架构

## 线程与所有权

| 线程 | 职责 | 不做什么 |
|---|---|---|
| 协议线程 | `winshun::Plugin::serve()`：initialize、query、action、settingsChanged、shutdown | 不调用电源 API，不操作计时器 |
| 保活线程 | 隐藏窗口、消息循环、状态机、`SetThreadExecutionState`、计时器、锁屏监听 | 不读写 stdin/stdout |

```
Win顺 ──JSON-RPC/stdio──> 协议线程（AwakePlugin / 解析 / 结果行）
                              │  action 提交命令，等待有界结果
                              ▼
                        保活线程（AwakeRuntime）
                        ├─ AwakeController（四模式状态机）
                        ├─ ExecutionStateBackend（唯一电源 API 调用点）
                        ├─ 隐藏顶层窗口（电源、时间、会话消息）
                        ├─ SessionMonitor（锁屏/解锁）
                        └─ 快照（互斥量保护，查询只读）
```

关键约束：

- `SetThreadExecutionState` 的设置、修改、清除全部在保活线程执行（该 API 按线程生效）。
- 所有状态变化在保活线程串行处理，锁屏、停止、到期不会互相覆盖。
- 查询只复制快照，不等待电源调用。
- 动作通过 `PostMessage` 把命令交给保活线程，最多等待 900 毫秒；超时后尚未开始执行的命令标记为作废。

## 模式与状态

`AwakeMode`：`Passive`、`Indefinite`、`Timed`、`Until`。

控制器分别保存：

- `displayWanted`：用户希望屏幕常亮（锁屏时仍然保留）。
- `displayActual`：最后一次成功申请的屏幕常亮。
- `locked` / `sessionKnown`：锁屏状态及是否可判断。
- `active`：系统保持唤醒请求是否已确认。

申请的标志：

| 条件 | 标志 |
|---|---|
| 保活中 | `ES_CONTINUOUS \| ES_SYSTEM_REQUIRED` |
| 保活中且屏幕选项为开、未锁屏、锁屏状态可判断 | 再加入 `ES_DISPLAY_REQUIRED` |
| 停止或退出 | `ES_CONTINUOUS` |

锁屏时只撤销 `ES_DISPLAY_REQUIRED`；解锁后按 `displayWanted` 恢复。会话监听不可用时永远不申请屏幕常亮，避免锁屏期间误亮屏。

## 计时

- `Timed`：截止点 = 启动时的 `GetTickCount64()` + 时长。`GetTickCount64` 包含睡眠经过的时间，且不受改系统日期影响。
- `Until`：保存 UTC 毫秒截止点；系统时间变化（`WM_TIMECHANGE`）和睡眠恢复后重新判断。
- 定时器只负责“到点检查”，查询时的剩余时间实时计算。`SetTimer` 的单次等待上限设为 1 天，更远的截止时间每天重新安排。
- 到期只释放本插件的请求，不强制电脑睡眠。
- 到期释放失败时保留模式，记录错误，5 秒后重试；不会显示成已停止。
- 新任务直接替换旧任务；旧计时器随状态变化被重新安排，不会停掉新任务。

## 消息

| 消息 | 处理 |
|---|---|
| `WM_WTSSESSION_CHANGE` | 更新锁屏状态；活动时重新申请电源标志 |
| `WM_POWERBROADCAST`（恢复） | 重新查询锁屏状态，先判断是否到期，再重新申请 |
| `WM_TIMECHANGE` | `Until` 重新判断是否已到期 |
| `WM_TIMER` | 到期检查 |
| `WM_ENDSESSION` | 释放请求 |
| `WM_APP+1` | 执行动作命令 |
| `WM_APP+2` | 释放请求、注销会话通知、销毁窗口、退出消息循环 |

初始锁屏状态用 `WTSQuerySessionInformationW(WTSSessionInfoEx)` 查询。注意该字段的 `WTS_SESSIONSTATE_LOCK` 实际值为 0（与字面相反）。

## 关闭顺序

1. `shuttingDown()` 收到宿主关闭请求。
2. 向保活线程投递关闭消息：释放电源请求、注销会话通知、销毁隐藏窗口、退出消息循环。
3. `join` 保活线程后回答 shutdown。
4. 进程退出本身也会释放线程的电源请求（兜底）。

关闭路径没有阻塞 I/O 或长时间休眠，满足宿主约 2 秒的清理窗口。

## 结果行与动作

- 稳定 id：`awake.status`、`awake.start.indefinite`、`awake.start.30m`、`awake.stop`、`awake.screen`、`awake.error` 等。
- 可执行行的 `data.op` 是明确操作（`start.timed`、`start.until`、`stop`、`screen`），不是 toggle；动作执行前重新校验参数和截止时间。
- 每个可执行行给出两个动作，顺序决定键位：Enter 执行，Ctrl+Enter 复制状态。
- 查询返回 `rerun: 1`（活动时），锁屏、到期等状态变化还会通过 SDK `refresh()` 让开着的列表立即更新。
- 动作成功后原地 `replace` 成新的状态列表，并给出提示；失败时显示真实错误，不虚构成功。

## 模块

| 目录 | 内容 |
|---|---|
| `src/core` | 纯领域：解析、状态机、计时规则、时间工具（可用假时钟/假后端测试） |
| `src/platform` | Win32：线程与窗口、电源后端、会话监听、时钟 |
| `src/plugin` | SDK 接入、设置、跟随宿主语言的中英文结果与动作提示 |
| `third_party/winshun` | 固定提交的单头文件 SDK |
