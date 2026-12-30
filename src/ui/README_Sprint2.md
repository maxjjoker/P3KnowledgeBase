# P3 知识库 · B 第二轮界面交付（S2-02 / S2-07 / S2-09）

**成员：B（编辑预览与图谱界面）· 高傲凌**

本轮基于 A 发的 `P3KnowledgeBase_Sprint2_A_S2-05.zip`（含 Sprint 2 开工包与 A 的 S2-05 快照），本地分支 `sprint2-高傲凌`。只修改 `src/ui/`；没有改 A 的 `src/app/`、`include/p3/`、顶层 CMake 或 C/D 的文件。

## B 本轮交付内容

| 任务 | 组件 | 约定/接口 | 实际验收 |
|---|---|---|---|
| S2-02 | `SearchPanel.h/.cpp` | 全局类 `SearchPanel : public QWidget`；`explicit SearchPanel(QWidget*)`；`setResults(QList<p3::SearchHit>)`；信号 `searchRequested(QString)`、`openRequested(p3::NoteId)` | 输入“队列”按回车只发一次查询 → 模拟 D 返回一条命中，显示标题 `Qt入门` 与摘要“学习如何处理队列中的事件。”→ 点击结果只发一次 `openRequested("Qt入门")` |
| S2-07 | `NoteEditorPanel` 增量 | 新增信号 `linkActivated(const QString &title)`；其余 `p3::NoteEditor` 契约与第一轮行为不变 | 预览中两处 `[[事件循环]]` 和 `[[信号槽]]`、`[[待补笔记]]` 均显示为蓝色可点锚点，方括号保留；点击发出去掉首尾空白的原始目标标题，不解析 ID/缺页 |
| S2-07 | `BacklinksPanel.h/.cpp` | `setBacklinks(const p3::NoteId &currentId, const p3::LinkGraph &graph)`；`QStringList sourceIds() const`；信号 `openRequested(p3::NoteId)` | 《事件循环》反链恰好是 `Qt入门`、`信号槽`，每篇一次；重复边去重、顺序按边表；点击来源发出真实 ID；当前笔记无入边显示空状态 |
| S2-09 | `GraphView.h/.cpp` | 继承 `QGraphicsView`；`setGraph(const p3::LinkGraph&)`；`nodePosition(id)`、`displayedNodeCount/EdgeCount/MissingCount`；信号 `openRequested(p3::NoteId)` | QGraphicsView 固定圆形布局；3 个节点（含输入顺序）、3 条有向边、缺页只计状态行；孤立笔记也画出；自引用保留单节点单自环；左键点击《信号槽》发出真实 ID |

`SearchPanel::showError(const QString&)` 是 B 为“A 把查询交给 D 失败时清空结果并显示错误”提供的便捷入口：清空旧命中，状态变红并显示服务错误，不自行发起查询。

## 与 A 的接线方式

### S2-06 搜索

```cpp
auto *search = new SearchPanel(parent);
layout->addWidget(search);
connect(search, &SearchPanel::searchRequested, this, [this, search](const QString& q) {
    if (q.trimmed().isEmpty()) { /* A 清空当前查询，SearchPanel 已清旧结果 */ return; }
    const auto result = m_index.search(q); // D 的真实 SearchIndex
    if (result.ok()) search->setResults(result.value);
    else search->showError(result.status.message);
});
connect(search, &SearchPanel::openRequested, this, [this](const p3::NoteId& id) {
    openNote(id); // 仅走 MainWindow::openNote，自动处理未保存确认
});
```

A 仍应使用查询序号/当前查询判断丢弃过期异步结果；`SearchPanel` 不实现搜索算法、不保存查询结果到磁盘。

### S2-07 双链、反链

```cpp
connect(m_editor, &NoteEditorPanel::linkActivated, this, [this](const QString& title) {
    const p3::NoteId id = resolveSavedTitle(title); // A 用当前已保存快照解析真实 ID
    if (id.isEmpty()) { /* A 提示缺页，留在当前正文，不改选择 */ return; }
    openNote(id);
});

auto *backlinks = new BacklinksPanel(parent);
backlinks->setBacklinks(m_openNoteId, m_graph); // m_graph 来自 C，为已保存内容的图
connect(backlinks, &BacklinksPanel::openRequested, this,
        [this](const p3::NoteId& sourceId) { openNote(sourceId); });
```

`BacklinksPanel` 只筛选 `targetId == currentId` 的有效边，按来源去重并保持边表顺序；不把缺页当节点/反链。反链跳转和搜索结果、图谱节点一样统一走上层 `openNote`，所以修改后点取消的语义由 A 的 `confirmLeaveNote()` 决定，B 不绕过。

### S2-08 / S2-09 图谱

```cpp
auto *graph = new GraphView(parent);
graph->setGraph(m_graph); // C 的 LinkGraph，仅已保存笔记
connect(graph, &GraphView::openRequested, this,
        [this](const p3::NoteId& id) { openNote(id); });
```

`GraphView` 保留 `graph.nodes` 输入顺序，固定圆形排列；未引入力导向。边的两端 ID 必须真实存在于节点中才会画出并计数；`missing` 只计入状态行“缺页 N”，不画成节点，也不算有效边。箭头指向目标；自引用画自环。未来 C 刷新图后重复调用 `setGraph` 即可整图替换。

## 独立编译与测试

验收构建目录 `D:\P3KnowledgeBase_s2_acceptance_build`，源 `D:\P3KnowledgeBase\src\ui\acceptance`：

```powershell
$env:Path = 'C:\Qt\6.8.3\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja-1.13.2;C:\Qt\Tools\CMake-4.5.1\bin;' + $env:Path
cmake -S D:\P3KnowledgeBase\src\ui\acceptance -B D:\P3KnowledgeBase_s2_acceptance_build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64
cmake --build D:\P3KnowledgeBase_s2_acceptance_build
D:\P3KnowledgeBase_s2_acceptance_build\p3_b_sprint2_tests.exe
D:\P3KnowledgeBase_s2_acceptance_build\p3_b_sprint2_demo.exe
# 更新 8 张真实界面截图到 sprint2_evidence/
D:\P3KnowledgeBase_s2_acceptance_build\p3_b_sprint2_demo.exe --capture `
  D:\P3KnowledgeBase\src\ui\acceptance\sprint2_evidence
```

实际结果：`p3_b_sprint2_tests` **10 passed, 0 failed**（8 个自定义用例 + init/cleanup）；第一轮 `p3_b_editor_tests` 回归 **8 passed, 0 failed**；A 的 S2-05 顶层构建（含 `p3_snapshot_tests`）通过且 `ctest` 1/1 通过。日志在 `acceptance/sprint2_evidence/`。

## 真实截图

`acceptance/sprint2_evidence/`：

| 文件 | 展示内容 |
|---|---|
| `01_search_panel.png` | S2-02：输入“队列”回车后 1 条命中《Qt入门》与含队列的摘要 |
| `02_open_from_search.png` | 整窗：点击结果 → `openRequested("Qt入门")` → 源文/预览与蓝色双链、图谱 3 节点 |
| `03_link_event_loop_backlinks_graph.png` | 整窗：点击 `[[事件循环]]` → 当前笔记事件循环，反链 2 条、图谱同屏 |
| `04_backlinks_panel.png` | 反链面板特写：`Qt入门`、`信号槽`，计数 2 条 |
| `05_backlink_returns_qt_intro.png` | 点击反链 `Qt入门` 回到原笔记 |
| `06_graph_node_click_signal_slot.png` | 点击图谱《信号槽》→ `openRequested("信号槽")` |
| `07_graph_panel.png` | 图谱特写：3 节点、3 条有向边、1 条缺页状态 |
| `08_graph_isolated_note.png` | 固定圆形 4 节点，`孤立笔记` 无入边也显示；3 条有效边 |

演示窗仅 B 的独立验收台 `acceptance/sprint2_demo.cpp`：三篇笔记正文与三节点关系图是固定 Mock，模拟 C/D 的数据；搜索只是本地演示匹配，正式搜索由 D、正式图由 C、主窗口接线由 A 完成。不读磁盘、不写笔记。

## 本轮边界

- 未改 `src/app/MainWindow`：不宣称已合入 A 的 main，也未把 SearchPanel/BacklinksPanel/GraphView 塞入 A 主窗口。
- S2-06、S2-08、S2-10 是 A 的接线/联调任务；B 已把接口、信号和嵌入部件准备好。
- 未实现 D 的 FTS/子串搜索、C 的关系图构建、缺页提示框、保存/过滤逻辑；B 只负责显示和发出请求。
- 力导向布局、拖拽节点、缩放漫游、搜索高亮/过滤不在 S2-09 的基础图谱范围。

详细证据、测试表与一次真实缺陷修正记录见 [acceptance/B_Sprint2_Report.md](acceptance/B_Sprint2_Report.md)。
