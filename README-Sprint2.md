# P3 知识库系统 · Sprint 3 开工包

先看 [开工指南](START_HERE.md) 和 [四人分工与提示词](Tasks.md)。本包可运行第二轮集成版，第三轮开发范围见 [SPEC](SPEC.md)。以下保留第二轮的操作和独立构建方法。


**Sprint 2 集成版**　主窗口支持全文搜索、双链跳转、反链和基础图谱。搜索和关系图在启动、新建或保存成功后从库中的 Markdown 重建。详见 [第二轮验收记录](Sprints.md#sprint-2-迭代与验收记录)。

按下方步骤在 PowerShell 构建后，用以下命令打开三篇第二轮样例的独立副本。复测时使用同一个 `$s2Library` 路径。

```powershell
$s2Library = Join-Path (Get-Location) ('build-s2-demo-' + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath 'tests/fixtures/sprint2' -Destination $s2Library -Recurse
& .\build\P3KnowledgeBase.exe --library $s2Library
```

启动后从左侧「搜索」输入「队列」，打开《Qt入门》。点击「刷新预览」，再点击双链 `[[事件循环]]`。左侧「反链」可返回来源笔记，右侧「图谱」可点击节点打开笔记。

## 工程与验收文件

| 文件 | 用途 |
| --- | --- |
| [SPEC.md](SPEC.md) | 四人共用的数据、接口、错误和验收约定。 |
| [include/p3/Contracts.h](include/p3/Contracts.h) | C++ 接口。组员新增模块时链接 `p3_contracts`。 |
| [CMakeLists.txt](CMakeLists.txt) | Qt 6 Widgets 工程入口。 |
| [src/app/MainWindow.cpp](src/app/MainWindow.cpp) | 笔记列表、编辑预览、打开和保存。 |
| [B 的模块验收报告](src/ui/acceptance/B_Sprint1_Report.md) | S1-02 提交 `1571529` 的验收步骤、截图和测试记录。 |
| [C 的模块验收记录](src/core/VERIFICATION.md) | S1-03 双链提取的实现、样例和集成验收。 |
| [D 的模块交付记录](acceptance/S1-04-验收记录.md) | S1-04 原始交付的存储用例和示例库。 |
| [迭代与验收记录](Sprints.md) | 首轮与第二轮的分工、集成修正和复测结果。 |

## 在 Qt Creator 中运行

打开 `CMakeLists.txt`，选择已安装的 Qt 6 桌面 Kit，然后构建并运行。Qt 和编译器应配套使用，例如 Windows 上的 Qt 6.8.3 MinGW 64-bit 和 MinGW 13.1。工程需要 CMake 3.21 或更高版本、支持 C++17 的编译器、Qt SQL 模块和 QSQLITE 驱动。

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

独立运行 D 的存储、示例库和全文搜索检查。

```powershell
cmake -S src/storage -B build-storage -G Ninja "-DCMAKE_PREFIX_PATH=$qtP3" "-DCMAKE_CXX_COMPILER=$mingwP3\bin\g++.exe"
cmake --build build-storage
ctest --test-dir build-storage --output-on-failure
```

运行 A 的主窗口集成验收。

```powershell
cmake -S . -B build-s2-app-tests -G Ninja -DCMAKE_BUILD_TYPE=Release -DP3_BUILD_APP_TESTS=ON "-DCMAKE_PREFIX_PATH=$qtP3" "-DCMAKE_CXX_COMPILER=$mingwP3\bin\g++.exe"
cmake --build build-s2-app-tests
ctest --test-dir build-s2-app-tests --output-on-failure
```
