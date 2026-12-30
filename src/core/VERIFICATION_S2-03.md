# S2-03 交付与验收记录（C：从标题提取到关系图）

- 分支：`sprint2-C`（基于 `main` 的第二轮开工包基线，仅改 `src/core/` 与模块内测试）
- 任务：S2-03 双链目标匹配、有向关系边、缺页单列

## 1. 交付文件

| 路径 | 说明 |
|---|---|
| `src/core/NoteGraphBuilder.h` / `.cpp` | `p3::NoteGraphBuilder final : public p3::LinkGraphBuilder`，默认构造，`build(const QList<Note>&) const override` |
| `src/core/tests/test_note_graph_builder.cpp` | 模块内 QtTest（6 个用例） |
| `src/core/tests/s2_03_result.txt` | 本次实际测试输出 |
| `src/core/CMakeLists.txt` | 把 `NoteGraphBuilder` 加入 `p3_core`，新增 `p3_core_s2_03_test` |
| `src/core/VERIFICATION_S2-03.md` | 本记录 |

未改 `include/p3/Sprint2.h`、`SPEC.md`、顶层 `CMakeLists.txt` 与其它成员目录。

## 2. 行为约定（按 SPEC.md 第二轮「C 关系图」）

| 规则 | 约定 |
|---|---|
| 节点 | 每条笔记对应一个 `NoteSummary{id, title}`，保留输入顺序 |
| 提取复用 | 复用 `MarkdownLinkExtractor::extractLinks`，保持 S1-03 的空白裁剪、去重与跳过规则 |
| 目标匹配 | 目标标题与笔记 ID 都按 `trimmed().toCaseFolded()` 比较，边的 `targetId` 使用笔记的真实 ID |
| 边去重 | 同一来源重复引用同一目标（含大小写不同写法）只记一条 `{sourceId, targetId}` |
| 自引用 | 保留一条自环 `id -> id` |
| 缺失 | 未匹配到笔记的目标标题记入 `missing{sourceId, targetTitle}`，`targetTitle` 为提取器返回的首次写法，不进节点和有效边 |
| 顺序 | 节点按输入顺序；边与缺页按笔记输入顺序、正文首次出现顺序 |
| 反向链接 | 按约定由消费者筛选 `targetId` 等于当前 ID 的边得到，本模块不另存反链表 |
| 异常输入 | 若输入存在折叠后相同的多个笔记 ID，节点照常保留，匹配取输入中最先出现的 ID（契约未定义冲突场景） |

## 3. 环境与复测方法

环境：Qt 6.8.3 (mingw_64) / GCC 13.1.0 / CMake 4.5.1 / QtTest，Windows 11。仓库根目录执行：

```bash
export PATH="/d/Qt/Tools/mingw1310_64/bin:/d/Qt/6.8.3/mingw_64/bin:$PATH"
cmake -S src/core -B build-core-s2 -G "MinGW Makefiles" \
      -DCMAKE_PREFIX_PATH="D:/Qt/6.8.3/mingw_64" -DCMAKE_BUILD_TYPE=Debug
cmake --build build-core-s2
./build-core-s2/p3_core_s2_03_test.exe -o build-core-s2/s2_03_result.txt,txt
cat build-core-s2/s2_03_result.txt
```

或 `cd build-core-s2 && ctest --output-on-failure`。A 的顶层工程同时可用 `cmake -S . -B build-app-s2 -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH="D:/Qt/6.8.3/mingw_64"` 编译，`p3_core` 已包含 `NoteGraphBuilder.cpp`。

## 4. 实际结果

- `src/core` 独立构建：无错误、无警告；S2-03 测试 **8 passed, 0 failed, 0 skipped**（含初始化/清理，12 ms）；S1-03 回归 9 passed, 0 failed。
- 顶层工程 `build-app-s2` 编译通过（`P3KnowledgeBase.exe` 链接成功）。

### 三篇固定样例（`tests/fixtures/sprint2`：Qt入门 / 事件循环 / 信号槽）

- 输入正文：`Qt入门.md` 含 `[[事件循环]]` 两次、`[[信号槽]]`、`[[待补笔记]]`；`信号槽.md` 含 `[[事件循环]]`；`事件循环.md` 无链接。
- 实际输出：
  - 节点：`Qt入门 | 事件循环 | 信号槽`
  - 边：`Qt入门->事件循环`、`Qt入门->信号槽`、`信号槽->事件循环`（共 3 条，重复引用已去重）
  - 缺页：`Qt入门 -> 待补笔记`（共 1 条，不进节点与边）
  - 《事件循环》反链：`Qt入门 | 信号槽`；《信号槽》反链：`Qt入门`；《Qt入门》反链：空

### 其它用例实际输出

| 用例 | 输入 | 实际输出 |
|---|---|---|
| 空库 | `{}` | 节点、边、缺页均为空 |
| 孤立笔记 | `孤立` 无链接 | 节点 `孤立`，0 边，0 缺页 |
| 互相引用与自引用 | A 正文 `[[B]] [[A]] [[B]]`；B 正文 `[[A]]` | 边：`A->B \| A->A \| B->A`，0 缺页（自环保留一条、循环引用双向分别记边） |
| 大小写不同与重复目标 | `Qt入门`→`[[事件循环]]`；`事件循环`→`[[qt入门]] [[QT入门]] [[缺页X]] [[缺页x]]` | 边：`Qt入门->事件循环 \| 事件循环->Qt入门`（真实 ID）；缺页：`事件循环 -> 缺页X`（大小写折叠去重，保留首次写法） |
| 移除链接后重建 | 三篇样例中 `Qt入门` 删掉两处 `[[事件循环]]` | 边剩 `Qt入门->信号槽 \| 信号槽->事件循环`（2 条）；《事件循环》反链仅 `信号槽`；缺页仍为 `Qt入门 -> 待补笔记` |
| 移除全部链接后重建 | 再把 `Qt入门` 的 `[[信号槽]]`、`[[待补笔记]]` 删掉 | 边仅 `信号槽->事件循环`；缺页为空；3 个节点仍在 |

完整原始输出见 `src/core/tests/s2_03_result.txt`。

## 5. 给 A（S2-08 接关系图）的接入方式

```cpp
#include "NoteGraphBuilder.h" // src/core 在 p3_core 的公开 include 路径内

p3::NoteGraphBuilder builder;
const QList<p3::Note> savedNotes = /* 同一份快照 */;
const p3::LinkGraph graph = builder.build(savedNotes);
// graph.nodes / graph.edges / graph.missing 直接用于 B 的图谱与反链显示
```

- `p3_core` 已由顶层 `add_subdirectory(src/core)` 构建并链接进 `P3KnowledgeBase`，无需改顶层 CMake。
- 缺页提示取 `graph.missing` 中 `sourceId == 当前笔记 ID` 且 `targetTitle` 等于点击标题的项。
- 保存后刷新只需用新快照重新调用 `build`（全量重建，无缓存状态）。

## 6. 待确认事项

1. 目标匹配用的是折叠后的笔记 ID（按 SPEC「匹配大小写折叠后的真实 ID」）；由于首轮约定 `title == id`，两者一致。若后续 `title` 允许与 `id` 不同且需要按标题匹配，请 A 明确后再调整。
2. 同一来源重复出现的**缺页**标题也经提取器折叠去重，只记第一条（如 `[[缺页X]] [[缺页x]]` → 仅 `缺页X`）；如希望缺页按页面差异逐条记录，请告知。
3. 输入若含折叠后相同的两个笔记 ID（外部异常库），当前节点全部保留、匹配取最先出现的 ID，未做报错处理。

## 7. A 合入复测

主程序启动时将 C 的关系图构建器接入 A 的已保存笔记快照。新建、保存或手动重试后，沿用快照的刷新规则重建关系。首轮存储会报告折叠后重名的错误，主程序读取失败时保留上次完整快照。

- Qt 6.8.3 和 MinGW 13.1 的 Release 构建通过。C 的关系图测试 8 项通过，第一轮双链提取回归通过。
- A 的快照测试 8 项通过。实际样例生成 3 个节点、3 条边和 1 个缺页。从《Qt入门》删除两处 `[[事件循环]]` 并保存后，图里剩 2 条边，《事件循环》的反链只剩《信号槽》。
- Windows 主程序使用样例库副本正常启动和关闭。反链面板、图谱显示及点击跳转属于后续界面联调。
