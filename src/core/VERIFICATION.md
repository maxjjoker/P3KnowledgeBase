# S1-03 交付与验收记录（C：双链解析与图谱核心）

## 1. 本轮范围

- 任务：Sprint 1 **S1-03　C 提取双链目标标题**，按仓库 `SPEC.md` 与 `include/p3/Contracts.h` 实现。
- 接口：实现 `p3::LinkExtractor` 的 `QStringList extractLinks(const QString& markdown) const override`。
- 纯文本解析，不依赖窗口、文件系统或笔记库，可脱离应用独立验收。
- 未包含（留待后续轮次派单）：目标匹配、关系边、反向链接、力导向布局。

## 2. 文件清单与修改边界

| 路径 | 说明 |
|---|---|
| `src/core/MarkdownLinkExtractor.h` | 具体实现类声明：`p3::MarkdownLinkExtractor final : public p3::LinkExtractor` |
| `src/core/MarkdownLinkExtractor.cpp` | 唯一实现文件，按 `SPEC.md` 契约实现 `extractLinks` |
| `src/core/tests/test_markdown_link_extractor.cpp` | 模块内 QtTest 验收（6 个用例，含初始化/清理共 8 项） |
| `src/core/tests/s1_03_result.txt` | 本次实跑保存的测试输出 |
| `src/core/CMakeLists.txt` | 仅用于 C 模块独立验证的脚本，不替代 A 的顶层 `CMakeLists.txt` |
| `src/core/VERIFICATION.md` | 本记录 |

未修改 `include/p3/Contracts.h`、`SPEC.md`、顶层 `CMakeLists.txt`、`src/app/`、`README.md`；若 A 需要把 C 模块编入主程序，按下文第 6 节接入。

## 3. 行为约定（按 SPEC.md）

| 规则 | 约定 |
|---|---|
| 标记语法 | 从整段 Markdown 源文提取 `[[笔记标题]]`；取 `[[` 与其后最近一个 `]]` 之间的文本 |
| 空白处理 | 标题用 `trimmed()` 去首尾空白（含全角空格等 Unicode 空白）；中间空格原样保留 |
| 无效标题 | 空标题（`[[]]`、`[[   ]]`）、未闭合标记（`[[未闭合`）跳过；集成后的版本检查标记内的原始内容，任意位置含 `[`、`]`、`\n` 或 `\r` 均跳过 |
| 畸形嵌套 | 如 `[[未闭合 [[正常]]`，外层开头作废，从内层 `[[` 恢复识别（若四人认为应全部跳过可改为直接丢弃，见第 7 节） |
| 去重 | 按 `QString::toCaseFolded()` 折叠去重，保留首次出现的写法和顺序 |
| 输出 | `QStringList`，按首次出现顺序；空正文或无命中返回空列表；目标是否存在不影响提取结果 |

## 4. 环境与复测方法

- 环境：Qt 6.8.3 (mingw_64) / GCC 13.1.0 / CMake 4.5.1 / QtTest，Windows 11。
- 从干净构建目录配置、编译、运行（在仓库根目录执行）：

```bash
export PATH="/d/Qt/Tools/mingw1310_64/bin:/d/Qt/6.8.3/mingw_64/bin:$PATH"
cmake -S src/core -B build-core -G "MinGW Makefiles" \
      -DCMAKE_PREFIX_PATH="D:/Qt/6.8.3/mingw_64" -DCMAKE_BUILD_TYPE=Debug
cmake --build build-core
./build-core/p3_core_test.exe -o build-core/result.txt,txt
cat build-core/result.txt
```

也可以 `cd build-core && ctest --output-on-failure`。验收数据已留存为 `src/core/tests/s1_03_result.txt`。

## 5. 实际结果

`src/core` 独立配置与编译均无错误、无警告；测试 **8 passed, 0 failed, 0 skipped**（9 ms）；`ctest` 1/1 通过。同时验证了 A 的顶层工程在未修改状态下仍可干净编译。

测试输出原文（`src/core/tests/s1_03_result.txt`）：

```text
Config: Using QtTest library 6.8.3, Qt 6.8.3 (x86_64-little_endian-llp64 shared (dynamic) release build; by GCC 13.1.0), windows 11
QINFO  : TestMarkdownLinkExtractor::specSample() 输入: [[信号槽]] [[ 事件循环 ]] [[信号槽]] [[]] [[未闭合
QINFO  : TestMarkdownLinkExtractor::specSample() 输出: 信号槽 / 事件循环
PASS   : TestMarkdownLinkExtractor::specSample()
QINFO  : TestMarkdownLinkExtractor::emptyAndWhitespaceInput() 空正文与纯空白正文: 输出均为 <空>
PASS   : TestMarkdownLinkExtractor::emptyAndWhitespaceInput()
QINFO  : TestMarkdownLinkExtractor::dedupCaseFoldedKeepsFirstSpelling() 输出: Qt / 信号槽
PASS   : TestMarkdownLinkExtractor::dedupCaseFoldedKeepsFirstSpelling()
QINFO  : TestMarkdownLinkExtractor::invalidTitlesSkipped() 输出: 正常
PASS   : TestMarkdownLinkExtractor::invalidTitlesSkipped()
QINFO  : TestMarkdownLinkExtractor::malformedOuterOpenerRecoversInnerLink() 输入: [[未闭合 [[正常]]
QINFO  : TestMarkdownLinkExtractor::malformedOuterOpenerRecoversInnerLink() 输出: 正常
PASS   : TestMarkdownLinkExtractor::malformedOuterOpenerRecoversInnerLink()
PASS   : TestMarkdownLinkExtractor::plainMarkdownWithoutLinks()
PASS   : TestMarkdownLinkExtractor::cleanupTestCase()
Totals: 8 passed, 0 failed, 0 skipped, 0 blacklisted, 9ms
```

SPEC.md「首轮联调与验收 · C 模块」核对：输入 `[[信号槽]] [[ 事件循环 ]] [[信号槽]] [[]] [[未闭合`，实际输出依次为 `信号槽`、`事件循环`；空正文返回空列表。全部符合。

## 6. 给 A 的接入方式（不改 C 实现，只改 A 负责的文件）

`src/core/CMakeLists.txt` 已提供静态库目标 `p3_core`（导出 `src/core` 与 `include` 头文件路径，链接 `Qt6::Core`）。A 在顶层 `CMakeLists.txt` 增加：

```cmake
add_subdirectory(src/core)
target_link_libraries(P3KnowledgeBase PRIVATE p3_core)
```

应用侧构造并持有：

```cpp
#include "MarkdownLinkExtractor.h"
// ...
p3::MarkdownLinkExtractor linkExtractor;
QStringList targets = linkExtractor.extractLinks(note.markdown); // 后续用于双链导航/图谱
```

若 A 更倾向直接把源文件加入 `P3KnowledgeBase`，加入 `src/core/MarkdownLinkExtractor.cpp` 与 `.h` 即可（仅依赖 `Contracts.h` 和 Qt6::Core）。`src/core/CMakeLists.txt` 里的 `find_package(Qt6 ... Test)` 在父工程中重复调用无副作用；如不想让主工程启用测试，可在父工程设 `BUILD_TESTING=OFF` 或用 `if(BUILD_TESTING)` 包住测试部分（告知 C 即可调整）。

## 7. 待四人确认的事项

1. `[[未闭合 [[正常]]` 这类「前一个 opener 畸形、后一个完整」的输入：当前从内层恢复识别为 `正常`；若 SPEC 希望整段视为未闭合而全部跳过，请在确认后告知，改动只在 `MarkdownLinkExtractor.cpp` 一处。
2. 标题中连续 `[[` 或 `]]` 之外的零宽字符 / 制表符按 `trimmed()` 原语义处理（制表符在首尾被去掉，中间保留），未做额外归一化。
3. 第二轮目标匹配、关系边、反向链接和力导向布局尚未实现，待 A 按轮次派单后再在 `src/core/` 内扩展，不改动本轮 `LinkExtractor` 契约。

## 8. A 接入记录

主工程通过 `p3_core` 引入此模块。`p3_core` 在主工程中沿用顶层共享的 `p3_contracts`，独立配置 `src/core` 时才加载 QtTest 并构建 `p3_core_test`。第 4 节的独立验证入口仍可使用。首轮主窗口继续使用 B 的编辑预览面板，目标匹配和双链跳转留到下一轮。

集成验收新增了标记内首尾换行用例，原实现会把换行当作可去掉的空白。现先按原始标题内容检查方括号、CR 和 LF，再用去掉首尾空白的标题去重。`[[未闭合 [[正常]]` 仍按 C 的原实现恢复到内层完整标记。原始测试记录保留为可阅读的 UTF-8 文本。

A 使用 Qt 6.8.3、MinGW 13.1 和 Ninja 在 Release 配置下复测。C 的 QtTest 报告 9 通过、0 失败（7 个用例加初始化和清理）。A+B+C 主程序干净构建，Windows 主窗口正常打开和关闭。B 的编辑预览测试套件复跑通过。
