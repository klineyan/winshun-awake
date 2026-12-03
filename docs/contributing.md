# 发布与投稿

保持唤醒由 `klineyan` 开发，插件 ID 为 `klineyan.awake`，最低要求 Win顺 `0.22.0`。[插件清单](../plugin.json) · [项目许可证](../LICENSE)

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

按上游首次发布示例，`plugin.json`、`README.md` 和 `LICENSE` 位于源码仓库根目录。发布工作流沿用上游以版本标签触发的方式，在 Windows 上用 `scripts/package.ps1` 构建 `awake.exe`、运行测试并生成 `.wsplugin`。[第一次发布](https://github.com/LingCore/WinShun-plugins/blob/main/CONTRIBUTING.md#第一次发布) · [项目发布工作流](../.github/workflows/release.yml)

1. 首次发布时，创建公开的 `klineyan/winshun-awake` 仓库，开启 Issues。创建时将 README、.gitignore 和 License 的初始化选项留空，由本地仓库提供这些文件。
2. 提交源码改动并推送 `main`。若本地的 `origin` 仍指向旧仓库，等新仓库建好再更新地址。

   ```powershell
   git remote set-url origin https://github.com/klineyan/winshun-awake.git
   git push -u origin main
   ```

3. 验收候选包后，从要发布的源码提交创建并推送 `v0.1.2` 标签。标签必须与根目录 `plugin.json` 的版本一致。

   ```powershell
   git tag -a v0.1.2 -m "Release v0.1.2"
   git push origin v0.1.2
   ```

4. 在 GitHub 的 **Actions → release** 查看运行结果。构建和原生包检查通过后，工作流会发布正式 Release，附上 `klineyan.awake-0.1.2.wsplugin`，并在说明里记录源码提交链接和附件的 SHA-256。已发布的包有改动时，更新清单版本并推送新标签。

## 生成插件库条目

发布成功后，可从 **Actions → release → Summary** 复制条目 JSON 到自己 Fork 的 `plugins/klineyan.awake.json`。也可在 Fork 的工作目录中用 Release 附件直链生成条目。`--category system` 将插件归到「系统」。

```powershell
$assetUrl = 'https://github.com/klineyan/winshun-awake/releases/download/v0.1.2/klineyan.awake-0.1.2.wsplugin'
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
