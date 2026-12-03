"""通过真实的 JSON-RPC stdio 往返验证插件（不依赖 Win顺 界面）。

用法：python tests/protocol_test.py <awake.exe>
"""

import json
import queue
import subprocess
import sys
import threading
import time

failures = []


def check(condition, message):
    if not condition:
        failures.append(message)
        print("检查失败：" + message)


class Plugin:
    def __init__(self, exe):
        self.proc = subprocess.Popen(
            [exe],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            errors="replace",
            bufsize=1,
        )
        self.lines = queue.Queue()
        self.notifications = []
        self.next_id = 1
        threading.Thread(target=self._reader, daemon=True).start()

    def _reader(self):
        for line in self.proc.stdout:
            self.lines.put(line)

    def send(self, message):
        self.proc.stdin.write(json.dumps(message, ensure_ascii=False) + "\n")
        self.proc.stdin.flush()

    def request(self, method, params=None, timeout=6.0):
        request_id = self.next_id
        self.next_id += 1
        message = {"jsonrpc": "2.0", "id": request_id, "method": method}
        if params is not None:
            message["params"] = params
        self.send(message)

        deadline = time.time() + timeout
        while time.time() < deadline:
            try:
                line = self.lines.get(timeout=max(0.05, deadline - time.time()))
            except queue.Empty:
                continue
            response = json.loads(line)
            if response.get("id") == request_id:
                return response
            self.notifications.append(response)
        raise TimeoutError("等待 %s 的回答超时" % method)

    def initialize(self, locale="zh"):
        params = {
            "protocolVersion": "1",
            "winshun": "0.22.0",
            "pluginDir": ".",
            "dataDir": ".",
            "theme": "light",
            "appearance": {},
            "settings": {"displayDefault": False},
        }
        if locale is not None:
            params["locale"] = locale
        return self.request("initialize", params)

    def appearance(self, **params):
        self.send({"jsonrpc": "2.0", "method": "appearance", "params": params})

    def query_result(self, text):
        response = self.request(
            "query",
            {
                "queryId": self.next_id,
                "command": "awake",
                "trigger": "keyword",
                "keyword": "awake",
                "text": text,
                "raw": ("awake " + text).strip(),
                "limit": 200,
            },
        )
        check("result" in response, "查询应返回 result")
        return response.get("result", {})

    def query(self, text):
        return self.query_result(text).get("items", [])

    def action(self, item, action_id, text=""):
        response = self.request(
            "action",
            {
                "command": "awake",
                "action": action_id,
                "trigger": "keyword",
                "text": text,
                "item": item,
            },
        )
        check("result" in response, "动作应返回 result")
        return response.get("result", {}).get("effects", [])

    def shutdown(self):
        response = self.request("shutdown", {})
        check("result" in response, "shutdown 应有回答")
        self.proc.wait(timeout=5)
        check(self.proc.returncode == 0, "进程应以 0 退出，实际 %s" % self.proc.returncode)


def find_item(items, item_id):
    for item in items:
        if item.get("id") == item_id:
            return item
    return None


def find_op(items, op):
    for item in items:
        data = item.get("data") or {}
        if data.get("op") == op:
            return item
    return None


def title_of(item):
    return (item or {}).get("title", "")


def effect_of(effects, effect_type):
    return next((effect for effect in effects if effect.get("type") == effect_type), {})


def check_localization(exe):
    plugin = Plugin(exe)
    try:
        plugin.initialize("en")
        items = plugin.query("")
        status = find_item(items, "awake.status")
        check(title_of(status) == "Keep awake: Off", "英文宿主应显示英文初始状态")
        check(title_of(find_item(items, "awake.start.1h")) == "Keep awake for 1 hour", "预设应显示英文")
        check(status["actions"][0]["title"] == "Copy current status", "结果动作应显示英文")

        cases = [
            ("45分钟", "Keep awake for 45 min"),
            ("1d2h", "Keep awake for 1 d 2 h"),
            ("1h30m", "Keep awake for 1 h 30 min"),
            ("1m15s", "Keep awake for 1 min 15 s"),
            ("until 2200-01-01 00:00", "Keep awake until 2200-01-01 00:00"),
            ("screen on", "Keep display on"),
            ("screen off", "Allow display to turn off"),
        ]
        for command, title in cases:
            check(title_of(find_item(plugin.query(command), "awake.preview")) == title, f"{command} 应显示英文预览")

        error = find_item(plugin.query("abc"), "awake.error")
        check(title_of(error).startswith("Cannot run: "), "无效命令应显示英文错误")
        check(error["copy"].startswith("Unrecognized duration"), "可复制的错误也应为英文")

        preview = find_item(plugin.query("30m"), "awake.preview")
        effects = plugin.action(preview, "execute", "30m")
        check(effect_of(effects, "notify").get("text", "").startswith("Keeping awake for 30 min"),
              "动作提示应为英文")
        replaced = effect_of(effects, "replace").get("items", [])
        check(title_of(find_item(replaced, "awake.status")).startswith("Time remaining: "),
              "动作替换的倒计时应为英文")

        effects = plugin.action(status, "copy")
        copied = effect_of(effects, "copy").get("text", "")
        check("Keep display on: Off" in copied and "Locked: " in copied, "复制状态应为英文")
        check(effect_of(effects, "notify").get("text") == "Current status copied", "复制提示应为英文")

        old_stop_item = find_item(replaced, "awake.stop")
        plugin.notifications.clear()
        plugin.appearance(locale="zh")
        result = plugin.query_result("")
        check(any(msg.get("method") == "winshun/refresh" for msg in plugin.notifications), "切换语言应请求刷新")
        check("剩余" in title_of(find_item(result.get("items", []), "awake.status")) and result.get("rerun") == 1,
              "切回中文后应保持正在运行的倒计时")
        effects = plugin.action(old_stop_item, "execute", "off")
        check(effect_of(effects, "notify").get("text") == "已停止保持唤醒", "旧结果应可执行并返回当前语言提示")

        plugin.appearance(locale="en")
        plugin.appearance(theme="dark")
        effects = plugin.action({"id": "expired"}, "execute")
        check(effect_of(effects, "notify").get("text", "").startswith("This result has expired"),
              "缺少 locale 的外观通知应保留英语，过期动作应显示英文")
        plugin.appearance(locale="unsupported")
        check("已关闭" in title_of(find_item(plugin.query(""), "awake.status")), "未知语言应回退到简体中文")
        plugin.shutdown()
    finally:
        if plugin.proc.poll() is None:
            plugin.proc.kill()


def check_missing_locale(exe):
    plugin = Plugin(exe)
    try:
        plugin.initialize(None)
        check("已关闭" in title_of(find_item(plugin.query(""), "awake.status")), "缺少初始语言时应使用简体中文")
        plugin.shutdown()
    finally:
        if plugin.proc.poll() is None:
            plugin.proc.kill()


def main():
    if len(sys.argv) != 2:
        print("用法：python tests/protocol_test.py <awake.exe>")
        return 2

    plugin = Plugin(sys.argv[1])
    try:
        init = plugin.initialize()
        check(init.get("result", {}).get("name") == "awake", "initialize 应返回插件名")

        # 空输入：状态 + 预设 + 屏幕选项；关闭时没有“停止”行。
        items = plugin.query("")
        status = find_item(items, "awake.status")
        check(status is not None, "空输入应显示状态行")
        check("已关闭" in title_of(status), "初始状态应为已关闭，实际：%s" % title_of(status))
        check(find_op(items, "start.timed") is not None, "应显示定时预设")
        screen_row = find_op(items, "screen")
        check(screen_row is not None, "应显示屏幕常亮选项")
        if screen_row is not None:
            check(screen_row.get("valid") is not False, "屏幕常亮选项应可用（锁屏状态可判断）")
        check("锁屏状态未知" not in status.get("subtitle", ""), "锁屏状态应可判断")
        check(find_item(items, "awake.stop") is None, "关闭时不应显示停止行")

        # 查询不改变状态：预览 30 分钟后仍然是关闭。
        preview_items = plugin.query("30m")
        preview = find_op(preview_items, "start.timed")
        check(preview is not None, "30m 应给出开始预览")
        check("30 分" in title_of(preview), "预览标题应包含 30 分钟，实际：%s" % title_of(preview))
        status = find_item(plugin.query(""), "awake.status")
        check("已关闭" in title_of(status), "查询后仍应保持关闭")

        # 开始 30 分钟保活。
        effects = plugin.action(preview, "execute", "30m")
        check(any(e.get("type") == "notify" for e in effects), "开始后应有提示")
        replaced = next((e for e in effects if e.get("type") == "replace"), None)
        check(replaced is not None, "开始后应原地替换结果")
        replaced_status = find_item(replaced.get("items", []), "awake.status")
        check("剩余" in title_of(replaced_status), "开始后应显示剩余时间，实际：%s" % title_of(replaced_status))
        check(find_item(replaced.get("items", []), "awake.stop") is not None, "运行中应显示停止行")

        result = plugin.query_result("")
        check("剩余" in title_of(find_item(result.get("items", []), "awake.status")), "状态查询应显示倒计时")
        check(result.get("rerun") == 1, "运行中的状态列表应请求自动刷新")
        check(result.get("cache") == 0, "状态列表不应被缓存")
        preview_result = plugin.query_result("30m")
        check(preview_result.get("rerun") == 0, "预览列表不应自动刷新")

        # 屏幕常亮：先打开，再关闭。
        screen_on = find_op(plugin.query("screen on"), "screen")
        check(screen_on is not None and screen_on["data"].get("on") is True, "screen on 应给出开启预览")
        plugin.action(screen_on, "execute", "screen on")
        status = find_item(plugin.query(""), "awake.status")
        check("屏幕常亮：开" in status.get("subtitle", ""), "状态应显示屏幕常亮已开")

        screen_off = find_op(plugin.query("screen off"), "screen")
        check(screen_off is not None and screen_off["data"].get("on") is False, "screen off 应给出关闭预览")
        plugin.action(screen_off, "execute", "screen off")
        status = find_item(plugin.query(""), "awake.status")
        check("屏幕常亮：关" in status.get("subtitle", ""), "状态应显示屏幕常亮已关")

        # 复制动作。
        effects = plugin.action(status, "copy", "")
        copied = next((e for e in effects if e.get("type") == "copy"), None)
        check(copied is not None and "保持唤醒" in copied.get("text", ""), "复制动作应给出状态文字")

        # 停止。
        stop_item = find_item(plugin.query(""), "awake.stop")
        check(stop_item is not None, "运行中应能停止")
        plugin.action(stop_item, "execute", "off")
        status = find_item(plugin.query(""), "awake.status")
        check("已关闭" in title_of(status), "停止后应回到已关闭")

        # 非法输入。
        items = plugin.query("abc")
        error = find_item(items, "awake.error")
        check(error is not None, "非法输入应给出错误行")
        check(error.get("valid") is False, "错误行应标记为无效")
        check("示例" in error.get("subtitle", ""), "错误行应给出示例")

        items = plugin.query("until 00:00")
        check(find_item(items, "awake.error") is not None, "过去的截止时间应报错")

        # 短计时（通过 item.data 直接执行 0.8 秒）验证到期释放。
        short_item = {
            "id": "awake.test.timed",
            "title": "测试 0.8 秒",
            "data": {"op": "start.timed", "ms": 800},
        }
        effects = plugin.action(short_item, "execute", "800ms")
        check(any(e.get("type") == "notify" for e in effects), "短计时应有提示")
        time.sleep(1.4)
        expired_result = plugin.query_result("")
        status = find_item(expired_result.get("items", []), "awake.status")
        check("已关闭" in title_of(status), "短计时到期后应自动关闭，实际：%s" % title_of(status))
        check(expired_result.get("rerun") == 0, "到期后不应继续请求刷新")

        # 关闭后的“停止”预览仍然只是预览。
        items = plugin.query("off")
        check(find_op(items, "stop") is not None, "off 应给出停止预览")
        check("已关闭" in title_of(find_item(items, "awake.status")), "输入 off 后不应改变状态")

        plugin.shutdown()
    finally:
        if plugin.proc.poll() is None:
            plugin.proc.kill()
        stderr = plugin.proc.stderr.read()
        if stderr:
            print("--- 插件 stderr ---")
            print(stderr[-2000:])

    check_localization(sys.argv[1])
    check_missing_locale(sys.argv[1])

    if failures:
        print("\n%d 项检查失败" % len(failures))
        return 1
    print("协议往返检查全部通过")
    return 0


if __name__ == "__main__":
    # CTest 捕获输出时，Windows 的默认编码可能无法输出中文。
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8", errors="backslashreplace")
    sys.exit(main())
