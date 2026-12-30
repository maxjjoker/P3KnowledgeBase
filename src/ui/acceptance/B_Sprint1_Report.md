# P3 知识库系统 · B 第一轮（S1-02）验收报告

| 项目 | 内容 |
|---|---|
| 成员 | B（编辑预览与图谱界面）：高傲凌 |
| 轮次与任务 | Sprint 1 · S1-02「B 用 Mock 做编辑与预览」 |
| 工作分支 | `sprint1-高傲凌`（基于 A 基线提交 `d4d298a`） |
| 对齐基线 | A 在四人小群 9:31 发的 `P3KnowledgeBase.zip`；SHA-256 `C30788EB973CAE43C9F84AD96201D56DBDA4B3D8471983DD7331A65CB89AC95D` |
| 交付状态 | B 的编辑预览面板已实现并接入 `p3::NoteEditor` 契约，已编译、自动测试、实际界面验收；本地分支已提交，等 A 合入 `main` 联调（B 未自行打 `sprint1` 标签） |
| 日期 | 2026-12-29 |

## 1. 任务要求与完成情况

| 要求 | 实际完成与证据 |
|---|---|
| 按 A 的共享接口实现编辑面板 | `NoteEditorPanel` 同时继承 `QWidget` 与 `p3::NoteEditor`；`setMarkdown(QString)` 与 `markdown() const` 直接 override `include/p3/Contracts.h` 中的纯虚接口。自动用例通过 `p3::NoteEditor&` 指针调用并核对结果 |
| 用 Mock 笔记接收正文 | 默认验收正文按 A 的 `SPEC.md` 首轮 B 模块验收：`# Qt 事件循环\n- 处理队列中的事件`。`setMarkdown` 将其显示在左侧原文区，UI 截图 01 |
| 可编辑原文 | 左侧为可写的 `QPlainTextEdit`；自动用例通过真实 `QTextCursor` 把首行标题改成 `# Qt 实训`，检查编辑后的文本 |
| 显示 Markdown 预览 | 点击“刷新预览”后通过 Qt 6 自带 `QTextDocument::setMarkdown` 渲染。标题为真实 heading level 1，列表项为真实 `QTextList`，不是把 `#`/`-` 原样贴到右侧。截图 02、自动用例 2 |
| 用“刷新预览”按钮触发渲染 | `refreshPreviewButton` 的 `clicked` 连接 `refreshPreview()`；QtTest 用 `QTest::mouseClick` 真实点击按钮并通过 |
| 修改文本后 `markdown()` 返回编辑后的正文 | 修改标题后 `markdown()` 精确等于 `# Qt 实训\n- 处理队列中的事件`，且 `previewRefreshed` 回传信号携带的也是这份当前正文；自动用例 3 |
| 改标题后确认预览同步更新 | 改成 `# Qt 实训` 后尚未刷新时，旧预览仍为“Qt 事件循环”且状态为“待刷新”（截图 03）；再次点击后预览变为 H1“Qt 实训”、列表保留（截图 04）。主程序回执从 20 字符旧稿变为 18 字符新稿 |
| 交给 A 合入所需信息 | 分支名、基线、改动清单、嵌入方式、实际构建/测试结果、人工复测步骤均在本文与 `src/ui/README.md` |

## 2. 验收样例说明：A 的 SPEC 与老师原提示词

- 老师《P3知识库系统_四人分工与Agent提示词》的 S1-02 派单示例是 `# Qt 信号槽`、空行、`- 信号与槽的连接`，并要求把标题改成 `Qt 实训`。
- A 发来的共享基线 `SPEC.md` 第 43 行将首轮 B 模块 Mock 定为 `# Qt 事件循环` 与 `- 处理队列中的事件`（两行）。A 的 9:31 群消息要求大家以该 `SPEC.md` 和 `Contracts.h` 为准、验收时改标题确认预览更新。
- 因此：**界面验收截图采用 A 的 SPEC 基准**（事件循环两行，标题改成“Qt 实训”）；同时 `acceptance/mocknote.h` 保留老师原始 Mock，自动用例 `teacherPromptSampleRemainsSupported` 证明同一面板渲染老师样例的 H1“Qt 信号槽”和列表“信号与槽的连接”也通过。共享接口、实现和产品行为不依赖选用哪份 Mock。

如果 A 希望正式截图改回老师原样例，只需把 `acceptance/main.cpp` 的 `P3Acceptance::mockMarkdown()` 换成 `teacherPromptMockMarkdown()` 后重跑 `--capture`；面板实现及 `p3::NoteEditor` 契约无需改动。

## 3. 交付文件与修改边界

B 在 `src/ui/` 新增以下内容，未改 A/C/D 的既有文件：

```text
src/ui/
├── noteditorpanel.h                   // NoteEditorPanel : QWidget, p3::NoteEditor
├── noteditorpanel.cpp                 // 界面实现
├── CMakeLists.txt                     // p3_ui 静态库，PUBLIC 链接 p3_contracts、Qt6::Widgets
├── README.md                          // 给 A 的嵌入方式、契约行为、边界、复测命令
└── acceptance/                        // 仅在模块内验收，不属产品主窗口
    ├── CMakeLists.txt                 // 独立验收入口，复用仓库 include/p3/Contracts.h
    ├── mocknote.h                     // SPEC Mock + 老师原始 Mock
    ├── main.cpp                       // Mock 验收窗口 + --capture 流程
    ├── tst_noteditorpanel.cpp         // 6 个自定义 QtTest 用例
    ├── B_Sprint1_Report.md            // 本报告
    └── evidence/
        ├── 01_mock_loaded.png
        ├── 02_preview_refreshed.png
        ├── 03_title_edited.png
        ├── 04_title_preview_refreshed.png
        ├── build_configure.log
        ├── build_compile.log
        ├── test_log.txt
        └── capture_log.txt
```

`git diff --name-status main..sprint1-高傲凌` 只会列出 `src/ui/` 下新增的文件；A 的顶层 `CMakeLists.txt`、`README.md`、`SPEC.md`、`include/p3/Contracts.h`、`src/app/` 均保持基线原样。因此 B 的独立验收构建入口是 `src/ui/acceptance/CMakeLists.txt`；合入后由 A 在自己的顶层接入 `src/ui` 并链接。

## 4. 实际构建与自动验收

### 4.1 环境

| 项目 | 实际值 |
|---|---|
| 系统 | Windows 11 x64 |
| Qt | 6.8.3（MinGW 64-bit），路径 `C:/Qt/6.8.3/mingw_64` |
| 编译器 | MinGW-w64 GCC 13.1.0（x86_64-posix-seh-rev1） |
| CMake / Ninja | CMake 4.5.1 / Ninja 1.13.2 |
| 源目录 | `D:\P3KnowledgeBase`（A 基线 + B 的 `src/ui`；ASCII） |
| 独立验收构建目录 | `D:\P3KnowledgeBase_build`（新建的空目录，ASCII） |

### 4.2 干净配置和编译

实际执行：

```powershell
cmake -S D:\P3KnowledgeBase\src\ui\acceptance -B D:\P3KnowledgeBase_build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64
cmake --build D:\P3KnowledgeBase_build
```

结果：配置成功；完整编译日志 `evidence/build_compile.log` 显示 12 个动作全部成功，包括 MOC、编译、构建 `p3_ui` 静态库、链接 `p3_b_editor_preview.exe` 和 `p3_b_editor_tests.exe`，退出码 0，无编译警告。日志中 `Could NOT find WrapVulkanHeaders` 是 Qt 配置的可选 Vulkan 头探测提示，不影响 Widgets 构建。

> 过程记录（可供 A 写入 `Sprints.md`）：在拿到 A 基线之前，B 的首版独立验收曾因 `snapshot(const QString&)` 为 const 成员却调用非 const 的 `QWidget::grab()` 而编译失败；去掉 const 后通过。对齐 A 的真实 `Contracts.h` 后这次干净构建一次通过。该错误与修正真实发生，未隐去。

### 4.3 自动测试

实际命令：`D:\P3KnowledgeBase_build\p3_b_editor_tests.exe -o -,txt`（正常 Windows 平台；完整输出见 `evidence/test_log.txt`）。

实际结果：**Totals: 8 passed, 0 failed, 0 skipped**。含 6 个自定义用例和 `initTestCase` / `cleanupTestCase`。

| 自动用例 | 覆盖内容 |
|---|---|
| `loadsMockAndWaitsForPreview` | 通过 `p3::NoteEditor&` 指针调用 `setMarkdown`，确认 `markdown()` 精确返回 SPEC 的两行 Mock；左侧显示原文；初始待刷新、右侧未渲染、加载本身不发射回传信号 |
| `refreshRendersHeadingAndBulletList` | `QTest::mouseClick` 点击刷新；信号一次且参数为完整原文；H1 为“Qt 事件循环”、列表项“处理队列中的事件”为真实 `QTextList`，`#`/`-` 渲染标记不出现在预览文字中 |
| `buttonClickRefreshesEditedTitleAndSubmitsCurrentBody` | 仅替换第一行标题为 `# Qt 实训`；刷新前待刷新、预览仍旧、未发射信号；点击后 `markdown()` 与信号参数都是 `# Qt 实训\n- 处理队列中的事件`，预览同步且列表保留 |
| `changingBackToRenderedTextClearsPending` | 改回上次已渲染内容后状态回到“已同步”，覆盖防误报边界 |
| `teacherPromptSampleRemainsSupported` | 老师原 S1-02 的“Qt 信号槽 + 空行 + 列表”同样渲染为 H1 与列表，说明兼容原提示词样例 |
| `emptyMarkdownIsHandled` | 空正文可刷新，信号回传空字符串，状态“已同步”，不崩溃 |

## 5. 嵌入方式（给 A）

A 的顶层已有 `p3_contracts`。合入时：

```cmake
add_subdirectory(src/ui)
target_link_libraries(P3KnowledgeBase PRIVATE p3_ui)
```

```cpp
#include "noteditorpanel.h"

auto *panel = new NoteEditorPanel(parent);   // 具体 QWidget
layout->addWidget(panel);

p3::NoteEditor *editor = panel;              // 通过共享契约调用
editor->setMarkdown(note.markdown);          // A 在 read/load 成功后传入真实正文
QString unsavedText = editor->markdown();    // A 保存时取编辑区当前完整文本

// 可选：B 的手动预览通知；只说明用户刷新了预览，不是存储成功。
connect(panel, &NoteEditorPanel::previewRefreshed,
        receiver, [](const QString &markdown) { /* ... */ });
```

`p3_ui` 的目标定义在 B 自己的 `src/ui/CMakeLists.txt`，`PUBLIC` 携带 `p3_contracts`、`Qt6::Widgets` 和 `src/ui` 头文件路径。B 没有改 A 顶层 CMake；A 合入时只需加上述两行。面板可整体放入 A 的编辑工作区；A 负责列表、导航、保存和窗口装配。

## 6. 实际操作步骤与截图证据

独立验收窗口由 `p3_b_editor_preview.exe` 启动，标题为“P3 知识库 · B 编辑与预览验收（S1-02）”；顶部标注“实现 p3::NoteEditor · Mock 独立验收 · 不访问存储、图谱或主窗口装配”。四张 PNG 均由实际运行窗口的 `QWidget::grab()` 保存（Windows 正常平台，2 倍 DPI，实际 2480×1560）。

1. **初始加载**：左侧是 Mock 两行 `# Qt 事件循环`、`- 处理队列中的事件`；右侧显示点击刷新的占位提示；状态“待刷新”；底部“主程序接口回执：尚未收到预览正文”。

   ![初始 Mock 原文，待刷新](evidence/01_mock_loaded.png)

2. **点击“刷新预览”**：右侧显示大号加粗 H1“Qt 事件循环”和圆点列表“处理队列中的事件”；状态绿色“已同步”；底部绿色回执“主程序接口回执：已收到当前正文（20 个字符）· 首行 # Qt 事件循环”。

   ![首次刷新：标题和列表渲染，主程序收到 20 字符原稿](evidence/02_preview_refreshed.png)

3. **只改标题，先不刷新**：左侧第一行改为 `# Qt 实训`；右侧仍是旧的“Qt 事件循环”；状态变橙“待刷新”；底部回执仍是上一次的 20 字符。`markdown()` 自动用例已确认此时返回新正文，而预览未偷偷自动同步。

   ![标题改为 Qt 实训，尚未刷新，旧预览保留](evidence/03_title_edited.png)

4. **再次点击“刷新预览”**：右侧 H1 同步为“Qt 实训”，列表“处理队列中的事件”保留；状态恢复“已同步”；底部回执变为“主程序接口回执：已收到当前正文（18 个字符）· 首行 # Qt 实训”。字符数 20→18 说明交给主程序的是改后的当前正文，而不是写死的显示文本。

   ![再次刷新：预览同步 Qt 实训，主程序收到 18 字符新稿](evidence/04_title_preview_refreshed.png)

## 7. 给 A 的合入核对与本轮边界

1. 分支 `sprint1-高傲凌`，基线 `d4d298a`；B 的提交说明包含 `S1-02`、改动和测试结论。A 可用交付包中的补丁/完整工程快照合入，再由 A 编译主程序、打 `sprint1` 标签。
2. 合入后 A 需在顶层加 `add_subdirectory(src/ui)` 和 `target_link_libraries(P3KnowledgeBase PRIVATE p3_ui)`；B 按边界未改顶层，所以 B 分支持久化代码的构建验证入口是独立验收 CMake，而非 A 原骨架的 exe。
3. **B 本轮没有完成也不声称完成**：真实读写笔记、`NoteStore`、笔记列表交互、`NoteNavigator::openNote` 的应用接线、新建/保存/重开主流程、双链/反链/搜索/图谱/附件、main 合并与 sprint1 标签。
4. 关于 SPEC 的“B 首轮交付：以 Mock 数据独立演示列表交互、编辑与 Markdown 预览”：A 的 9:31 群消息把 B 本轮直接任务写为 **S1-02 编辑预览**，本交付据此只完成单篇 Mock 的编辑预览面板，没有自行改 A 的 `noteList` 或实现未冻结的列表/导航交互。如果 A 需要 B 在下一单补 Mock 笔记列表与可注入的 `NoteNavigator`，请把列表结构和点击行为冻结后派给 B；现有 `NoteEditorPanel` 与 `p3::NoteEditor` 可原样复用。
5. 原始老师提示词 Mock 与 A SPEC Mock 不同这一点已保存在第 2 节与兼容自动测试中；本套验收记录以 A 的 SPEC 为准，便于团队联调。

## 8. 人工复测

1. 在 B 分支确认 `git status` 干净，`git branch --show-current` 为 `sprint1-高傲凌`。
2. 按 `src/ui/README.md` 的命令或直接使用已配置的 `D:\P3KnowledgeBase_build` 再构建。
3. 运行 `p3_b_editor_tests.exe`，确认 `Totals: 8 passed, 0 failed`。
4. 运行 `p3_b_editor_preview.exe`，人工做第 6 节 4 步；核对原文、状态、标题/列表、字符数 20→18。
5. 或运行 `p3_b_editor_preview.exe --capture D:\P3KnowledgeBase\src\ui\acceptance\evidence` 重建四张截图；`capture_log.txt` 应有四张 PNG 的实际像素尺寸。
