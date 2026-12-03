# 验证记录

## 0.1.2（`klineyan.awake`）

- Windows x64 Release 构建和 CTest 通过，共 2 项。协议测试覆盖英文初始化、双语命令输入、查询和操作文案、运行中切换语言、旧结果执行，以及缺少或未知语言时回退到简体中文。单元测试覆盖电源操作失败后，快照可读取两种语言的错误。
- 从 `klineyan.awake-0.1.2.wsplugin` 解包后，经隔离管道使用 Win顺 0.63.0 的 `WinShunPluginHost.exe` 启动。验证英文查询和开始操作、发送 `appearance` 切成中文后倒计时继续、复制中文状态、停止和退出。该测试使用运行器和真实插件进程，语言通知由测试端发送。
- 插件库的原生包检查报告 0 个错误和 1 条未审核原生插件提示。包内清单、可执行文件和 README 与打包来源逐字节一致。
- 尚未在 Win顺 图形界面导入此版本并手动切换语言，也未核对设置页和开发者模式消息记录。宿主 0.63.0 只会主动刷新已经安排自动重查的结果，普通预览和关闭时的列表在下次查询时使用新语言。

## 0.1.1（`klineyan.awake`）

- SDK `f85d08f66c4f904c3de425eb6c53f40802c3af3e` 与上游 `main`、Win顺 `v0.63.0` 标签的 `winshun.h` SHA-256 一致。
- 在临时 Git 仓库以 `core.autocrlf=true` 签出 SDK 头文件和许可证，两者的 SHA-256 均保持一致。
- 在 Windows 10 x64 使用 MinGW-w64 g++ 16.2.0 重新构建，CTest 的 `core` 和 `protocol` 均通过。协议测试使用真实插件子进程，按 Win顺 `0.22.0` 的初始化消息做往返。
- 插件库提交 `962cd457caae4b2e366d9e60022f54ffeae18545` 的 `check_package` 按原生包规则检查 `klineyan.awake-0.1.1.wsplugin`，结果为 0 个错误，另有 1 条未审核原生包提示。已核对归档内清单和可执行文件的哈希与打包源文件一致。
- 安装包内 `plugin.json` 的作者与项目 `LICENSE` 的版权署名均为 `klineyan`。[插件清单](../package/plugin.json) · [项目许可证](../LICENSE)
- 在临时便携目录运行开发安装脚本，确认安装路径为 `data/plugins/klineyan.awake`，并核对安装后的清单 ID。
- 使用本机 Win顺 `0.63.0` 的 `WinShunPluginHost.exe`，经独立测试管道启动打包的 `awake.exe`。`initialize`、定时查询预览、开始和停止动作、`shutdown` 均收到响应，插件以 0 退出。测试未操作正在运行的 Win顺 实例。
- Win顺 图形界面的安装授权、按键操作与开发者模式消息记录仍待实测。
- 正式 GitHub Release 和插件库条目的在线校验待发布后执行。

## 0.1.0 验证环境

- Windows 10 家庭中文版 19045 x64
- Win顺 0.22.0（Scoop 安装，便携配置在 `data/`）
- CMake 4.4.4 + MinGW-w64 g++ 16.2.0（x86_64-posix-seh）
- 本机没有 MSVC；产物为静态链接运行库的单个 `awake.exe`
- C++ SDK 固定提交 `3c4c22f1ae2a9851325f7570fc216fd8e83d6b36`

## 自动测试

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

结果：

```
1/2 Test #1: core .............................   Passed    0.02 sec
2/2 Test #2: protocol .........................   Passed    1.50 sec
100% tests passed out of 2
```

### 领域测试（`tests/core_tests.cpp`）

覆盖：

- 空输入、`status`、`on`、`off`、`screen on/off`、状态与错误分类。
- 时长：`30m`、`1h30m`、`1h 30m`、`45分钟`、`2小时`、`1d`、纯数字按分钟。
- 非法时长：`0m`、`1x`、`-5m`、`1h30`、`366d`、极大的数字。
- 截止时间：`until HH:mm`、`YYYY-MM-DD HH:mm`、`YYYY/MM/DD HH:mm`；已过时间、非法日期（2 月 30 日）、越界时分、缺失参数。
- 计时规则：相对时长不受改系统时间影响；绝对截止时间随系统时间变化；到期释放。
- 锁屏：锁屏撤销屏幕请求、解锁恢复；会话状态不可用时只保持系统唤醒。
- 屏幕选项：关闭状态下改选项不调用电源 API；活动状态下改选项不重置倒计时。
- 失败注入：开始失败保持原模式；停止失败不显示成已停止；到期释放失败保留任务并在 5 秒后重试。
- 任务替换、默认屏幕选项、`DeadlinePolicy` 边界。

### 协议往返测试（`tests/protocol_test.py`）

启动真实的 `awake.exe`，通过 stdin/stdout 发送 JSON-RPC 行：

- `initialize` → 插件名 `awake`。
- 空查询的状态行、预设、屏幕选项；关闭时没有停止行。
- 查询 `30m` 后再次查询，状态仍为已关闭（查询无副作用）。
- 对预览行执行动作 → 提示 + 原地替换为倒计时 + 出现停止行。
- `screen on/off` 动作后状态副标题变化。
- `copy` 动作返回状态文字。
- 停止动作回到已关闭。
- 非法输入返回 `valid: false` 的错误行和示例。
- 过去的截止时间返回错误。
- 用 `item.data` 启动 0.8 秒定时，等待 1.4 秒后自动回到已关闭（真实子进程中的计时器与 `SetThreadExecutionState` 调用）。
- `shutdown` 后进程以 0 退出。

这个测试调用的是真实 Windows 电源 API，但只验证插件自己的状态和调用路径；它不能代替对系统睡眠行为的长时间观察。

## 构建产物检查

- `awake.exe` 由 MinGW 静态链接 `libstdc++`、`libgcc`、`winpthread`，不依赖额外运行时 DLL。
- 清单与 `package/plugin.json` 一致；`minWinShun` 为 0.22.0。

## 宿主往返（改名前的 id：`zero.awake`）

> 以下记录对应旧 ID `zero.awake`。插件曾以 `shiyang.awake` 重新安装并重启宿主。当前 ID `klineyan.awake` 需在设置中重新启用并确认权限。

用 `scripts/install-dev.ps1 -SkipBuild -Restart` 把打包产物复制到
`E:\Scoop\apps\winshun\current\data\plugins\zero.awake`，重启 Win顺 0.22.0，
由用户在「设置 → 插件」打开开关并确认权限（未伪造 `Confirmed=`）。

核对到的证据：

- Win顺 配置：`[Plugin.zero.awake]` 为 `Enabled=true`，
  `Confirmed=clipboard:write, ui, system:settings`，`Setting.displayDefault=true`。
- `plugins.log`：
  - `zero.awake: 启动 ...\zero.awake\awake.exe`
  - `zero.awake [info] 保持唤醒后台线程已启动`
  - `动作完成：已开始保持唤醒`
  - `动作完成：保持唤醒 30 分，到 19:02`
  - `动作完成：已开始保持唤醒`
- 说明宿主完成了真实进程启动、`initialize`、`query` 和 `action` 往返；动作不是独立脚本运行的结果。

## 尚未验证

以下项目需要长时间观察或提升权限，当前没有伪造结论：

- 当前 ID `klineyan.awake` 在宿主图形界面启用、确认权限并核对动作消息记录。
- 关闭搜索框后超过 10 分钟系统仍不休眠；停止后恢复系统电源计划。
- 手动锁屏/解锁、睡眠恢复、改系统时间后的真机观察。
- 管理员权限下 `powercfg /requests` 对电源请求的确认（非管理员无法运行）。
- 到期后的实际系统行为（单元测试和协议测试覆盖了状态与释放调用）。
- 关闭搜索框后超过 10 分钟系统仍不休眠；以及停止后能恢复系统电源计划。
- 手动锁屏/解锁时屏幕请求的实际变化（单元测试已覆盖状态机，但没有在真机锁屏下观察）。
- 睡眠恢复、改系统时间后的实际行为。
- 电源 API 在真实系统上失败时的界面表现（仅做了后端注入测试）。

宿主验证步骤及投稿流程见 [投稿指南](contributing.md)。
