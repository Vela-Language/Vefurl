# Vefurl

![Vefurl zipper logo](assets/vefurl_logo_1024.png)

用 **Vela** 写的极致轻量归档工具，现在拥有 **Vfolio / Vedia 风格的图形界面**。
外壳与命令分派在 `vefurl.vl`，ZIP 读写、Unicode 文件 I/O、悬浮动画绘图由本地 C 桥完成；
DEFLATE / 解压 / CRC-32 来自静态链接的 **miniz 3.1.2**；7Z / TAR / GZIP 等额外格式
通过随包分发的 7-Zip Extra 25.01 `7za.exe` 后端（独立进程）处理。不依赖 Python、
Info-ZIP 或外部 zlib DLL；整个 `dist\` 约 3.5 MB（含约 1 MB 的 NSIS 安装包）。

版本：**0.27.1**（2027-01-01）

## 图形界面

![Vefurl 主页](assets/vefurl_gui_home.png)

![Vefurl 归档管理器](assets/vefurl_gui_archive.png)

双击 `dist\vefurl.exe`（Windows GUI 子系统，无黑色控制台窗口）启动：

- **轻量主页**：Vefurl 拉链 Logo、1200/860 自适应布局、拖入 ZIP 即打开；拖入普通文件
  或文件夹会提示保存位置并直接压缩；按钮“打开归档 / 新建压缩包”。
- **标准 SVG 图标**：所有工具栏、按钮、文件/文件夹、面包屑箭头均使用
  `assets/icons/*.svg` 的 Lucide 标准 SVG 图标（ISC），由内嵌 nanosvg 在运行时
  栅格化为位图；不再用字符拼接或手绘路径模拟图标。Logo 使用独立的品牌 SVG/PNG。
- **多格式浏览/解压**：除 ZIP 外，GUI 可打开 7Z、TAR、GZIP、BZIP2、XZ、ZSTD、CAB
  归档；可浏览文件夹、解压全部/所选、CRC/完整性测试与预览。7Z/TAR 还支持添加、
  删除条目与文件重命名；其他外部格式只读，解压/测试由 `7za.exe` 完成后回报结果。
  **RAR 与 ISO**（含 `.iso.Z`）通过 Windows 11 系统自带的 `bsdtar`（`tar.exe` 3.7.2）
  只读浏览/解压/测试/预览；不随包分发 bsdtar；含符号链接/特殊条目的归档拒绝解压。

![Vefurl 打开 RAR 归档](assets/vefurl_gui_rar.png)
- **密码归档**：AES-256 ZIP、ZipCrypto ZIP、普通加密 7Z 在提取/测试/预览时会弹出
  模态密码输入框（沿用 Vefurl 风格，错误密码自动清除缓存并可重新输入）。密码仅保存在
  当前会话内存中，不写入磁盘；加密归档支持添加、删除条目与单文件重命名
  （7za 暂存目录 + 临时副本）。
- **创建加密归档**：主页与归档页新增 `加密压缩…` 按钮（标准锁形 SVG 图标），菜单可选
  “加密压缩文件…”或“加密压缩文件夹…”：选择保存位置（`.7z` 默认，也可存为 `.zip`）、
  输入密码、选择来源，由 7za 创建 **7Z（AES-256，默认同时 `-mhe=on` 加密文件名）**
  或 **ZIP（AES-256）**。写入先到
  `.vefurl-tmp` 临时文件，成功后原子替换；密码不进磁盘。
- **header-encrypted 7Z**：打开 `-mhe=on` 的 7Z 时若条目列表被加密，会弹出密码框并
  重试（最多 3 次，取消则放弃打开）；密码正确后可直接浏览/提取/测试/预览。
  GUI“加密压缩…”与 CLI `create <archive.7z> ... -p<password>` 都默认用 `-mhe=on`。
- **归档内重命名与删除**：右键菜单“重命名…”可重命名单个条目，文件与文件夹均支持
  （ZIP/7Z/TAR，包含加密归档）；重命名会校验路径分隔符、Windows 非法字符/设备名与当前文件夹重名。
  重命名与删除都先在 `*.vefurl-edit-tmp` 的归档副本上执行 `7za rn/d`，成功后才
  原子替换原归档；取消或失败时原归档保持不变。7Z/TAR 与加密 ZIP/7Z 的“添加文件/
  文件夹”会把输入暂存为硬链接/副本（含当前文件夹前缀），再由 7za 安全更新；
  文件夹重命名通过同一条 `7za rn` 路径完成（隐式目录也会连同子条目一起改名）。
- **搜索筛选**：Ctrl+F 或右键“搜索…”弹出文本输入框，对当前文件夹条目名做不区分
  大小写的子串筛选；面包屑右侧显示“筛选: …”，Esc 清除筛选并恢复全部条目。
  留空或全空格提交也可清除；筛选只影响当前视图，不修改归档。
- **列排序**：点击表头“名称 / 大小 / 压缩后 / 方法 / 修改时间”按该列排序，再次点击
  切换升/降序，表头箭头指示当前列；文件夹始终排前，排序只影响当前视图。
- **压缩级别**：主页与归档工具栏的级别按钮点击循环 0–9（0=仅存储）；作用于 GUI
  新建/添加/重写 ZIP 的新条目及 7za 加密压缩的 `-mx`，已有条目复制时保持原压缩数据。
- **ZIP 注释**：右键“编辑 ZIP 注释…”在可编辑多行文本框中读取/编辑归档注释
  （UTF-8，最多 65535 字节；留空可清除；保存/取消按钮）；仅改写 EOCD 注释区并
  截断文件，不改动条目数据；外部格式禁用。
- **内置文本预览**：双击/Enter 常见文本文件（`.txt .md .json .xml .csv .log .py .c
  .h .ps1 .ini .yaml` 等 37 种扩展名）时，在只读多行对话框中直接显示内容，带滚动条；
  自动识别 UTF-8 BOM、UTF-16LE BOM 与 ANSI，最多读取前 512 KB 并提示截断。
  未知或超大二进制仍按原流程用系统默认程序打开。
- **内置图片预览**：常见图片（`.png .jpg .jpeg .bmp .gif .tif .tiff .ico`）双击时
  在 Vefurl 对话框中按比例缩放显示（GDI+ 加载、GDI StretchBlt 缩放、白色背景），
  提供只读图片预览与关闭按钮；不支持的格式仍交给系统默认程序。

![Vefurl 搜索筛选](assets/vefurl_gui_filter.png)

![Vefurl 按大小升序排序](assets/vefurl_gui_sort.png)

![Vefurl 加密 ZIP 只读视图](assets/vefurl_gui_encrypted.png)
- **响应式进度、暂停与取消**：解压/测试/创建时显示模态进度浮层（标题、进度条或
  不确定动画、暂停/继续、取消按钮与 Esc 提示）。**内建 ZIP 解压已迁移到独立
  CreateThread 工作线程**：主线程只泵消息与绘制，进度用 Interlocked 计数，暂停/取消
  通过原子标志与回调检查；创建线程失败时回退同步解压。7za 子进程等待期间、ZIP 读写
  回调与逐文件循环期间仍泵 Windows 消息，暂停通过 ntdll `NtSuspendProcess`/
  `NtResumeProcess` 挂起/恢复 7za 子进程。ZIP 测试/添加/创建、外部或加密归档的
  解压/测试支持暂停/取消；删除/重写旧条目仍同步复制，无法暂停/取消。

![Vefurl 进度浮层](assets/vefurl_gui_busy.png)

![Vefurl 打开 7Z 归档](assets/vefurl_gui_7z.png)
- **归档管理器**：查看名称、大小、压缩后大小、方法、修改时间五列；文件夹/文件图标、
  隔行浅底、悬停高亮、选中高亮、自绘圆角滚动条。
- **文件夹导航**：双击文件夹进入子目录；页面顶部提供向上箭头按钮和可点击面包屑；
  文件名按“文件夹优先 + 名称不区分大小写”排序。
- **丝滑交互**：按钮悬停颜色渐变（约 95 ms）、平滑滚动缓动、60+ FPS 自绘双缓冲；
  不使用闪烁的系统控件。
- **工具栏**：`解压到…`、`解压到当前文件夹`、`添加文件`、`添加文件夹`、`删除`、
  `测试`；右上角 `打开`、`新建压缩包`。
- **右键菜单**：`解压所选…`（无选中时解压全部）、`解压到当前文件夹`、
  `解压到归档同名文件夹`、`编辑 ZIP 注释…`、`打开 / 预览`、`删除所选`、`全选`、
  `刷新`。
- **选择**：单击单选、Ctrl 多选、Shift 连选、Ctrl+A 全选；Delete 删除；Enter 打开/
  预览所选项。
- **拖放添加**：归档窗口内拖入文件或文件夹，添加到当前所在文件夹（重名条目会被替换）；
  重写过程使用临时文件，成功后原子替换，失败不会破坏原归档。
- **拖出到桌面/资源管理器**：在列表中选中文件/文件夹后按住左键拖出（超过系统拖动
  阈值）立即通过 `CF_HDROP` 的 `IDataObject`/`IDropSource` 调用 `DoDragDrop`，显示
  系统拖拽光标；只有目标请求 `CF_HDROP` 时才静默解压到 `%TEMP%\VefurlDrag\`
  （通常在松开鼠标后，不显示“正在解压”浮层/状态），资源管理器/桌面以复制方式接收。
  支持内建 ZIP（工作线程提取）、加密/7za 外部归档与 RAR/ISO（bsdtar）。临时文件保留
  在 `%TEMP%\VefurlDrag\`，由系统或用户清理。拖放成功后在窗口底部显示 1.5 秒
  “已拖出 N 个项目”toast。
- **解压成功提示**：解压成功后在窗口底部显示 1.5 秒深色 toast “解压成功”；失败或
  取消不显示。拖出成功则显示“已拖出 N 个项目”。
- **设置**：主页“设置”按钮或归档右键“设置…”打开设置对话框；可勾选“解压到当前
  文件夹完成后自动关闭 Vefurl”。设置保存到
  `HKCU\Software\Vefurl\AutoCloseAfterQuickExtract` 并在下次启动加载；开启后
  “解压到当前文件夹”成功 toast 显示满 1.5 秒即自动退出。
- **删除**：选中文件或文件夹后重写归档（跳过所选条目，保留其余条目原有压缩数据）。
- **解压**：手动选择目标文件夹；“解压到…”处理全部条目，右键“解压所选…”只处理选中
  文件/文件夹。若目标已有同名文件会询问是否覆盖；默认不覆盖。
- **预览**：双击文件或 Enter 将单个条目解压到临时目录并用系统默认程序打开；双击
  文件夹进入该文件夹。
- **测试归档**：工具栏“测试”逐个校验 CRC/解压，结果用消息框与状态栏报告。
- **状态栏**：实时显示归档条目数、原始大小、压缩后大小，以及最近操作状态。

### 快捷键

| 按键 | 动作 |
| --- | --- |
| Ctrl+O / Ctrl+N | 打开归档 / 新建压缩包 |
| ↑ / ↓、PageUp / PageDown、Home / End | 移动选择并自动滚动到可见 |
| Enter | 打开所选文件夹或预览所选文件 |
| Backspace | 返回上一级文件夹 |
| Delete | 删除所选项（需要确认） |
| Ctrl+A | 全选当前文件夹 |
| Ctrl+F | 筛选当前文件夹 |
| Esc | 清除筛选 / 清除选择 / 返回上一级 |
| F5 | 重新读取归档 |
| 鼠标滚轮 | 在文件列表内平滑滚动 |
| 拖入 ZIP / 文件 / 文件夹 | 主页打开归档，或创建新归档 / 向当前归档添加 |

## 命令行（v0.2.0 起使用 `vefurl_cli.exe`，v0.4.0 延续）

`vefurl.exe` 是 GUI 构建；控制台构建为 `vefurl_cli.exe`，两者共享同一个 `.vl` 与
`.pyd`。

```powershell
# GUI
I:\Project\Vefurl\dist\vefurl.exe
I:\Project\Vefurl\dist\vefurl.exe "I:\path\to\archive.zip"

# CLI
cd I:\Project\Vefurl\dist
.\vefurl_cli.exe                                  # 帮助
.\vefurl_cli.exe create backup.zip docs -9 -q    # 创建 ZIP
.\vefurl_cli.exe list backup.zip                 # 列出条目
.\vefurl_cli.exe info backup.zip                 # 统计
.\vefurl_cli.exe test backup.zip                 # CRC 校验
.\vefurl_cli.exe extract backup.zip out -f -q    # 解压
.\vefurl_cli.exe list sample.7z                  # 7Z/TAR/GZ/BZ2/XZ/ZSTD/CAB
.\vefurl_cli.exe test sample.rar                 # RAR/ISO 走 Windows bsdtar
.\vefurl_cli.exe test secret.7z -pPASSWORD       # 加密 7Z
.\vefurl_cli.exe test secret.zip -pPASSWORD      # 加密 ZIP 读操作
.\vefurl_cli.exe extract -pPASSWORD secret.zip out  # 选项可放在归档前后
.\vefurl_cli.exe extract sample.tar out          # 外部格式解压
.\vefurl_cli.exe create secret.zip docs -pPASSWORD -9   # CLI 创建 AES-256 ZIP
.\vefurl_cli.exe create backup.7z docs -9 -q            # CLI 创建 7Z
.\vefurl_cli.exe create secret.7z docs -pPASSWORD -9 -q  # 加密 7Z（含文件名加密）
```

命令别名：`c`（create）、`x`（extract）、`l` / `ls`（list）、`t`（test）、`i`（info）。
CLI 仍可独立运行，不创建任何窗口；**list / info / test / extract 会自动把非 ZIP 分派给
7za 或 Windows bsdtar**（7Z/TAR/GZIP/BZIP2/XZ/ZSTD/CAB/RAR/ISO），`-p<password>`
可用于外部加密 7Z 与加密 ZIP 的 list/info/test/extract；**create 现在支持 `.7z`
与带 `-p` 的加密 ZIP（AES-256）**，未加密 ZIP 仍走内建 miniz。选项可放在归档前后。
外部 `extract` 未指定目的地时
去掉归档名最后扩展名作为目录，且直接覆盖已有文件不询问。
GUI 构建遇到命令行参数时会先尝试把参数当归档路径打开。

## 与 Bandizip 的对齐程度（v0.27.1，诚实矩阵）

| 能力 | Vefurl 当前状态 |
| --- | --- |
| Windows 图形界面、列表浏览、文件夹导航 | ✅ 自绘轻量界面，交互见上 |
| 压缩 / 解压 / 测试 / 删除 / 添加文件与文件夹 | ✅ ZIP 完整管理；7Z/TAR 与加密 ZIP/7Z 通过 7za 添加/删除/重命名；其他外部格式只读 |
| 拖放添加/拖出、键盘、多选、右键菜单、预览联动 | ✅ 拖入添加；拖出到桌面/资源管理器（CF_HDROP） |
| Unicode 文件名、中文/格式友好的界面 | ✅ 中文、空格、emoji 实测 |
| ZIP Store / Deflate、ZIP64 读取 | ✅（65,537 条目 ZIP64 实测） |
| 多格式（7Z、RAR、TAR、GZ、BZ2、XZ、ISO 等） | ⚠️ 7ZA 后端支持 7Z / TAR / GZIP / BZIP2 / XZ / ZSTD / CAB（7Z/TAR 可添加/删除/重命名，其余只读）；RAR / ISO 通过 Windows 11 自带 bsdtar 只读支持；WIM 等仍缺，RAR legacy 名称经 ACP 回退可能乱码 |
| 密码（ZipCrypto / AES-256，ZIP/7Z） | ✅ 支持加密 ZIP（AES-256 / ZipCrypto）/7Z 的提取、测试、预览、创建、添加、删除与单文件重命名；支持 header-encrypted 7Z 打开提示 |
| 分卷归档、自解压、恢复记录 | ❌ 未实现 |
| 压缩包内重命名、搜索、列排序、拖拽重排、注释编辑 | ⚠️ ZIP/7Z/TAR 文件与文件夹重命名、当前文件夹搜索筛选、列排序、7Z/TAR/加密归档删除已支持；拖拽重排、注释仍 ❌ |
| 应用内图片/文本预览 | ⚠️ 文本 37 种（前 512 KB，超出截断）与常见图片（png/jpg/jpeg/bmp/gif/tif/tiff/ico）已内置预览；其他格式仍导出到临时文件交给系统默认程序 |
| 解压路径/密码/过滤器高级对话框 | ⚠️ 当前仅目标文件夹 chooser + 覆盖确认 |
| 后台任务、进度条、取消、暂停 | ⚠️ 内建 ZIP 解压使用独立工作线程（主线程泵消息，进度/暂停/取消用原子标志）；ZIP 测试/添加/创建与 7za 操作仍是消息泵式，删除重写旧条目可能阻塞 |
| 安装器、资源管理器右键菜单、文件关联 | ✅ NSIS 3.10 三语言安装包已生成（开始菜单、可选桌面快捷方式、右键菜单与 ZIP/7Z/TAR 关联）；⚠️ 真实安装/卸载未由代理运行验证 |
| 体积/速度基准、ZIP 加密、压缩率调优（Brotli/LZMA） | ⚠️ ZIP 创建/解压/测试与 7za 的 CLI 基准已实测（见 `BENCHMARK.md`）；Bandizip 未安装，未做 GUI 启动/内存基准，调优未做 |

“对齐 Bandizip”的完整目标还没有兑现：GUI 交互骨架、ZIP 归档管理、常用多格式、
加密与安装器已可用；真正的差距集中在 **WIM 等更多格式、真正的后台线程、应用内
图片预览、拖拽排序/注释与 Bandizip 对比基准**。

## 安全与可靠性

- `extract` 与 GUI 解压共用同一预检：拒绝 `..`、绝对路径、盘符、反斜杠穿越、ADS 冒号、
  Windows 设备名、尾部点/空格、重复目标路径，以及加密/不支持的条目。
- 默认不覆盖已有文件；覆盖前 GUI 会询问，CLI 需要显式 `-f`。
- 归档修改（添加/删除）使用同目录临时文件写入，完成后 `MoveFileEx` 原子替换；
  输入错误或写入失败时不会挂起损坏目标归档。
- 7za 归档编辑（重命名/删除）先复制到 `*.vefurl-edit-tmp`，在副本上操作成功后
  才用 `MoveFileEx` 原子替换；取消或失败会删除副本并保留原归档。
- 添加重名条目会替换旧条目而不是产生重复路径；GUI 状态栏显示结果。
- 损坏归档解压中途出错会删除当前未完成文件并中止；之前已成功解压的文件会保留。
- 解压会跟随目标目录中已存在的 Windows 重解析点；不要将不可信归档解压进他人控制的目录。
- 加密 ZIP/7Z 在 GUI 中可提取/测试/预览、创建、添加、删除与单文件重命名；未提供或
  输错密码时失败并清除缓存。CLI 与 `list`/`info` 不处理密码。
- 外部格式解压前会检查条目路径安全性，但 `7za x -y` 会直接覆盖目标目录已有文件，
  不弹覆盖确认；7Z/TAR 外部归档支持添加/删除/单文件重命名，其他外部格式只读。

## 项目结构

| 路径 | 作用 |
| --- | --- |
| `vefurl.vl` | Vela 主程序：GUI/CLI 模式选择、命令分派、GUI 消息循环、传递退出码 |
| `native/vefurl_zip.c` | C 桥主体：Unicode 命令行、miniz ZIP 内核、CLI 命令、共享辅助函数 |
| `native/vefurl_gui.inc` | C 桥 GUI 部分：Win32 窗口/输入、GDI+ 自绘、导航/选择/动画、添加/删除/解压/测试/预览 |
| `native/vefurl_svg.c` | nanosvg 封装：把标准 SVG 图标栅格化为 RGBA |
| `native/python315.dll` | Vela 2.0 C ABI 兼容层（非 CPython） |
| `third_party/miniz/` | miniz 3.1.2（静态编译进 `.pyd`）与许可证 |
| `third_party/nanosvg/` | nanosvg SVG 解析/栅格化库（zlib 许可） |
| `third_party/7zip/` | 7-Zip Extra 25.01 `7za.exe` 与 LGPL 许可证；可选的 7Z/TAR/GZIP/BZIP2/XZ/ZSTD/CAB 后端 |
| `third_party/nsis/` | NSIS 3.10 构建工具链（仅构建安装器时使用，不随应用运行） |
| `third_party/lucide/LICENSE.txt` | Lucide 图标 ISC 许可证 |
| `third_party/vela/LICENSE.txt` | Vela 的 Apache-2.0 许可证文本 |
| `assets/icons/` | Lucide 标准 SVG 图标源文件（13 个：folder/file-text/download/file-plus/folder-plus/trash/circle-check-big/arrow-up/archive/folder-open/refresh-cw/chevron-right/lock） |
| `assets/` | zipper Logo（PNG/SVG/ICO）、SVG 图标与界面离屏渲染截图 |
| `tools/embed_icon.ps1` | 把 `assets/vefurl.ico` 作为 PE 图标资源嵌入两个 exe |
| `tools/benchmark.ps1`、`BENCHMARK.md` | 可复现的 Vefurl/7za ZIP 创建、解压、测试基准；含语料、结果与局限 |
| `build.ps1` | 一键构建：gcc 编译 `.pyd` → `vela build` CLI/GUI → 嵌入图标 → GUI 子系统补丁 |
| `build_installer.ps1`、`installer/vefurl.nsi` | 生成三语言 NSIS 安装包 `dist\Vefurl-Setup-<version>.exe` |
| `dist/` | 构建产物（未纳入版本控制）：GUI/CLI exe、`.pyd`、`7za.exe`、运行时 DLL、图标、SVG 图标与 Logo |

项目没有 `.py` 文件；构建脚本为 PowerShell。Vela 的 `_sysio.argv` 使用 ANSI 命令行，
不能承载全部 Unicode；C 桥直接使用 `CommandLineToArgvW(GetCommandLineW())` 解析参数。
GUI 绘制使用系统 GDI+ flat API + GDI 字体；无需额外运行时 DLL。

## 重建

需要：`gcc`（MinGW-w64 UCRT，PATH 中）、`vela`（Vela 2.0.0-dev，PATH 中）、
`H:\Python3.15.2\include\Python.h` 或 `C:\Python313\include\Python.h`。

```powershell
I:\Project\Vefurl\build.ps1
```

产物：

- `dist\vefurl.exe`：Windows GUI 子系统（PE Subsystem=2），203,776 字节（含 7 个图标资源）。
- `dist\vefurl_cli.exe`：控制台子系统（3），可独立运行 CLI，203,776 字节。
- `dist\vefurl_zip.pyd`：静态包含 miniz、nanosvg 与 GUI 代码，558,968 字节。
- `dist\7za.exe`：7-Zip Extra 25.01 x64，1,334,784 字节；从同目录加载，可处理 7Z/TAR/GZIP/BZIP2/XZ/ZSTD/CAB。
- `dist\python315.dll`、`dist\vefurl.ico`、`dist\vefurl_logo_1024.png`。
- `dist\icons\*.svg`：运行时读取的 Lucide SVG 图标（缺失时对应按钮无图标，不影响其他功能）。
- `dist\Vefurl-Setup-0.27.1.exe`：三语言 NSIS 安装包（约 1 MB，见上一节）。

## 安装器

```powershell
I:\Project\Vefurl\build_installer.ps1          # 自动先运行 build.ps1，再调用 NSIS 3.10
I:\Project\Vefurl\build_installer.ps1 -SkipAppBuild
```

`installer\vefurl.nsi`（UTF-8 BOM）生成 `dist\Vefurl-Setup-0.27.1.exe`。安装器使用
NSIS 3.10 Unicode，提供 **English / 简体中文 / 繁體中文** 三语言界面，页面为欢迎、
许可、目录、组件、安装、完成。默认装入 `%LOCALAPPDATA%\Programs\Vefurl`，写入
卸载信息、开始菜单快捷方式，并提供可选组件：桌面快捷方式、归档右键“用 Vefurl 打开”
（13 种扩展名）、ZIP/7Z/TAR 默认关联（需 Windows 默认应用确认）。

安装器启动时读取 HKCU/HKLM 的 Uninstall `DisplayVersion`：若已装版本比安装器旧，
会按上次保存的 `InstallerLanguage` 弹出三语言更新确认框；点“确定”后沿用已装目录并
静默覆盖安装，点“取消”退出。未安装、已装同版或已装更新版本时走默认向导流程。

安装包打包 `vefurl.exe`、`vefurl_cli.exe`、`vefurl_zip.pyd`、`python315.dll`、
`7za.exe`、Logo、13 个 `icons\*.svg`、README、许可证与第三方声明。构建工具链位于
`third_party\nsis\`（NSIS 3.10），安装器本身不依赖它运行。

**未由代理运行真实安装/卸载流程**（窗口进程规矩），仅验证 `makensis` 编译成功、
PE/版本资源及 payload 文件来源。安装器实际大小与 SHA-256 在每次构建时由
`build_installer.ps1` 打印（本机最近一次约 1.0 MB）。

## 验证（2027-01-01，本机）

### CLI 回归（仍通过）

- 7 文件 / 4 目录样本（中文目录、空格、emoji 文件名）：`create -9` → `list` / `info` /
  `test` / `extract`，解压后 7 个文件 SHA-256 与源一致；Python `zipfile.testzip()` 为
  `None`；Windows `Expand-Archive` 可解出全部 7 文件；`tar -tf` 列出正常。
- Python 生成的 Deflate / Store / ZIP64 / 注释归档均可 `list`、`extract`；65,537 个空
  条目的 ZIP64 归档 `list` / `info` / `test` 通过。
- 损坏、截断、加密标志、bzip2/method 12、路径穿越、重复目标测试均按预期报错；
  CLI 退出码 0/1/2 语义正常。
- 创建文件/目录时间戳现已保留并写入 ZIP（此前仅目录有当前时间、文件为 0 日期）。

### GUI 无窗自测（未创建任何窗口/未启动 GUI 进程）

- `vefurl_cli.exe --gui-selftest - out.bmp`：离屏绘制主页到 1020×700 位图。
- `vefurl_cli.exe --gui-selftest final2.zip out.bmp`：离屏绘制归档根目录视图（选中首行、
  按钮 hover 状态、图标/列/日期/状态栏）；`... final2.zip out.bmp docs/` 绘制子目录视图。
  渲染图已作为 README 截图（`assets/vefurl_gui_*.png`）。
- `vefurl_cli.exe --gui-selftest-rewrite archive.zip extra.txt -`：GUI 添加文件路径；
  `... archive.zip - hello.txt`：GUI 删除路径；修改后 Python `zipfile.testzip()` 为
  `None`，条目 11 个，`extra.txt` 内容正确、`hello.txt` 已移除。
- GUI 与 CLI 的 PE 元数据：`vefurl.exe` Subsystem=2、内嵌 7 个 RT_ICON + 1 个
  RT_GROUP_ICON；`vefurl_cli.exe` Subsystem=3、同样资源表。
- v0.3.0 图标阶段：`--gui-selftest` 离屏渲染确认 Lucide SVG 图标正常渲染，子目录视图
  显示 `final2.zip › docs › sub dir` 面包屑；编译器 `-Wall -Wextra` 零警告。
- v0.4.0 多格式阶段：`--gui-selftest sample.7z out.bmp` 离屏渲染 7Z 只读视图（`docs`、
  `hello.txt`、`LZMA2:96k`、只读状态与禁用按钮）；`--gui-selftest-external test` 对真实
  `sample.7z`、`sample.tar`、`hello.txt.gz` 均返回 0；`extract` 解压 7Z 的 4 个文件并与
  源 SHA-256 一致，选择 `docs/readme.md`、整个 `docs` 文件夹或 GZIP 单文件均正确；
  TAR 选择 `docs/readme.md` 也一致。外部只读视图截图见 `assets/vefurl_gui_7z.png`。
- v0.5.0 密码阶段：用 `7za a -mem=AES256/-mem=ZipCrypto` 生成加密 ZIP、用 `-t7z` 生成
  加密 7Z。`--gui-selftest-password test` 对三者正确密码返回 0、错误密码返回 1；
  `extract` 对 AES ZIP 与加密 7Z 解出 4 个文件并与源 SHA-256 一致，ZipCrypto ZIP 选中
  `docs/readme.md` 解压内容一致。模态密码对话框代码已编译，但按仓库规矩未启动真实窗口。
- v0.6.0 进度阶段：`--gui-selftest final2.zip out.bmp docs/ busy` 离屏渲染进度浮层
  （42% 进度条、取消按钮、Esc 提示）正常；加入进度/取消钩子后重新构建，ZIP 解压、
  外部 7Z 测试、加密 AES ZIP 测试与 CLI 测试仍返回 0；编译器零警告。取消按钮/密码
  输入框的真实点击流程未由我启动窗口验证。
- v0.7.0 加密创建阶段：`--gui-selftest-encrypt zip/7z <target> <带空格密码> <cwd> hello.txt docs`
  成功创建 AES-256 ZIP 与 7Z（4 个文件）；`7za t` 正确密码返回 0、错误密码返回 2/非零；
  用 Vefurl `--gui-selftest-password extract` 解出创建的两个归档，4 个文件 SHA-256 与源一致。
  `--gui-selftest-password test header.7z 正确密码` 返回 0；错误密码在列表阶段失败并返回 -1。
- v0.8.0 归档编辑阶段：`--gui-selftest-edit rename rename.zip - hello.txt hello-renamed.txt`
  返回 0；Python `zipfile` 确认旧名消失、新名出现、11 个条目且 `testzip()` 为 None；
  `--gui-selftest-edit delete delete.zip - docs` 返回 0，剩余 6 条目且 `testzip()` 为 None；
  加密 `aes.zip` 重命名与 `aes.7z` 删除 docs 后 `7za t` 正确密码均通过。
- v0.9.0 添加阶段：`--gui-selftest-add` 向明文 7Z 添加 `空文件.txt` 与 `中文目录` 后
  `7za t` 通过；向加密 `aes.zip` 添加 `中文目录`、向加密 `aes.7z` 添加 `空文件.txt`
  后 `7za t` 正确密码通过（新文件为 AES 加密）；向 TAR 添加 `空文件.txt` 后 `7za t`
  通过；明文 7Z 添加后含 `空文件.txt`、`中文目录/子目录/你好 世界.txt` 等条目。
- v0.10.0 安装器阶段：`build_installer.ps1` 自动构建并调用 MakeNSIS v3.10 生成
  `dist\Vefurl-Setup-0.10.0.exe`（构建脚本打印大小与 SHA-256）；编译日志显示
  6 个安装页面、3 个语言表、3 个安装组件/1 个必需组件、147 条卸载指令；PE 的
  FileVersion/ProductVersion 为 0.10.0，ProductName 为 Vefurl。**安装向导未启动**。
- v0.11.0 文件夹重命名/搜索阶段：`--gui-selftest-edit rename` 对 `docs`→`documents`
  返回 0，Python `zipfile` 确认旧路径消失、子条目改到 `documents/...`、11 条目且
  `testzip()` 为 None；隐式目录 ZIP（无文件夹条目）`subdir`→`renamed` 后条目为
  `renamed/file.txt`、`renamed/nested/more.txt` 且完整性通过。
  `--gui-selftest final2.zip out.bmp docs/ - readme` 渲染筛选视图：仅显示 `readme.md`
  并显示“筛选: readme”标签，截图已保存为 `assets/vefurl_gui_filter.png`。
- v0.12.0 文本预览阶段：`--gui-selftest-textpreview sample.txt decoded.txt` 返回 0，
  解码结果长度 53 且包含中文、emoji 与多行内容；未知扩展名返回 2（走系统默认程序）。
  `vefurl_cli.exe` 帮助文字已修正为 7Z/TAR 可添加/删除/重命名。内置预览对话框
  未由我启动真实窗口验证。
- v0.13.0 RAR/ISO 阶段：libarchive 测试夹具 `test_read_format_rar_windows.rar`（RAR4）
  与 `test_read_format_rar5_compressed.rar`（RAR5）通过 `--gui-selftest` 离屏渲染 +
  `--gui-selftest-external test` 返回 0；RAR4 解出 3 个文件（16/441/16 字节），选择
  `testdir/test.txt` 解压内容与 bsdtar `-xO` 一致。`test_read_format_iso.iso.Z`
  test/extract 返回 0（空根 ISO）；`test_read_format_iso_joliet.iso.Z` 可渲染列出条目，
  因含符号链接被安全策略拒绝解压/测试（显示明确错误）。含非 ASCII 名称的 RAR 夹具
  `test_read_format_rar_unicode.rar` 列表解析失败并返回 -1（已知限制）。以上依赖
  `C:\Windows\System32\tar.exe` 3.7.2，CLI 仍不支持 RAR/ISO。
- v0.14.0 图片预览阶段：`--gui-selftest-imagepreview vefurl_logo_1024.png` 返回 0
  （GDI+ 解码并生成 HBITMAP 成功），非图片 `.svg` 返回 2；ZIP/7za/tar 预览在文本
  预览之后、系统默认程序之前尝试内置图片预览。真实图片预览对话框未由我启动窗口验证。
  另加入 bsdtar 输出 UTF-16LE BOM 归一化（legacy RAR Unicode 名称仍可能失败）。
- v0.15.0 暂停阶段：`--gui-selftest final2.zip out.bmp docs/ paused` 离屏渲染确认浮层
  显示“已暂停 · 点击‘继续’恢复”、暂停/取消按钮。bsdtar 名称解码增加 ACP 回退：
  `test_read_format_rar_unicode.rar` 之前返回 -1，现在可渲染列出（0）；因其含符号链接，
  测试仍被安全策略拒绝。真实暂停/继续点击与 7za 进程挂起/恢复未由我启动窗口验证。
- v0.16.0 CLI 外部格式阶段：`vefurl_cli.exe list sample.7z` 返回 0 并列出大小/方法/
  名称；`info sample.tar` 显示 6 条目/4 文件/2 目录；`test test_read_format_rar_windows.rar`
  通过（bsdtar 3 文件）；`extract sample.tar out -q` 解出 4 文件；`test aes.7z -pVefurl!2027`
  通过（7-Zip 4 文件）；`list final2.zip` 仍返回 0。RAR/ISO CLI 同样依赖系统 tar.exe。
- v0.17.0 CLI 密码/参数顺序阶段：`vefurl_cli.exe test aes.zip -pVefurl!2027` 返回 0，
  错误密码返回 1；`list aes.zip -pVefurl!2027` 返回 0；`extract -pVefurl!2027 aes.zip out -q`
  （选项在归档前）返回 0 并解出 4 文件；`test -q sample.tar` 返回 0；`list final2.zip`
  与 `test final2.zip` 仍返回 0；`test aes.7z -pVefurl!2027` 返回 0。
- v0.18.0 CLI 创建阶段：`vefurl_cli.exe create out\aes.zip fixtures\hello.txt
  fixtures\docs -pCreate!pass 2027 -9 -q` 返回 0，生成的 AES ZIP 由 `7za t` 正确密码
  校验通过；`create out\plain.7z ... -9 -q` 与 `create out\aes.7z ... -pSecret!7z -q`
  均返回 0 并通过相应 `7za t`（正确/无密码）；`list out\aes.zip -p...` 返回 0；
  `create out\normal.zip ... -9 -q` 仍走 miniz 返回 0。
- v0.19.0 header-encrypted 创建阶段：`--gui-selftest-encrypt 7z gui_h.7z "Head pass 2027"
  fixtures hello.txt docs` 返回 0；`7za l` 不带密码读取失败（退出码 255，提示输入密码），
  带正确密码返回 0；`--gui-selftest-password test gui_h.7z "Head pass 2027"` 返回 0
  （GUI 打开加密文件名的 7Z 时用内存中密码种子）。`create cli_h.7z hello.txt
  -p"Cli head 2027" -q` 返回 0，`7za l` 同样需要密码；无密码 `create cli_plain.7z`
  可无密码列出；加密 ZIP 创建仍正常。
- v0.20.0 列排序阶段：`--gui-selftest final2.zip sort_size_asc2.bmp "docs/sub dir/" sort:1:0`
  与 `sort:1:1` 返回 0；截图中升序为 random.bin (29.3 KB) → data.bin (50.0 KB)，
  表头“大小”显示 ▲ 箭头；`sort:4:1` 也渲染成功。真实表头点击未由我启动窗口验证。
- v0.21.0 快速解压与 ZIP I/O 修复：新增右键“解压到当前文件夹 / 解压到归档同名文件夹”
  与 `--gui-selftest-quick <archive> <0|1>`。同时修复 `G.ar = na` 拷贝后
  `mz_zip_archive.m_pIO_opaque` 仍指向栈上旧结构、导致 GUI ZIP 解压/测试访问
  已失效 miniz 读取回调状态的问题（现在把 m_pIO_opaque 重新指向 `&G.ar.zip`）。
  `--gui-selftest-quick quick\zipmode1\sample.zip 1` 返回 0，解出 7 个文件；
  mode 0 返回 0，归档同级目录得到 4 个根文件；TAR mode 1 解出 4 个文件。
- v0.22.0 压缩级别阶段：`--gui-selftest-rewrite level0.zip repeat.txt - 0` 与
  `... level9.zip repeat.txt - 9` 返回 0；同一个 102,400 字节可压缩文件在 level 0
  的压缩后大小为 102,400（Store），level 9 为 116 字节（Deflate）。`--gui-selftest`
  的 `level:3` 参数截图确认主页“压缩级别 3”与归档工具栏“级别 3”按钮。真实按钮点击
  与加密压缩 `-mx` 未由我启动窗口验证。
- v0.23.0 ZIP 注释阶段：`--gui-selftest-comment sample.zip "Hello ZIP 注释 v0.23"`
  返回 0；Python `zipfile` 读取注释为对应 UTF-8 字节，11 个条目且 `testzip()` 为
  None。再运行 `--gui-selftest-comment sample.zip -` 返回 0，注释清空且 `testzip()`
  仍为 None，CLI list 仍返回 0。真实右键注释对话框未由我启动窗口验证。
- v0.24.0 多行注释阶段：`--gui-selftest-comment sample.zip "第一行 ZIP 注释`n第二行 line2"`
  返回 0；Python `zipfile.comment` 读到含换行的对应 UTF-8 字节，11 条目且
  `testzip()` 为 None；随后 `--gui-selftest-comment sample.zip -` 返回 0 清空注释。
  新的可编辑多行对话框（保存/取消、UTF-8 字节上限检查）未由我启动窗口验证。
- v0.25.0 独立解压线程阶段：`gui_do_extract` 的内建 ZIP 路径改用
  `gui_execute_plan_threaded`（CreateThread + 原子进度/暂停/取消）；线程创建失败回退
  同步 `gui_execute_plan`。`--gui-selftest-quick` 的 ZIP mode1 在无窗口路径下经工作
  线程返回 0，解出 7 文件；TAR 路径仍同步 helper，返回 0 解出 4 文件。真实窗口的
  线程暂停/取消交互未由我验证。
- v0.26.0 拖出阶段：`--gui-selftest-drag final2.zip docs/readme.md`、`docs`（文件夹）、
  `sample.tar docs/readme.md`、`sample.7z docs/readme.md` 均返回 0，输出
  `drag_items=1 ole_ok=1 all_exist=1`；文件夹拖出临时目录含 3 个文件和 `docs\sub dir`。
  归档工具栏离屏渲染确认新增“解压到当前文件夹”按钮且不与其他按钮重叠。真实
  `DoDragDrop` 拖到桌面/资源管理器未由我启动窗口验证。
- v0.27.0 提示/设置阶段：`--gui-selftest final2.zip toast_test.bmp docs/ toast` 离屏
  渲染确认底部“解压成功”toast；主页离屏渲染确认新增“设置”按钮。
  `--gui-selftest-quick fresh\sample.zip 0 autoclose` 返回 0 并输出
  `auto_close_pending=1 toast=1`（模拟开启自动关闭设置，确认 toast 到期关闭标志被置位）；
  普通拖出 selftest 仍返回 0。真实拖动时是否不再出现“正在解压”、toast 1.5 秒后自动
  关闭及设置持久化未由我启动窗口验证。
- v0.27.1 拖拽延迟解压修复：`VfDataObject` 改为懒加载 `CF_HDROP`，`DoDragDrop` 先
  立即启动，目标调用 `GetData(CF_HDROP)` 时才执行静默解压并返回 HDROP。拖出 selftest
  在原有 `drag_items=1 ole_ok=1 all_exist=1` 之外新增 `lazy_ok=1`，ZIP 文件/文件夹、
  TAR、7z 均返回 0。这样修复了“拖拽时无拖拽光标、拖了没用”的时序问题；真实桌面/
  资源管理器拖放仍未由我启动窗口验证。
- **按仓库规矩，带窗口的 GUI 进程未由代理直接启动**。真实窗口里的鼠标拖动、原生文件
  对话框、用默认程序预览、拖放和流畅动画需要你运行 `dist\vefurl.exe` 实机确认。

## 性能基准

2027-01-01 在本机用 [`tools/benchmark.ps1`](tools/benchmark.ps1) 测得（Vefurl
0.25.0，149 个文件，16,372,743 字节，3 次中位数）：Vefurl ZIP 创建 **0.215 s** /
7za **0.184 s**；解压 **0.126 s** / **0.111 s**；测试 **0.070 s** / **0.022 s**。
Vefurl ZIP 8,977,751 字节，7za ZIP 8,976,692 字节，7za 7Z 8,943,874 字节；
两边解压结果与语料树摘要一致。**本机未安装 Bandizip，未做 Bandizip 对比，也未测
GUI 启动/内存**；完整环境、原始样本与局限见 [`BENCHMARK.md`](BENCHMARK.md)。

## 后续方向

1. 多格式内核：补充 WIM 等格式；改进 bsdtar 的 Unicode 名称/符号链接处理；让 CLI 也支持外部格式。
2. 分卷压缩；把 ZIP 测试/创建等其余路径也迁移到独立工作线程；解压过滤器/高级选项。
3. PDF/视频等更多预览；拖拽排序、归档注释。
4. 安装器代码签名/自动更新（可选）；更多基准场景（大文件、加密归档、GUI 启动/内存、Bandizip 有安装环境时对比）。

## 许可证

- Vefurl 源码：MIT（见 `LICENSE`）。
- miniz：MIT / public domain（见 `third_party/miniz/LICENSE`）。
- Vela：Apache-2.0（见 `third_party/vela/LICENSE.txt`）。
- 7-Zip Extra：LGPL 2.1+（见 `third_party/7zip/License.txt`）。
