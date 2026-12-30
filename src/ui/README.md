# P3 知识库 · B / S1-02：Markdown 编辑与预览面板

> **第二轮入口**：`sprint2-高傲凌` 分支在本文件之后新增 SearchPanel、预览双链 linkActivated、BacklinksPanel、GraphView；接口与接线见 [README_Sprint2.md](README_Sprint2.md)，测试与截图见 [acceptance/B_Sprint2_Report.md](acceptance/B_Sprint2_Report.md)。以下为第一轮原始说明，仍有效。

这是 **B（编辑预览与图谱界面）** 第一轮 `S1-02` 的独立交付模块，已按 A 在 9:31 发到四人小群的基线对齐：

- 基线包：`P3KnowledgeBase.zip`（SHA-256 `C30788EB973CAE43C9F84AD96201D56DBDA4B3D8471983DD7331A65CB89AC95D`）
- 本地 Git 分支：`sprint1-高傲凌`，从 A 基线提交 `d4d298a` 拉出
- 实现边界：只新增/修改 `src/ui/` 及模块内验收样例；没有改 A 的顶层 `CMakeLists.txt`、`README.md`、`SPEC.md`、`include/p3/Contracts.h`、`src/app/` 或 D/C 的目录

面板实现共享头文件里的 `p3::NoteEditor`，用 Mock 正文独立验收。它不读文件，不持有 `NoteStore`、`LinkExtractor`、`NoteNavigator` 或主窗口对象。

## 文件

| 文件 | 用途 |
|---|---|
| `noteditorpanel.h` / `noteditorpanel.cpp` | 可嵌入面板；`class NoteEditorPanel : public QWidget, public p3::NoteEditor` |
| `CMakeLists.txt` | `p3_ui` 静态库，链接 `p3_contracts` 和 `Qt6::Widgets` |
| `acceptance/main.cpp` | Mock 独立验收窗口（不是 A 主窗口） |
| `acceptance/mocknote.h` | A SPEC 的 Mock 正文；另保留老师提示词原始 Mock 作兼容测试 |
| `acceptance/tst_noteditorpanel.cpp` | 6 个自定义 QtTest 用例 |
| `acceptance/CMakeLists.txt` | 独立验收构建入口；复用同一份 `include/p3/Contracts.h` |
| `acceptance/evidence/` | 构建/测试日志、4 张真实界面截图 |
| `acceptance/B_Sprint1_Report.md` | 验收报告、证据、人工复测步骤 |

## 验收 Mock 以哪份为准

- **界面截图和默认独立验收使用 A 的 `SPEC.md` 首轮模块验收样例**：`# Qt 事件循环` 与 `- 处理队列中的事件` 两行。点击“刷新预览”应显示一级标题“Qt 事件循环”和列表“处理队列中的事件”。
- 原《P3知识库系统_四人分工与Agent提示词》的 S1-02 任务正文是“`# Qt 信号槽`、空行、`- 信号与槽的连接`”。B 保留 `teacherPromptMockMarkdown()` 和 `teacherPromptSampleRemainsSupported` 用例，证明同一面板同样能渲染老师原样例。
- 如果 A 希望交付截图改用老师原样例，只需在 `acceptance/main.cpp` 切换常量并重跑 `--capture`；面板实现和冻结接口不变。

## 接口（实现 A 的共享契约）

`include/p3/Contracts.h` 中的每个模块负责人的接口保持原样，B 不修改它。

| 接口 | 所属 | 语义 |
|---|---|---|
| `virtual void setMarkdown(const QString& markdown) = 0` | A 的共享接口；B 实现 | 接收一条笔记正文，替换左侧原文，清空上一篇预览并标记“待刷新”；**不发射** `previewRefreshed`，避免程序化加载被误当成用户提交 |
| `virtual QString markdown() const = 0` | A 的共享接口；B 实现 | 返回编辑区当前完整文本，包括刚修改但尚未刷新/尚未保存的内容。A 用它执行保存 |
| `NoteEditorPanel(QWidget *parent = nullptr)` | B 的具体类 | 创建面板，默认浅色双栏，最小尺寸 680×420 |
| `bool isPreviewPending() const` | B 的额外便利接口 | 当前原文是否还没有最新预览；A 后续可据此决定是否提示未保存 |
| `void refreshPreview()` | B 的槽 | 用 Qt 6 `QTextDocument::setMarkdown(..., MarkdownDialectGitHub)` 渲染当前原文，并发射 `previewRefreshed` |
| `void previewRefreshed(const QString &markdown)` | B 的额外界面信号 | 预览完成时回传渲染所用完整正文；仅表示“刷新了预览”，不代表 `saveNote` 成功 |

按钮 `objectName` 为 `refreshPreviewButton`，原文区 `noteEditor`，预览区 `markdownPreview`，状态 `previewStatusLabel`；只供测试和 QSS 使用。

### 行为约定

- 加载 Mock/笔记后先显示原文，右侧为空并显示提示；点击 **刷新预览** 才渲染。
- 修改原文不会偷偷自动渲染：右侧保留上一次预览，状态变“待刷新”；再次点击后同步并恢复“已同步”。
- 正文改回上次已渲染内容时，状态回到“已同步”；空正文也可刷新并回传空字符串。
- 不自动保存；A 用 `markdown()` 取当前原文。

## 给 A 的嵌入方式

B 不修改顶层构建。A 的顶层已经有 `p3_contracts` 和 `Qt6::Widgets`，合入时加两处：

```cmake
add_subdirectory(src/ui)
target_link_libraries(P3KnowledgeBase PRIVATE p3_ui)
```

```cpp
#include "noteditorpanel.h"

auto *panel = new NoteEditorPanel(parent);   // 具体 QWidget
layout->addWidget(panel);

// 通过共享接口调用，类型是 include/p3/Contracts.h 里冻结的 p3::NoteEditor。
p3::NoteEditor *editor = panel;
editor->setMarkdown(note.markdown);          // A 从 openNote / loadNote 成功后取正文
const QString currentText = editor->markdown(); // A 保存时取未保存文本

// 可选：B 的手动预览完成通知，用于 A 的状态提示/后续上层编排。
connect(panel, &NoteEditorPanel::previewRefreshed,
        this, [](const QString &markdown) { /* 不是已保存通知 */ });
```

A 可以把现有 `noteWorkspace` 的两个占位 tab 替换成这个完整双栏面板，或放入自己的编辑页面；主窗口装配、列表与导航都留给 A，B 没有改 `src/app/`。

## 单独构建和验收（实际跑通）

源码和构建目录用 ASCII 路径，避开旧 moc 的中文路径问题。本机 Windows 11、Qt 6.8.3 MinGW 64-bit、GCC 13.1.0、CMake 4.5.1、Ninja 1.13.2 实际结果：配置成功；12 个编译动作成功；**QtTest 8 passed, 0 failed**（6 个自定义用例 + init/cleanup）。

```powershell
$env:Path = 'C:\Qt\6.8.3\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja-1.13.2;C:\Qt\Tools\CMake-4.5.1\bin;' + $env:Path
$env:QTDIR = 'C:\Qt\6.8.3\mingw_64'

cmake -S D:\P3KnowledgeBase\src\ui\acceptance -B D:\P3KnowledgeBase_build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64
cmake --build D:\P3KnowledgeBase_build

D:\P3KnowledgeBase_build\p3_b_editor_tests.exe
D:\P3KnowledgeBase_build\p3_b_editor_preview.exe

# 重现 4 张截图和主程序回执
D:\P3KnowledgeBase_build\p3_b_editor_preview.exe --capture `
  D:\P3KnowledgeBase\src\ui\acceptance\evidence
```

## 本轮没做的部分（不冒充完成）

- 真实读写笔记文件、`NoteStore` 调用 → D；B 不访问磁盘，不依赖库目录。
- 主窗口的列表/新建/保存/重开主流程与 `openNote` 接线 → A。当前按 A 在 9:31 群消息里派给 B 的 **S1-02 编辑预览** 执行；SPEC 分工表里还提到“列表交互/注入模拟导航器”，本轮派单没有包含它们，B 未改 A 的 `noteList` 或自行定义 `NoteNavigator` 实现，待 A 确认是否下一单。
- 双链、反向链接、关系边、搜索、图谱 → C / B 后续轮次。
- 合入 `main`、打 `sprint1` 标签 → A。B 只在本地 `sprint1-高傲凌` 分支完成提交，等 A 合并联调。

完整验收证据见 [acceptance/B_Sprint1_Report.md](acceptance/B_Sprint1_Report.md)。
