# 发布与投稿

保持唤醒由 `klineyan` 开发，插件 ID 为 `klineyan.awake`，最低要求 Win顺 `0.22.0`。[插件清单](../package/plugin.json) · [项目许可证](../LICENSE)

本插件按「未审核的原生插件」流程投稿。公开源码和正式 Release 放在作者的 GitHub 仓库，并开启 Issues。插件库的 PR 只提交 `plugins/klineyan.awake.json`。[Win顺 插件库投稿指南](https://github.com/LingCore/WinShun-plugins/blob/main/CONTRIBUTING.md)

## 构建与检查候选包

在插件源码根目录用 PowerShell 7 运行打包脚本。构建依赖 CMake 和 MinGW-w64 x64，协议测试需要 Python 3。确认 CTest 的 `core` 和 `protocol` 都通过。

```powershell
pwsh -File scripts/package.ps1
Get-FileHash -Algorithm SHA256 -LiteralPath dist/klineyan.awake-0.1.2.wsplugin
```

在 Win顺 中导入候选包并确认权限。打开插件开发者模式的「消息记录」，查询 `awake`，执行 `awake 1m` 并确认状态切换。倒计时运行时切换 Win顺 界面语言，重新查询 `awake`，确认倒计时仍在运行且结果、复制状态和操作提示使用新语言，最后执行 `awake off`。在消息记录中核对 `initialize`、`appearance`、`query` 和 `action`。[验证记录](verification.md)

如需复跑插件库对实际 ZIP 的离线检查，在 PowerShell 中从插件源码根目录执行以下命令，把插件库检出路径替换成实际路径。此命令调用官方检查器的 `check_package`，用原生包规则验证清单、归档内容及版本。

```powershell
$catalogTools = (Resolve-Path '../WinShun-plugins/tools').Path
$archive = (Resolve-Path 'dist/klineyan.awake-0.1.2.wsplugin').Path
@'
import sys
from pathlib import Path

sys.path.insert(0, sys.argv[1])
from check import check_package

archive = Path(sys.argv[2])
result = check_package(
    archive.read_bytes(), "klineyan.awake", "0.1.2", archive.name,
    unreviewed_native=True,
)
for warning in result.warnings:
    print(f"警告：{warning}")
for error in result.errors:
    print(f"错误：{error}")
print(f"{len(result.errors)} 个错误，{len(result.warnings)} 条警告")
raise SystemExit(bool(result.errors))
'@ | uv run --no-project python -X utf8 - $catalogTools $archive
```

## 发布源码和安装包

1. 将源码提交到自己的公开 GitHub 仓库，从该提交创建 `v0.1.2` 标签。保留源码、构建脚本、清单、README 和许可证。
2. 签出 `v0.1.2` 并用上面的命令构建、检查产物。把 `klineyan.awake-0.1.2.wsplugin` 上传为 `v0.1.2` 正式 Release 的附件，使用下方双语说明补齐源码链接和 SHA-256。
3. 若要变更已发版的包，先在 `package/plugin.json` 更新三段版本号，再发布新标签和新附件。

### Release 说明草稿

**标题** `保持唤醒 / Keep awake v0.1.2`

```text
klineyan 开发的保持唤醒（klineyan.awake）可阻止 Windows 因空闲而睡眠，支持无限期、定时和指定截止时间，并可选保持屏幕常亮。此版本的结果、操作提示和复制状态支持随 Win顺 切换简体中文或英文，适用于 Win顺 0.22.0 及以上。

Keep awake (klineyan.awake) by klineyan prevents idle sleep indefinitely, for a duration, or until a specified time. Keeping the display on is optional. Results, action messages, and copied status now follow WinShun's Simplified Chinese or English interface language. Requires WinShun 0.22.0 or later.

源码 · Source: <v0.1.2 源码标签或提交链接>
SHA-256: <Release 附件的 SHA-256>
```

## 生成插件库条目

在自己 Fork 的 `LingCore/WinShun-plugins` 工作目录中，使用已发布的 `.wsplugin` 附件下载地址生成条目。`--category system` 将插件归到「系统」。

```powershell
$assetUrl = '<Release 附件实际下载地址>'
uv run --no-project python tools/entry.py $assetUrl --unreviewed-native --category system
uv run --no-project python tools/check.py --online klineyan.awake
```

检查 `plugins/klineyan.awake.json` 的 `review` 为 `unreviewed-native`，然后仅提交该文件并创建 PR。生成器默认开启 `autoUpdate`，后续正式 Release 可以自动收录。希望每版都发条目 PR 时，生成条目时加 `--no-auto-update`。

### 插件库 PR 草稿

**标题** `新增插件 klineyan.awake（保持唤醒）`

```markdown
`klineyan` 开发的保持唤醒（`klineyan.awake`）可阻止 Windows 因空闲而睡眠，支持无限期、定时、指定截止时间和可选屏幕常亮。最低宿主版本为 Win顺 0.22.0，按 `unreviewed-native` 收录。

- 源码与构建说明：<源码仓库的 v0.1.2 标签链接>
- 正式 Release：<v0.1.2 Release 链接>
- 权限：`system:settings` 用于申请系统保持唤醒，`ui` 用于接收 Windows 会话和电源事件，`clipboard:write` 用于按键复制状态。
- 验证：<填写 CTest、宿主消息记录和插件库在线检查的实际结果>
```
