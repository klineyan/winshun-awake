# 保持唤醒 · Keep awake

一个 Win顺 常驻插件：阻止系统因空闲而睡眠，可选同时保持屏幕常亮。行为参考 PowerToys Awake，使用 Win32 `SetThreadExecutionState`，不修改电源计划、不模拟输入、不起子进程。

插件 ID 为 `klineyan.awake`，作者为 `klineyan`。

插件跟随 Win顺 的界面语言，支持简体中文和英文。常驻进程收到语言切换通知后，后续查询、操作提示和复制的状态都会使用新语言。中英文命令和关键字在两种界面下均可使用。

## 用途

| 模式 | 说明 |
|---|---|
| 关闭 | 释放本插件的电源请求，交回系统电源计划 |
| 无限期 | 一直保持，直到手动停止、插件关闭或 Win顺 退出 |
| 定时 | 保持指定时长，例如 30 分钟、1 小时 30 分 |
| 截止时间 | 保持到指定日期时间，例如今天 18:30 |

屏幕常亮是独立选项：关闭保活时修改它不会开始保活；开启/关闭它不会重置现有倒计时。锁屏时自动释放屏幕常亮请求，但仍保持系统唤醒；解锁后按原选择恢复。

> **停止只释放本插件的请求。** 如果 PowerToys Awake 或其他程序也在保活，系统可能继续不睡眠。

## 关键字与示例

关键字：`awake`、`唤醒`、`保持唤醒`。以下示例省略关键字，实际输入如 `awake 30m`。

| 输入 | 结果（按 Enter 才执行） |
|---|---|
| `awake` | 当前状态、30 分钟 / 1 小时 / 2 小时预设、屏幕选项、停止 |
| `awake on` | 无限期保持唤醒 |
| `awake off` | 停止本插件保活 |
| `awake 30m` / `awake 1h30m` / `awake 45分钟` | 定时保活；也认 `2小时`、`90`（按分钟） |
| `awake until 18:30` | 保活到今天 18:30；已过会直接报错，不会悄悄改成明天 |
| `awake until 2026-11-11 18:30` | 保活到指定本地时间 |
| `awake screen on` / `awake screen off` | 开关屏幕常亮选项 |
| `awake status` | 只看状态 |

约定：

- 查询只读，输入 `off` 也要按 Enter 才停止。
- 结果行按 Enter 执行；Ctrl+Enter 复制当前状态。
- 状态行显示模式、剩余时间或截止时间、屏幕请求、锁屏状态和最近错误。
- 定时使用单调时钟（含睡眠时间，不受改系统日期影响）；截止时间使用本地时间换算出的绝对时刻，改系统时间后会重新判断。

## 运行依赖

- Win顺 0.22.0 或更新版本（Windows 10 x64）。
- 包内自带 `awake.exe`，不依赖 Python、.NET、Qt 或其他运行时。
- 无网络访问。

## 权限

| 权限 | 原因 |
|---|---|
| `system:settings` | 申请保持唤醒（Windows 不强制，仅声明） |
| `ui` | 创建隐藏窗口，接收锁屏、解锁、睡眠恢复和系统时间变化通知 |
| `clipboard:write` | 用户按 Enter / Ctrl+Enter 时复制状态文字 |

不申请管理员、网络、子进程或文件写入权限。

## 数据与隐私

插件不写任何文件，也不上传数据。唯一持久化的是 Win顺 设置里的 `displayDefault`（保存在 Win顺 自己的配置中）。保活任务只存在于内存：插件重启或 Win顺 退出后回到关闭状态，不自动恢复无限期保活。

## 失败处理

- 电源 API 返回 0 按失败处理，界面显示失败原因，不显示成已开启。
- 停止失败时保留最后确认的运行状态，不谎报已停止。
- 到期释放失败会保留任务并每 5 秒重试。
- 锁屏监听不可用时降级为只保持系统唤醒，并明确提示屏幕常亮不可用。
- 动作等待后台线程超时会提示“没有执行”；未执行的排队命令会作废。

## 限制

- 只能阻止空闲睡眠，不能阻止用户主动睡眠、合盖睡眠或注销。
- 不修改屏保策略；`ES_DISPLAY_REQUIRED` 只防止显示器因空闲关闭。
- 不绑定目标进程，也没有独立托盘图标（这些留给后续版本）。

## 构建与测试

构建使用 CMake 和 MinGW-w64 x64。本机使用 g++ 16.2，运行库静态链接，协议测试需要 Python 3。

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

或：

```powershell
pwsh -File scripts/build.ps1
pwsh -File scripts/package.ps1
```

`dist/` 包含 `klineyan.awake/` 文件夹和 `klineyan.awake-0.1.2.wsplugin`。在 Win顺 设置中导入 `.wsplugin`，再打开插件开关并确认权限。Win顺 按插件 ID 保存启用状态和设置，从 `shiyang.awake` 切换后请重新启用并确认权限。

## 发布与投稿

`0.1.2` 对应的发布标签为 `v0.1.2`。在公开源码仓库签出该标签后，运行上面的打包命令即可从对应源码生成 Release 附件。

本插件按「未审核的原生插件」投稿。发布步骤、安装包检查和条目生成命令见源码仓库的 [投稿指南](docs/contributing.md)。

## 许可证

本项目以 MIT 许可证发布，版权署名为 `klineyan`。[项目许可证](LICENSE)

内置 Win顺 C++ SDK `winshun.h` 采用 MIT 许可证。安装包附有 `SDK-UPSTREAM.md` 和 `SDK-LICENSE`，源码仓库也可查阅 [SDK 来源](third_party/winshun/UPSTREAM.md) 和 [SDK 许可证](third_party/winshun/LICENSE)。
