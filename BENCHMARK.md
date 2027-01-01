# Vefurl 0.25.0 性能基准

本基准由 [`tools/benchmark.ps1`](tools/benchmark.ps1) 在本机执行，2027-01-01 02:43:15
开始，结果来自 `vefurl_benchmark_v25_result.json`。对比对象是 Vefurl 随包分发的
**7-Zip Extra 25.01 `7za.exe`**；**本机未安装 Bandizip，因此没有 Bandizip 数据**，
不能据此声称与 Bandizip 的性能关系。

## 环境与语料

| 项目 | 值 |
| --- | --- |
| OS | Microsoft Windows 11 Pro 10.0.22621 |
| CPU | Intel(R) Core(TM) i7-14700KF，28 逻辑处理器 |
| PowerShell | 5.1.22621.4249 |
| Vefurl | Vefurl 0.25.0（`vefurl_cli.exe`） |
| 对比程序 | 7-Zip (a) 25.01 (x64)，`dist\7za.exe` |
| 语料 | 149 个文件，16,372,743 字节（text 80、random 24、mixed 40、large 4） |
| 方法 | 每个操作先 1 次热身，再执行 3 次；表中为 3 次墙钟时间的中位数 |

语料由脚本用固定种子生成，包含可压缩文本（含中文文件名）、不可压缩随机二进制与混合
内容，生成在 `-WorkRoot` 下（本机为 `I:\Project\Vela-Lang\temp\vefurl_benchmark_v25`）。
`vefurl_cli.exe` 与 `7za.exe` 都在同一目录中读取同一份 `corpus`，归档都包含顶层
`corpus` 文件夹。

## 结果

时间越低越好；压缩比越低越好。

| 操作 | Vefurl 中位数 | 7za 中位数 | 说明 |
| --- | ---: | ---: | --- |
| 创建 ZIP（Vefurl `-9` / 7za `-mx=9`） | 0.215 s | 0.184 s | 7za 更快 |
| 创建 7Z（仅 7za `-t7z -mx=9`） | — | 0.307 s | GUI/CLI 的 7Z 创建使用同一个 7za |
| 解压 Vefurl 创建的 ZIP | 0.126 s | 0.111 s | 7za 略快 |
| 测试 ZIP 完整性 | 0.070 s | 0.022 s | 7za 约快 3.2 倍 |

三次样本的原始值（秒）：

- 创建 ZIP / Vefurl：`0.214, 0.215, 0.223`；7za：`0.184, 0.192, 0.176`
- 创建 7Z / 7za：`0.308, 0.305, 0.307`
- 解压 ZIP / Vefurl：`0.126, 0.131, 0.125`；7za：`0.109, 0.111, 0.123`
- 测试 ZIP / Vefurl：`0.069, 0.070, 0.070`；7za：`0.022, 0.021, 0.022`

### 归档体积

| 归档 | 字节数 | 相对原始字节 |
| --- | ---: | ---: |
| Vefurl ZIP（`-9`） | 8,977,751 | 54.83% |
| 7za ZIP（`-mx=9`） | 8,976,692 | 54.83% |
| 7za 7Z（`-mx=9`） | 8,943,874 | 54.63% |
| 原始语料 | 16,372,743 | 100% |

Vefurl ZIP 比 7za ZIP 大 1,059 字节（约 0.012%）；7za 7Z 比 Vefurl ZIP 小 33,877 字节
（约 0.38%）。本轮 3 次样本中 7za 的创建、解压与测试都更快（测试约 3.2 倍）；
这是 CLI 到 CLI 的单机样本，不应据此推断普遍性能顺序。

### 正确性校验

两次解压（Vefurl 与 7za）分别得到 149 个文件，其“相对路径 + SHA-256”树的摘要均与
语料相同：

- 语料：`aea693257124c2ab0b759f0e44a56c2273bc876340f0d6a95f5c5bb7d421b691`
- Vefurl 解压：相同
- 7za 解压：相同

## 局限

- **未与 Bandizip 对比**：本机没有安装 Bandizip；如果需要 Bandizip 数字，必须在有
  Bandizip 的环境中另行测量。
- 仅 16.4 MB 语料、3 次样本、单机；没有测量大归档、单大文件、加密归档或内存峰值。
- 没有启动真实 `vefurl.exe` 窗口测量 GUI 启动时间（按仓库规矩不直接启动窗口进程）；
  也没有用 `bz.exe` 或 `Bandizip.exe` 测量 GUI。
- 这是 CLI 到 CLI 的对比。Vefurl GUI 的 7Z/TAR/加密与添加/删除操作由 7za 执行，
  其时间与内存开销会更高。
- v0.25.0 的 GUI 内建 ZIP 解压已使用独立工作线程，但本轮未测 GUI 解压/启动时间。
- 数字受 Windows 文件缓存、后台任务和 CPU 频率影响；可用脚本在其他机器上复现。

## 复现

```powershell
I:\Project\Vefurl\tools\benchmark.ps1 `
  -WorkRoot I:\Project\Vela-Lang\temp\vefurl_benchmark_v25 `
  -Iterations 3 `
  -JsonOut I:\Project\Vela-Lang\temp\vefurl_benchmark_v25_result.json
```

脚本只使用 PowerShell 与本机已有的 `dist\vefurl_cli.exe`、`dist\7za.exe`，不需要
Python；生成的语料与归档只写入 `-WorkRoot`。报告中的时间取每个操作 3 次静默运行的
中位数；脚本在最终归档上再次验证解压树摘要。
