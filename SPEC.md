# 0.5.0 追加接口

现行生产路径改用两个独立的进程。[服务端和请求协议](src/server/README.md) 说明后台生命周期及通信边界。旧的 C++ 存储接口保留用于服务端和单元测试，桌面入口只创建 Client。下文保留原有迭代规格。

# 0.4.0 笔记管理补充规格

以下规则优先于旧版的标题固定和不支持删除约定。其他接口与旧流程保留。

- [Contracts.h](include/p3/Contracts.h) 为 NoteStore 增加 moveToTrash、listTrash、restoreNote、renameNote。TrashEntry 保存 token、原始 id 和 deletedAt。LinkRewriter 逐篇接收正文并返回改写后的文本。
- [窗口](src/app/NoteManagement.cpp) 先询问未保存草稿，再用磁盘数据核对目标，统计去重后的其他引用来源。取消对话框不会触发对应管理操作。删除和恢复只移动 Markdown，不删除附件。成功后更新列表、已提交搜索、反链、图谱和打开的笔记。
- [改写](src/core/MarkdownLinkExtractor.cpp) 与建图共用语法。标题按 trim 和 toCaseFolded 匹配，逐处改写并保留外围空格。新名称不可为空、重名、含方括号或违反文件名规则。普通文字、正文标题中的非双链文字、附件路径和回收站副本不变。
- [文件实现](src/storage/FileNoteManagement.cpp) 在库内 .trash/ 下按时间和 UUID 保留删除版本。恢复原文件时检查同名、链接重定向和记录格式。写操作与保存共用锁，核对已打开版本，重命名前先准备暂存文件，提交失败时尝试逆序回滚。异常断电不提供自动恢复。
- [本版验证记录](sprint3/reports/0.4/README.md) 包含截图、已知限制和测试日志。

# Sprint 3 整合版 · 0.3.0

## 本轮变更说明

交付使用 [MainWindow](src/app/MainWindow.cpp) 连接编辑器、搜索、反链和图谱。[main.cpp](src/app/main.cpp) 在同一个库下装配真实存储、SQLite、关系构建、布局和附件服务。文件选择、调用系统阅读器可以在测试中替换。生产启动不注入模拟回调。

- 为解决大库逐篇扫描目录的问题，[Contracts.h](include/p3/Contracts.h) 在 NoteStore 中增加两个有默认实现的虚方法，保留旧方法和已有参数。各模块随工程一起重新编译。
- `loadListedNote(const NoteSummary&) const` 只在本次 `listNotes()` 校验目录、重名冲突并给出真实 ID 后使用。默认调用 `loadNote(entry.id)`。文件实现再次检查 ID、文件类型和可读性。单篇打开仍做折叠匹配。任何一篇失败都不发布不完整快照。
- `updateNote(const Note&, const QString& expectedMarkdown)` 以加载时原始 Markdown 为基准。文件实现持有写锁时核对磁盘内容，不匹配则返回 `NameConflict`，界面保留当前草稿。编辑器另存换行归一化的基准，仅用于判断本地是否修改。此保护不能替代多用户同步。
- 保留全量索引重建。节点 ID、标题、有向边和缺页数不变时复用图谱视图。数据刷新失败会清空旧图，重试成功后重绘。编辑搜索词会清空旧结果并撤销先前查询。双链用原始标题跳转，避免 Markdown 标点改变目标。
- 附件导入和解析校验后缀及文件头，文件分块暂存后再改名。绝对路径只在选源和解析成功后用于本地打开。正文和存储格式保持 v1。没有自动清理孤立附件或附件内容索引。

以下保留开工时的共享接口、示例和历史要求。完成情况以 [分工表](Tasks.md) 和 [验收记录](sprint3/reports/A/README.md) 为准。

---

# Sprint 3 共享约定 · v1

本轮沿用前两轮的 NoteId、NoteStore、LinkGraph、搜索及保存时机。新增 [Sprint3.h](include/p3/Sprint3.h)。为让图谱绘制与布局算法分开测试、让知识库复制后仍能打开附件，约定下列坐标与相对路径。文件名、方法名和参数按本节实现。若需调整，先由 A 同步此处和共享头，再通知全组。

## 图谱 · C 计算，A 转交，B 绘制

- C 在 `src/core/ForceDirectedLayout.h` 定义 `p3::ForceDirectedLayout final : public GraphLayout`，可默认构造。实现 `NodePositions layout(const LinkGraph& graph) const override`，加入 `p3_core`。同一输入以固定顺序初始化和迭代，有限轮停止，斥力分开节点，有效边提供引力，避免除零。自环不拉动自身，缺页不建点。无需引入外部库。
- `NodePositions` 按真实 ID 给出节点中心，单位是 QGraphicsScene 场景单位，允许负值和原点。空图返回空映射，单点在原点。包括孤立点，每个真实 ID 恰有一个有限坐标。固定四篇样例任意两中心相距至少 110，兼顾现有半径 43 和箭头。用 `contains` 判缺失。相同输入重复结果每轴相差不超过 0.01。
- B 在全局 `GraphView` 保留旧 `setGraph(const p3::LinkGraph&)`，新增公开方法 `void setLayoutGraph(const p3::LinkGraph& graph, const p3::NodePositions& positions)`。按 ID 使用给定场景坐标，重算场景边界并留出标签、自环和统计行空间。坐标缺失或非有限时整图回退旧圆形布局。新图完全替换旧图。保留 `openRequested` 和 `nodePosition`。
- A 在 `MainWindow::refreshSavedNotes` 成功后把同一份图和布局交给 B，失败清空并可重试。点击仍走 `openNote`。集成测试核对传入的真实坐标，避免仅凭节点数误判。参考模拟值为 Qt入门 (0,0)、事件循环 (220,0)、信号槽 (110,180)、资料卡 (-180,80)。这些值只用于界面测试。

## 附件 v1 · B 发出意图，A 调度，D 读写

1. B 在全局 `NoteEditorPanel`（`src/ui/noteditorpanel.h`）新增信号 `void importAttachmentRequested()`、`void attachmentActivated(const QString& relativePath)` 和公开方法 `void insertAttachment(const QString& relativePath)`。按钮对象名 `importAttachmentButton`。沿用手动刷新，插入仅修改草稿，可撤销。原文用普通 Markdown 链接 `[附件](attachments/0123456789abcdef0123456789abcdef.png)`。附件不用双括号，也不用图片内嵌语法。
2. A 只在有打开笔记时用文件对话框取得本地源路径，取消无副作用。依次调用 D 导入、成功后调用 B 插入。导入成功即复制，笔记仍要显式保存。舍弃草稿可能留下未引用副本，本轮不自动删除，避免误删其他笔记正在引用的文件。
3. D 在 `src/storage/FileAttachmentStore.h` 定义 `p3::FileAttachmentStore final : public AttachmentStore`，构造为 `explicit FileAttachmentStore(const QString& libraryDir)`，加入 `p3_storage`。`StorageResult<QString> importFile(const QString& sourcePath) override` 仅接收可读的普通本地 PNG、JPG、JPEG、PDF 文件。扩展名转小写，复制到已存在库下的 `attachments/`，按需创建该子目录，文件名用 32 位小写十六进制 UUID（无连字符）加后缀。不得覆盖同名目标。写入失败清理本次残件，保留源和已有文件，返回错误。成功的 value 是使用正斜杠的库内相对路径。
4. B 保持 QTextBrowser 自动打开关闭。预览点击附件时将校验过的相对路径以局部副本发出一次，保留原双链逻辑。`p3::isAttachmentPath` 只检查字面格式，禁止直接打开 URL。D 的 `StorageResult<QString> resolve(const QString& relativePath) const override` 还要检查实际目录和文件，拒绝越界路径、符号链接及目录联接绕出库，成功只返回真实存在、可读的库内普通文件的绝对路径。A 在用户点击且解析成功后才以 `QUrl::fromLocalFile` 请求系统打开。失败提示，保留当前笔记和草稿。自动测试替换打开动作，不启动外部程序。
5. D 复用 `StorageStatus`。缺文件用 `NotFound`，非法路径、类型或读取失败用 `ReadFailed`，复制失败用 `WriteFailed`，冲突无法重试时用 `NameConflict`。失败时 value 为空，message 可读。成功后仍按原有 Markdown 标题和正文索引，不读取附件内容。保存前、保存失败和预览时不重建，成功修改后按 S2 全量重建。
6. A 在 `src/app/` 内安排服务生命周期，保留原主窗口构造方式及旧测试。实际布局和附件服务由 A 装配，B 不链接 C、D，C 和 D 不依赖 Widgets。业务实现交回前，按上述接口在各自测试中模拟。

## 验收入口

使用 `tests/fixtures/sprint3/library` 的副本，导入文件在旁边的 `input`。见 [验收清单](sprint3/Acceptance.md)。原三篇 `sprint2` 样例继续供既有测试使用。下文为历史规格。

---

# P3 第二轮接口草案

第二轮任务见 [当时的任务表](sprint3/Tasks-Sprint2.md)。`include/p3/Contracts.h` 继续定义第一轮的 Note、NoteId、NoteStore 和 NoteNavigator。第二轮新增类型与服务接口见 [Sprint2.h](include/p3/Sprint2.h)。以下内容供全组确认。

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
