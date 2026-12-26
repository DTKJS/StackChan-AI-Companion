# 文件校验与离线测试

**简体中文** · [English](DEVELOPMENT.en.md)

## 核对 SHA-256

请在修改文件前，在从 [GitHub Releases](https://github.com/DTKJS/StackChan-AI-Companion/releases/latest) 下载或解压后包含 `SHA256SUMS.txt` 的目录中打开 PowerShell。发布页的校验清单用于检查下载的压缩包附件，压缩包内的清单用于检查解压后的文件，请勿混用。校验和用于检测文件变化，不是数字签名。

```powershell
Get-Content -LiteralPath SHA256SUMS.txt | ForEach-Object {
  $hash, $file = $_ -split '  ', 2
  if (!(Test-Path -LiteralPath $file -PathType Leaf) -or (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $hash) { throw "Mismatch: $file" }
}
```

没有报错表示清单中的文件均匹配。如果仅下载了一个附件，请用 `Get-FileHash -Algorithm SHA256` 单独检查该文件，并与对应清单中的同名条目比较。

## 从仓库运行测试

在仓库根目录执行以下命令。参考环境为 Python 3.12、Node.js 和 MinGW-w64。测试使用模拟串口和蓝牙设备，以及临时的本机 HTTP 端口，不会刷写机器人。

```powershell
python -B -X utf8 -m unittest discover -s tests -p 'test_*.py'
node --test tests/dsh.test.mjs
foreach ($t in 'protocol_test','neon_state_test','ble_frame_test','status_hud_test') {
  g++ -std=c++17 "tests/$t.cpp" -o ".build/$t.exe"
  if ($LASTEXITCODE) { throw $t }
  & ".build/$t.exe"
  if ($LASTEXITCODE) { throw $t }
}
```

## 状态协议

`bridge/events.py` 定义 10 个基础状态码 `SC 0` 至 `SC 9`。桥接根据活动来源和细分标签编码。例如，`running` 与 `TESTING` 组合会生成 `SC 5 TESTING`（DSH）、`SC 5 CODEX TESTING`（Codex）或 `SC 5 AGY TESTING`（Antigravity），最后附加一个 LF 字节。`firmware/StackChanStatus/neon_state.h` 将匹配的状态和标签映射到表情。USB 和蓝牙使用同一协议。
