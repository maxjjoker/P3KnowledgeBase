# P3 知识库系统

这是 Sprint 1 的四人集成版本。主窗口使用 B 的 `NoteEditorPanel` 和 D 的 `FileNoteStore`，支持列出、新建、打开和保存本地 Markdown 笔记。C 的双链标题提取已纳入工程构建，首轮可独立验证。

| 文件 | 用途 |
| --- | --- |
| [SPEC.md](SPEC.md) | 四人共用的数据、接口、错误和验收约定。 |
| [include/p3/Contracts.h](include/p3/Contracts.h) | C++ 接口。组员新增模块时链接 `p3_contracts`。 |
| [CMakeLists.txt](CMakeLists.txt) | Qt 6 Widgets 工程入口。 |
| [src/app/MainWindow.cpp](src/app/MainWindow.cpp) | 笔记列表、编辑预览、打开和保存。 |
| [B 的模块验收报告](src/ui/acceptance/B_Sprint1_Report.md) | S1-02 提交 `1571529` 的验收步骤、截图和测试记录。 |
| [C 的模块验收记录](src/core/VERIFICATION.md) | S1-03 双链提取的实现、样例和集成验收。 |
| [D 的模块交付记录](acceptance/S1-04-验收记录.md) | S1-04 原始交付的存储用例和示例库。 |
| [Sprint 1 迭代与验收记录](Sprints.md) | 四人任务、集成修正和复测结果。 |

## 在 Qt Creator 中运行

打开 `CMakeLists.txt`，选择已安装的 Qt 6 桌面 Kit，然后构建并运行。Qt 和编译器应配套使用，例如 Windows 上的 Qt 6.8.3 MinGW 64-bit 和 MinGW 13.1。工程需要 CMake 3.21 或更高版本，以及支持 C++17 的编译器。

## 在 PowerShell 中运行

在项目根目录执行。以下命令用本机 Qt 安装位置举例，其他成员把路径改成各自的安装目录。

```powershell
$qtP3 = 'D:\Qt\6.8.3\mingw_64'
$mingwP3 = 'D:\Qt\Tools\mingw1310_64'
$env:Path = "$qtP3\bin;$mingwP3\bin;$env:Path"

cmake -S . -B build -G Ninja "-DCMAKE_PREFIX_PATH=$qtP3" "-DCMAKE_CXX_COMPILER=$mingwP3\bin\g++.exe"
cmake --build build
& .\build\P3KnowledgeBase.exe
```

首次运行默认使用 Qt 应用本地数据目录下的 `notes` 文件夹。左侧显示当前库的笔记，库目录可在「笔记列表」标题的提示中查看。也可以将 `--library` 指向一个已存在的目录。

```powershell
$demoP3 = Join-Path (Get-Location) ('build-demo-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath 'tests/fixtures/示例库' -Destination $demoP3 -Recurse
& .\build\P3KnowledgeBase.exe --library $demoP3
```

用空库验收时，点击「新建」，输入 `Qt事件循环`，在编辑区写下 `# Qt 事件循环` 和一行列表。点击「刷新预览」核对格式，再点击「保存」。关闭程序，按相同的库目录重新启动，从列表打开笔记核对正文。切换笔记或关闭时，应用会提示处理未保存的修改。

切换编译器或 Qt Kit 时使用新的构建目录。要独立运行 B 的现有 QtTest 用例，在同一 PowerShell 中执行以下命令。

```powershell
cmake -S src/ui/acceptance -B build-b-tests -G Ninja "-DCMAKE_PREFIX_PATH=$qtP3" "-DCMAKE_CXX_COMPILER=$mingwP3\bin\g++.exe"
cmake --build build-b-tests
ctest --test-dir build-b-tests --output-on-failure
```

独立运行 C 的双链提取用例。

```powershell
cmake -S src/core -B build-core -G Ninja "-DCMAKE_PREFIX_PATH=$qtP3" "-DCMAKE_CXX_COMPILER=$mingwP3\bin\g++.exe"
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

独立运行 D 的存储和示例库检查。

```powershell
cmake -S src/storage -B build-storage -G Ninja "-DCMAKE_PREFIX_PATH=$qtP3" "-DCMAKE_CXX_COMPILER=$mingwP3\bin\g++.exe"
cmake --build build-storage
ctest --test-dir build-storage --output-on-failure
```
