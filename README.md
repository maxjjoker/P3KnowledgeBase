# P3 知识库系统 · 0.5.0 · 本机双进程

[三轮交付记录](HISTORY.md) · [提交说明](START_HERE.md) · [安装包构建](packaging/README.md) · [本次复测](验收记录.txt)

Qt Creator 打开根目录的 CMakeLists.txt 即可。命令行构建需将 CMake、Ninja 加入 PATH。建议解压到简短的英文路径，例如 D:\P3Source。

[SQLite 运行时自检说明](sprint3/reports/0.4.1/自检说明.txt) · [新增界面](sprint3/reports/0.4.1/SQLite.png) · [插件对照记录](sprint3/reports/0.4.1/driver-comparison.txt)

先看 [双进程运行与分工](START_HERE.md)。构建前端会一并生成 P3Server。启动时可附加 `--show-sql`，也可以点击主窗口左下角的“SQLite 自检”。

本地 Markdown 笔记应用，支持编辑、预览、中文全文搜索、双链、反链、力导向图谱、图片和 PDF 附件。笔记保存在库根目录，附件放在 `attachments/`，SQLite 索引由已保存的 Markdown 在内存中重建。迁移时复制整个库即可。

![真实主窗口与附件预览](sprint3/reports/0.4/03-attachment.png)

## 运行

配套的 Windows 64 位包解压后，双击「运行示例.cmd」打开四篇演示笔记，双击 `P3KnowledgeBase.exe` 打开个人笔记库。使用本地可写目录，编辑示例会改动该副本。首次打开个人库为空，按 Ctrl+N 新建笔记。鼠标悬停在左上角「本地知识库」可查看目录。

## 管理笔记

- 左侧切到「笔记」，右键点击标题。选中笔记后也可按 F2 重命名、Delete 删除。删除默认取消，弹窗按篇统计其他来源并列出最多三篇。确认后移入本库回收站，保留附件和其他笔记原来的双链。
- 从左下角「回收站」按删除时间选择一条记录，点「恢复笔记」。同名文件不会被覆盖。若先改现有标题再恢复旧版，请核对引用方向。
- 改名同步处理现存笔记里的所有匹配双链。普通文字和回收站副本保留原样。图谱按原文识别双链，代码块中的有效标记也计入。
- 使用新目录解压。请备份整库并保留 `attachments`、`.trash` 和所有 Markdown。改名期间不要从外部同时编辑文件。使用说明书、ABCD 答辩稿和四人速查表的 Word 与 PDF 版本在 `docs` 目录。

[本版验收、界面截图和已知限制](sprint3/reports/0.4/README.md)

## 从源码构建

需要 CMake 3.21+、C++17、Qt 6 Widgets、Network、SQL 和 QSQLITE。测试另需 Qt Test。Qt Creator 打开根目录 `CMakeLists.txt`。本次在 Windows 11 使用 Qt 6.8.3 MinGW 64 位、MinGW 13.1、Ninja。命令行示例在工程根目录执行，按本机修改安装位置。

```powershell
$qt = 'D:\Qt\6.8.3\mingw_64'
$mingw = 'D:\Qt\Tools\mingw1310_64'
$env:Path = "$mingw\bin;$qt\bin;$env:Path"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DP3_BUILD_APP_TESTS=ON "-DCMAKE_PREFIX_PATH=$qt" "-DCMAKE_CXX_COMPILER=$mingw\bin\g++.exe"
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
$demo = Join-Path (Get-Location) ('build-demo-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath 'tests/fixtures/sprint3/library' -Destination $demo -Recurse
& .\build\P3KnowledgeBase.exe --library $demo
```

复测重启时只重复最后一行。导入测试用 `tests/fixtures/sprint3/input/图谱 样例.png`。默认运行时不传 `--library`。指定目录时须已存在。

## 四组检查

顶层 CTest 覆盖接口和主窗口，各模块还有独立用例。在上述 PowerShell 中执行以下命令。

```powershell
.\sprint3\check.ps1 -Role All -Qt $qt -MinGW $mingw
```

可将 All 换成 A、B、C 或 D。脚本分别生成 `build-s3-A` 到 `build-s3-D`，测试不改原始四篇样例。若本机不允许脚本，分别在 `.`、`src/ui/acceptance`、`src/core`、`src/storage` 四个源码目录运行上面的 configure、build 和 ctest 命令，每组用不同构建目录，只有顶层传 `P3_BUILD_APP_TESTS=ON`。

## 使用和限制

| 动作 | 操作 |
| --- | --- |
| 新建、保存 | Ctrl+N、Ctrl+S。文件名去掉 .md 是笔记 ID |
| 搜索 | Ctrl+K 输入后回车。修改关键词会清除旧命中，回车重新查询 |
| 预览 | Ctrl+Enter 或点「刷新预览」。预览和保存各自独立 |
| 双链与反链 | 用 `[[笔记标题]]`，点击预览中的蓝色双链打开。反链和图谱读取已保存版本 |
| 附件 | 将光标移到插入位置，导入 PNG、JPG、JPEG 或 PDF，保存并刷新预览，点击绿色链接交给系统阅读器 |
| 图谱 | 点击节点跳转，滚轮或按钮缩放，拖动空白处平移，复位查看全图 |

- 附件链接使用 `[附件](attachments/32位小写十六进制文件名.png)` 形式。只对标题和 Markdown 正文索引。只打开可信附件，系统需要相应阅读器。导入后若放弃编辑，已复制的文件仍在库内。
- 磁盘正文已变更时会拒绝覆盖，先复制草稿，再切换并重新打开笔记核对。没有跨设备同步或自动合并。后台处理文件和索引，前端同步等待应答。大库或大文件操作可能短时阻塞窗口。
- [演示与答辩](sprint3/Demo.md) · [分工](Tasks.md) · [规格](SPEC.md) · [迭代](Sprints.md) · [验收证据及未测项](sprint3/reports/A/README.md)
