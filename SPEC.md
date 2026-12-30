# P3 第二轮接口草案

首批任务见 [Tasks.md](Tasks.md)。`include/p3/Contracts.h` 继续定义第一轮的 Note、NoteId、NoteStore 和 NoteNavigator。第二轮新增类型与服务接口见 [Sprint2.h](include/p3/Sprint2.h)。以下内容供全组确认。

## A 统一提供输入

由 A 读取当前库全部已保存的笔记，用同一个 `QList<Note>` 调用 C 的 `build` 和 D 的 `rebuild`。首版在启动、新建成功、修改保存成功后全量重建。预览、输入和保存失败均不更新索引。派生数据刷新失败时，已有文件仍算保存成功，界面提示刷新失败，避免把旧结果当作最新结果。

## B 搜索面板

`src/ui/SearchPanel.h` 声明全局类 `SearchPanel : public QWidget`，提供 `explicit SearchPanel(QWidget* parent = nullptr)`。用户按回车或点击搜索仅发出一次查询。清空输入时清除旧结果，A 同时清空当前查询。以下为需要实现的成员。

```cpp
public:
    void setResults(const QList<p3::SearchHit>& hits);
signals:
    void searchRequested(const QString& query);
    void openRequested(const p3::NoteId& id);
```

A 把查询交给 D，成功后调用 `setResults`，失败时清空结果并显示错误。所有有效跳转由 A 通过现有 `openNote(id)` 处理，其未保存修改提示适用于列表、搜索、反链和图谱。第二批 B 在 `NoteEditorPanel` 增加信号 `void linkActivated(const QString& title)`，从预览发出原始目标标题，由 A 解析为真实 ID 或提示缺页。只有已保存内容进入关系图。

## C 关系图

`p3::NoteGraphBuilder` 默认构造，继承 `p3::LinkGraphBuilder`。每条笔记对应一个节点，节点保留输入顺序。`edges` 以来源和目标的真实 ID 表示有向边。反向链接通过筛选 `targetId` 等于当前 ID 的边得到。`missing` 记录来源 ID 和原始目标标题。按输入顺序处理笔记，按正文首次出现顺序处理链接。自引用保留一条自环，循环引用按两个方向分别记边。

`tests/fixtures/sprint2` 的有效边为「Qt入门 → 事件循环」「Qt入门 → 信号槽」「信号槽 → 事件循环」。缺页为「Qt入门 → 待补笔记」。缺页不进入节点和有效边。

## D 搜索索引

`p3::SqliteSearchIndex` 默认构造，继承 `p3::SearchIndex`。先调用 `rebuild(notes)`，再调用 `search(query)`。标题和正文均按去首尾空白的查询词做不区分大小写的字面子串匹配。空查询和无命中返回成功的空列表。标题命中优先，同组按折叠后的 ID 升序，每篇只返回一项。正文命中摘要包含原文片段，只有标题命中时可用首行作摘要。

在本机 Qt 6.8.3 的 QSQLITE 内存库中，默认 FTS5 的 MATCH 搜「队列」对「处理队列中的事件」返回 0 条。用补充的字面子串查询覆盖漏搜，并保留真实 FTS 索引和测试记录。建索引失败返回 `WriteFailed`，查询失败返回 `ReadFailed`，带可读信息。使用内存库，应用重启时从 Markdown 重建。

---

# P3 知识库系统 Sprint 1 规格

**状态**　Sprint 1 集成基线 v0.1。以本文件和 [共享头文件](include/p3/Contracts.h) 为共同约定。签名或行为需要调整时，由 A 组织确认并同时更新两处。

## 首轮目标

面向课程笔记整理，交付可在本地运行的 Qt 6 Widgets 应用。首轮主流程为新建笔记 → 编辑及预览 → 保存 → 退出 → 重启并打开原笔记。C 的双链提取在本轮独立验收，双链导航、全文搜索和图谱在后续轮次接入。

## 数据与文件约定

| 数据 | 约定 |
| --- | --- |
| `NoteId` | `QString`，是文件名去掉 `.md` 后的名称，如 `Qt事件循环`，以普通文本传递。由存储模块按 ID 解析路径。 |
| `NoteSummary` | `id` 和 `title`，供列表显示。界面打开笔记时传 `id`。 |
| `Note` | `id`、`title`、`markdown`。首轮 `title` 必须与 `id` 完全相同，创建后固定。`markdown` 是完整正文，允许为空。 |
| 知识库目录 | 存储模块接收一个已存在的本地目录，内有平铺的 UTF-8 `.md` 文件。应用默认使用自己的本地数据目录下的 `notes`，也可通过 `--library` 指定目录。B 和 C 接收正文和 ID。 |

新建时，应用先用 `trimmed()` 去掉用户输入标题的首尾空白，用结果生成 `id` 和 `title`，存储再次校验。空值、路径分隔符、控制字符、Windows 文件名禁用字符、设备保留名、以点结尾的名称，以及 `.`、`..` 都返回 `InvalidNoteId`。首轮读写限定在库根目录内的普通 `.md` 文件，跳过目录和符号链接。

按 `QString::toCaseFolded()` 比较 ID。实际读回和列表结果保留文件名原有大小写。新建 `qt事件循环` 时，如果已有 `Qt事件循环.md`，返回 `NameConflict`。如果外部操作导致库里已有两个大小写不同但折叠后相同的 ID，列举、读取或保存时遇到冲突就返回 `NameConflict`。

## 共享接口

以下类型均在 `p3` 命名空间内。各模块编译时可链接 CMake 目标 `p3_contracts`。

| 负责人 | 接口 | 输入、输出与职责 |
| --- | --- | --- |
| D | `NoteStore::listNotes() const` | 返回 `StorageResult<QList<NoteSummary>>`。返回库内普通 `.md` 笔记，按大小写折叠后的 ID 升序排列。空库成功返回空列表，库目录不可访问时返回 `ReadFailed`。 |
| D | `NoteStore::loadNote(id) const` | 返回 `StorageResult<Note>`，按 UTF-8 解码整条笔记，保留原有换行和文末空行。`id` 和 `title` 同为文件原名去掉扩展名。不存在返回 `NotFound`，文件读取失败返回 `ReadFailed`。 |
| D | `NoteStore::saveNote(note, mode)` | 返回 `StorageStatus`。`CreateNew` 独占创建，遇同名返回 `NameConflict`。`UpdateExisting` 遇缺失返回 `NotFound`，使用 `QSaveFile` 原子替换。写入失败返回 `WriteFailed` 并保留旧文件。`title` 与 `id` 不一致归入 `InvalidNoteId`。 |
| C | `LinkExtractor::extractLinks(markdown) const` | 返回 `QStringList`，从整段 Markdown 源文提取 `[[笔记标题]]` 中的标题。两个定界符之间的原始内容含方括号或换行（CR 或 LF）即视为无效。对有效内容去首尾空白，跳过空标题及未闭合标记。大小写折叠去重，保留首次写法与顺序。目标是否存在由后续流程判断。 |
| B | `NoteEditor::setMarkdown(markdown)` | 界面接收新正文，替换编辑区内容，可刷新预览。根据面板的交互设计决定手动还是自动预览。 |
| B | `NoteEditor::markdown() const` | 返回编辑区当前完整文本，包含尚未保存的修改。A 用返回值执行保存。 |
| A | `NoteNavigator::openNote(id)` | 应用的统一入口。拿到 ID 后调用存储，成功则把正文交给编辑器。失败时给出提示并保留当前编辑内容。切换前由应用处理未保存修改。 |

D 提供 `NoteStore` 实现，B 提供编辑面板，C 提供独立的 `LinkExtractor` 实现。A 持有实际模块并转发调用。B 在选择列表项时使用 `NoteNavigator`，开发阶段可注入模拟导航器并记录打开请求。上层通过统一的 `openNote` 入口接入后续的搜索和图谱。

存储结果统一用 `ok()` 判断。成功时错误码为 `None`，消息为空。失败时由 `StorageStatus::code` 标识错误，`message` 给出可读说明，调用方忽略 `value`。首轮接口同步运行，使用小型本地示例库联调。

存储层保留 CRLF 和 LF。编辑器以加载后显示的文本作为未修改基线，打开后直接点保存不会重写文件。正文实际修改后，按编辑器提供的文本写入。刷新预览只渲染当前文本，保存由用户单独触发。

## 首轮联调与验收

1. **A 骨架**　从干净的构建目录编译并启动。窗口显示「笔记列表」「编辑」「预览」，可正常退出。
2. **B 模块**　用模拟数据加载两行正文 `# Qt 事件循环` 和 `- 处理队列中的事件`。预览应显示标题和列表，修改文本后 `markdown()` 应返回编辑后的正文。
3. **C 模块**　输入 `[[信号槽]] [[ 事件循环 ]] [[信号槽]] [[]] [[未闭合`，输出依次是 `信号槽`、`事件循环`。空正文返回空列表。
4. **D 模块**　在临时库用 `CreateNew` 保存 `Qt事件循环`，从列表找到它并读回 UTF-8 中文和换行。重名新建返回 `NameConflict`，已有笔记使用 `UpdateExisting` 保存成功。
5. **首轮整体验收**　A 接入 D 的存储和 B 的编辑面板。新建 `Qt事件循环`，编辑、预览并保存，退出后重新启动，从列表打开并核对正文。对同名新建、缺失文件和保存失败分别验证提示。保存失败时保留编辑区内容，操作者可继续编辑或重试。

## 分工与修改边界

| 成员 | 本轮范围 | 首轮交付 |
| --- | --- | --- |
| A | `src/app/`、`include/p3/`、顶层 `CMakeLists.txt` | 共享接口、可启动窗口、真模块装配与整体验收。 |
| B | `src/ui/` | 以 Mock 数据独立演示列表交互、编辑与 Markdown 预览。 |
| C | `src/core/` | 双链提取及小样例验证。 |
| D | `src/storage/`、`tests/fixtures/` | 笔记枚举、加载与保存，提供可复现的样例库和验收记录。 |

组装时先合入 A 的骨架和接口，再合入各模块。A 先把 D 的存储接入应用，再用真数据联通 B 的界面。C 的提取函数随本轮模块验收，下一轮接入应用。任何成员需要修改顶层构建或共享头文件时，先把改动交给 A 确认。
