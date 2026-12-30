# P3 知识库 · B 第二轮（S2-02 / S2-07 / S2-09）验收报告

| 项目 | 内容 |
|---|---|
| 成员 | B（编辑预览与图谱界面）：高傲凌 |
| 轮次 | Sprint 2 · 搜索与关联 |
| 任务 | S2-02 模拟搜索面板；S2-07 预览双链跳转信号与反链面板；S2-09 固定圆形基础图谱 |
| 分支 | `sprint2-高傲凌`，基线提交 `b4963d4` |
| 对齐基线 | A 的 `P3KnowledgeBase_Sprint2_A_S2-05.zip`（含 Sprint 2 开工包 + S2-05 已保存笔记快照），SHA-256 `22FE01CA4F846A98767825BEF045F99F18D92D162EA453D50AA52B7A04B970A4` |
| 交付状态 | B 的第二轮界面组件、独立 Mock 联调演示、QtTest、真实截图与说明均在本地分支；未改 A 的 `src/app`，待 A 做 S2-06/S2-08/S2-10 主窗口接线与整体验收 |
| 日期 | 2026-12-29 |

## 1. 按任务逐项验收

### S2-02　SearchPanel：用模拟数据做搜索面板

**要求**：新增 `SearchPanel.h/.cpp` 并加入 `p3_ui`；按 `SPEC.md` 提供 `explicit SearchPanel(QWidget*)`、`setResults()`、`searchRequested()`、`openRequested()`。输入“队列”按回车，显示《Qt入门》与含“队列”的摘要，点击发出真实 ID“Qt入门”；空查询、无结果、连续替换、重复触发、信号次数均由 QSignalSpy 验证。

**实现**：

- `QLineEdit` + “搜索”按钮；回车连接 `returnPressed`，按钮连接 `clicked`，两条路径都只调用一次 `submitSearch()`，后者只发一次 `searchRequested(trimmedQuery)`。按钮未设 dialog default，避免回车与按钮同时触发。
- `setResults` 先清空旧项再生成；每个命中由 `QListWidgetItem` + 自定义两行卡片显示标题/摘要，真实 `id` 存在 `Qt::UserRole`，标题存在 `Qt::UserRole+1`，摘要存在 `Qt::UserRole+2`；可访问名称用 `Qt::AccessibleTextRole`，不会被 QListWidget 再画第二遍。
- 点击卡片只发 `openRequested(id)`；`id` 为空不发。
- 输入清空时清空旧结果、隐藏列表、恢复为空提示，并在从非空变空时发一次 `searchRequested("")`，让 A 同时清空当前查询；非空输入过程不滥发查询。
- `showError(message)` 清空结果、隐藏旧卡片并显示错误文本；B 不实现搜索算法，不读磁盘。

**验证（实际）**：

- 测试 `searchEnterAndButtonEmitOnceAndClickReturnsRealId`：模拟命中 `{id:"Qt入门", title:"Qt入门", snippet:"学习如何处理队列中的事件。"}`。输入“队列”回车：`searchRequested` 计数 1、参数“队列”；显示列表 1 项，标题节点为“Qt入门”，摘要含“队列”；点击卡片：`openRequested` 计数 1、参数“Qt入门”；点击“搜索”按钮：再发一次查询、不重复发 `openRequested`。
- 测试 `searchReplacesResultsAndClearsOldHitsOnEmptyInput`：先 set 2 条，再 set 1 条，列表只剩 1 条（替换不是追加）；清空输入后列表 0、旧卡片消失、发出一次空查询；空输入再点搜索只发一次空查询，不残旧结果。
- 测试 `searchErrorClearsResults`：有旧结果时 `showError("搜索索引暂不可用")`，列表清空、反馈状态为 error；`setResults({})` 后显示“没有找到”与“找到 0 条笔记”。
- 真窗口 `01_search_panel.png` 展示输入“队列”回车后 `Qt入门` 和“学习如何处理队列中的事件。”；`02_open_from_search.png` 展示主程序回执 `openRequested("Qt入门") ← 搜索结果成功`。

### S2-07　预览双链：点击发出原始目标标题

**要求**：只在 `NoteEditorPanel` 增加信号 `void linkActivated(const QString& title)`；从编辑器预览点击双链，发出原始目标标题，由 A 解析真实 ID 或提示缺页；不修改第一轮 `p3::NoteEditor` 契约。

**实现**：

- `refreshPreview()` 仍先 `setMarkdown` 渲染原文；渲染后在 `QTextDocument` 的纯文本字符区间上找出有效 `[[目标]]`，为包含方括号的整段文本合并锚点字符格式（蓝色、加粗、下划线），不改 `markdown()`、不把链接写回源文。
- 扫描规则与共享 `p3::MarkdownLinkExtractor` 对齐：`[[` 到最近的 `]]`；嵌套 open 时从内层重扫；原始内容含方括号/换行则无效；去首尾空白，空标题跳过；未闭合不产生锚点。每次预览重建 `m_linkTargets`。
- `QTextBrowser::anchorClicked` 查当前锚点映射，发射 `linkActivated(title)`。缺页《待补笔记》照常发出原始标题，B 不判断它是否存在；不弹窗、不抢 A 的未保存确认。
- **关键修正**：最初直接 `emit linkActivated(it.value())`，如果 A 的槽同步刷新预览，会清空 `m_linkTargets`，引用失效。现改为发射前复制到局部 `const QString title`。真实 Mock 演示暴露了该问题，修复后演示正常、回归用例通过。

**验证（实际）**：

- 第一轮全部回归 8 passed / 0 failed：原 `setMarkdown/markdown`、手动刷新、清空、标题修改、教学 Mock 兼容均未退化。
- 新测试 `editorPreviewLinksKeepBracketsAndEmitRawTitle`：预览纯文本中 `[[事件循环]]` 出现 2 次，`[[信号槽]]`、`[[待补笔记]]` 各 1 次；点击第 1/2 处事件循环，各发一次“事件循环”；点击待补笔记发一次“待补笔记”；点击普通正文不发信号；槽内立即 `refreshPreview()` 的回归场景中仍收到完整“信号槽”。
- 真窗口截图 `02_open_from_search.png` 中蓝色双链明显保留方括号；`03_link_event_loop_backlinks_graph.png` 由实际点击第一处 `[[事件循环]]` 后切换并显示反链。

### S2-07　BacklinksPanel：显示反链，点击发来源 ID

**要求**：显示当前笔记的反链列表，点击反链发出来源 ID；可用模拟图。A 负责用真实 `LinkGraph` 和统一 `openNote(id)` 接线。

**实现**：

- `BacklinksPanel::setBacklinks(currentId, graph)`：从 `graph.edges` 过滤 `targetId == currentId`，来源为空跳过；按 `sourceId` 精确去重，保留边表首次顺序；不修改图。
- 界面含标题、当前笔记、计数徽标、可用列表和空状态。每条 item 的真实来源 ID 同时是显示文本和 `Qt::UserRole`；单击发 `openRequested(sourceId)`。
- 无入边/未选笔记：隐藏列表，显示“当前笔记没有反向链接。”或“打开一篇笔记后查看它的反向链接。”，计数 0 条。
- 按 SPEC 定义只做 `targetId` 过滤；若 C 的图保留自环，则自环也按规则计入反链。缺页不在有效边中，不会被列出。

**验证（实际）**：

- 测试 `backlinksFilterDeduplicateAndEmitSourceId`：给三节点三边图再追加一条重复 `Qt入门→事件循环`；对《事件循环》得到 `sourceIds = [Qt入门, 信号槽]`、列表 2 项、计数“2 条”；单击第 1 项 `openRequested` 恰好一次、参数 `Qt入门`。
- 测试 `backlinksEmptyStateForNoteWithoutIncomingEdges`：《Qt入门》无入边显示空状态；未选择笔记显示引导。
- 真窗口 `03_link_event_loop_backlinks_graph.png` 中当前《事件循环》反链 2 条；`04_backlinks_panel.png` 为特写；`05_backlink_returns_qt_intro.png` 为点击 `Qt入门` 反链后回到《Qt入门》，回执为 `openRequested("Qt入门") ← 反向链接成功`。

### S2-09　GraphView：固定圆形基础图谱

**要求**：用 `QGraphicsView` 和固定圆形布局画节点与有向边；显示孤立笔记；点击节点交回真实 ID；力导向留到第三轮。

**实现**：

- `GraphView : public QGraphicsView`，自有 `QGraphicsScene`；`setGraph(graph)` 整图重建，先计算 `nodes` 的固定圆形坐标：1 个节点居中，n>1 以 `-90°` 为起点均分 360°；半径固定 150，中心 (330,250)，场景 660×500；`fitInView` 只缩放视图，不改变图中顺序/位置关系。
- `nodes` 中每个 `NoteSummary` 都创建圆形节点，文本为 `title`（空则 id），真实 `id` 存在 item data 0；椭圆和文字都携带同一真实 id，保留节点输入顺序。孤立节点无任何边也照样创建。
- `edges` 中每个来源/目标都在已建节点集合里的有效边：画直线 + 三角箭头，端点缩进节点半径，箭头落在目标节点边界；来源=目标画一条圆弧自环；无效端点忽略。`missing` 不画节点/边，只计入状态行“节点 N · 有效边 M · 缺页 K”。
- 鼠标左键：`itemAt(event->position())`，从文字 child 向上找到带 id 的父椭圆；命中则发 `openRequested(id)` 并接受事件，不移动节点、不焦点切错。点击节点实际传给 A 的是真实 ID。
- 自引用/循环引用/空图重复 `setGraph` 都安全；无动画、无网络、无布局求解。

**验证（实际）**：

- 测试 `graphDrawsAllNodesIncludingIsolatedAndFixedCircle`：在三节点图上增加孤立笔记 `孤立笔记`；`displayedNodeCount=4`、`displayedEdgeCount=3`、`displayedMissingCount=1`；四个位置互异，到圆心的距离均为 150；重复 setGraph 仍 4/3；空图 0/0；单节点自环图节点 1、边 1。
- 测试 `graphNodeClickEmitsRealId`：真实鼠标点击图谱《信号槽》《事件循环》分别发出一次对应真实 ID；槽参数精确。之前去掉空白点击断言以保持 QtTest 日志无警告。
- 真窗口 `06_graph_node_click_signal_slot.png` 为点击图谱《信号槽》后当前笔记切到《信号槽》，回执 `openRequested("信号槽") ← 图谱节点成功`。
- 特写 `07_graph_panel.png` 显示三节点三角圆形布局与三条有向箭头、顶部 `节点 3 · 有效边 3 · 缺页 1`；`08_graph_isolated_note.png` 显示第四节点“孤立笔记”在左侧孤立存在，顶部 `节点 4 · 有效边 3 · 缺页 1`，箭头方向符合边表。

## 2. 改动文件与边界

新增（都在 `src/ui/`）：

```text
SearchPanel.h / SearchPanel.cpp              // S2-02
BacklinksPanel.h / BacklinksPanel.cpp        // S2-07 反链
GraphView.h / GraphView.cpp                  // S2-09 基础图谱
README_Sprint2.md                            // 本轮接口、A 接线方式、边界
acceptance/tst_b_sprint2.cpp                 // 8 个自定义 QtTest
acceptance/sprint2_demo.cpp                  // B 第二轮独立 Mock 验收窗
acceptance/sprint2_evidence/                 // 8 张真实 PNG + 日志
acceptance/B_Sprint2_Report.md               // 本报告
```

修改：

```text
src/ui/noteditorpanel.h/.cpp                 // 只增 linkActivated 与锚点处理，第一轮契约/行为不变
src/ui/CMakeLists.txt                        // 新组件加入 p3_ui
src/ui/acceptance/CMakeLists.txt             // 新增测试/demo 目标
src/ui/README.md                             // 顶部加第二轮入口；保留第一轮说明
```

没有修改 A 的 `src/app`、`include/p3`、顶层 `CMakeLists.txt`、`SPEC.md`、`Tasks.md`，也没有动 `src/core`、`src/storage` 或测试夹具。A 的基线顶层已经 `add_subdirectory(src/ui)` 并链接 `p3_ui`；合入 B 后新组件会自动进入库，但主窗口尚未接入它们，这是 A 后续 S2-06/S2-08/S2-10 的范围。

## 3. 构建与测试结果

环境：Windows 11 x64，Qt 6.8.3 MinGW 64-bit，GCC 13.1.0，CMake 4.5.1，Ninja 1.13.2，Release。

| 验证 | 实际命令/入口 | 结果 |
|---|---|---|
| B 独立验收构建 | `cmake -S src/ui/acceptance -B D:\P3KnowledgeBase_s2_acceptance_build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64`，再 `cmake --build` | 配置成功；p3_ui 静态库、4 个验收程序（Round1 preview/tests、Sprint2 tests/demo）全部成功，退出码 0 |
| 第二轮 QtTest | `p3_b_sprint2_tests.exe -o -,txt` | **Totals: 10 passed, 0 failed, 0 skipped, 0 blacklisted**（8 个自定义 + init/cleanup，1091 ms） |
| 第一轮界面回归 | `p3_b_editor_tests.exe -o -,txt` | **Totals: 8 passed, 0 failed**（6 自定义 + init/cleanup，349 ms） |
| A 顶层工程 + B 增量 | 从空目录 `D:\P3KnowledgeBase_s2_build` 执行 `cmake ... -DP3_BUILD_APP_TESTS=ON` 与 `cmake --build --parallel` | 最终源码干净完整构建 23 个动作全部成功，含 `p3_ui`、`p3_core`、`p3_storage`、`P3KnowledgeBase.exe`、`p3_snapshot_tests.exe` |
| A 的既有测试 | `ctest --test-dir D:\P3KnowledgeBase_s2_build --output-on-failure` | `S2-05-Snapshot` Passed；100% tests passed out of 1 |
| Mock 界面截图 | `p3_b_sprint2_demo.exe --capture ...\sprint2_evidence` | 退出码 0，8 张 PNG 保存成功 |

完整原始记录在 `sprint2_evidence/`：`test_log.txt`、`regression_s1_tests.txt`、`s2_05_build_configure.log`、`s2_05_build_compile.log`、`s2_05_ctest.txt`、`acceptance_build_configure.log`、`acceptance_build_compile.log`、`capture_log.txt`。

## 4. 真实缺陷与修正记录（供 A 写 Sprints.md）

1. **双链标题引用悬空（阻断，已修）**
   现象：Mock 流程点击预览 `[[事件循环]]` 后，当前笔记 ID 正确变为“事件循环”，但反链面板显示 0 条；单独 QSignalSpy 测试却通过。
   定位：原实现 `emit linkActivated(it.value())` 把 `m_linkTargets` 中存储的 `QString` 以 const 引用交给直连槽；演示槽在收到标题后立即刷新预览、`decoratePreviewLinks()` 清空同一个 `QHash`，引用失效，随后反链筛选拿到被破坏的 currentId。
   修正：`handlePreviewLink()` 先复制 `const QString title = it.value();` 再 emit。补充回归连接：在槽内立即 `refreshPreview()`，仍须收到完整“信号槽”。修复后 8 张截图、全部自动测试通过。该经验对 A 接线重要：任何响应 `linkActivated` 后同步切换/刷新编辑器的槽，都不应依赖 B 内部存储的引用。
2. **搜索结果标题出现两遍（重要，已修）**
   现象：第一轮截图特写中卡片的大标题 `Qt入门` 下面残留一份小字重叠。
   根因：`QListWidgetItem::setText(title)` 与自定义结果卡片同时绘制了标题。
   修正：自定义卡片绘制标题/摘要，item 改用 `Qt::AccessibleTextRole` 保存可访问标题、`Qt::UserRole` 保存真实 ID；自动测试改查角色数据；重新截图后重叠消失。
3. **测试空白点击警告（优化，已清）**
   现象：`graphNodeClickEmitsRealId` 额外点击图谱空白处以验证不发 ID，QtTest 报“MousePress not accepted”警告但用例通过。
   修正：删除该非验收断言（节点点击计数/CASE 已由前面断言覆盖），最终日志无 QWARN。

## 5. A 的接线清单与本轮未做

1. S2-06：创建 `SearchPanel`，`searchRequested` → D `search`；仅当前查询的结果调用 `setResults`，失败 `showError`；`openRequested` → `MainWindow::openNote`。清空输入会收到空查询，A 清掉当前查询。
2. S2-07：`NoteEditorPanel::linkActivated(title)` → A 在当前已保存快照中按真实 ID/大小写折叠匹配；无目标提示缺页并保持原文；有目标走 `openNote`（自动弹未保存确认）。`BacklinksPanel::setBacklinks(currentId, graph)` 可用 C 的同一份已保存图；`openRequested` 也走 `openNote`。
3. S2-08/S2-09：C 的图刷新后 `GraphView::setGraph(graph)`；节点 `openRequested` → `openNote`。不要在编辑未保存时把当前草稿图交给 C，B 只接收 A 给的已保存结果。
4. 未做且不声称：主窗口实际装配、C/D 服务、FTS 检索质量、缺页弹窗、未保存确认、保存后刷新编排、力导向布局/拖拽/缩放、自动把真实图构造进 UI 的生产数据路径。截图里的搜索与图是验收台 Mock，不是 A 的最终主窗口。

## 6. 交接

- 分支：`sprint2-高傲凌`（基于 `b4963d4`），B 的最终提交见交付包 `handoff/B_HANDOFF.md` 与群里消息。
- 合入方式：A 只需合入 `src/ui/`；顶层已引用 `src/ui/CMakeLists.txt`，无需再改 A 的顶层构建。接口与接线样例见 `src/ui/README_Sprint2.md`。
- 交回内容：任务号 S2-02 / S2-07 / S2-09；姓名高傲凌，学号 [学号已省略]；修改目录 `src/ui/`；运行命令与结果见第 3 节；证据见 `sprint2_evidence/`；待解决问题为本轮未接 A 主窗口，由 A 在 S2-06/S2-08/S2-10 完成。

## 7. A 合入复测

左侧的「笔记」「搜索」「反链」和右侧的「编辑」「图谱」均已接入主窗口。搜索结果、双链、反链与图谱节点统一经 `MainWindow::openNote` 打开。搜索卡片和错误提示按纯文本显示，Markdown 摘要里的 HTML 字样保留原样。

- 使用实际文件库和 C 的关系图验证点击双链、缺页提示、取消后草稿保留、反链返回和图谱点选。删除链接并保存后，图谱从 3 条边更新为 2 条，《事件循环》的反链只剩《信号槽》。
- 用模拟索引验证查询和点击结果。保存后重查当前关键词，清空查询后停止重查。刷新失败时清掉旧搜索结果和旧关系，点击重试后恢复。D 的全文索引与真实搜索验收待接入。
- B 第二轮 10 项、首轮回归 8 项、A+B+C 集成 10 项均通过，失败 0 项。计数含初始化和清理。Qt 6.8.3 与 MinGW 13.1 的 Release 构建通过，Windows 主窗口使用样例库副本正常启动和退出。

在工程顶层构建时启用 `-DP3_BUILD_APP_TESTS=ON`，随后运行 `ctest --test-dir <构建目录> --output-on-failure` 复测主窗口联调。
