#pragma once

#include <p3/Sprint2.h>
#include "SqlCheck.h"

#include <QString>

namespace p3 {

// D 模块第二轮（S2-04）：基于 Qt6::Sql + QSQLITE 内存库的 FTS5 全文索引。
//
// 接口来自 A 的共享头 include/p3/Sprint2.h：先 rebuild(notes)，再 search(query)。
// 输入是 A 从存储层取到的「已保存笔记」快照，本类不自己读盘，
// 因此重启、改名、外部改动都由 A 的刷新时机决定。
//
// 实测依据（见 acceptance/S2-04-验收记录.md 与 acceptance/S2-04-FTS5能力探测.txt）：
//   · 本机 Qt 6.8.3 的 QSQLITE 内建 SQLite 3.49.1，FTS5 与 trigram 分词均可用。
//   · 但 trigram 最短需要 3 个字符，2 字中文词（「队列」「事件」）MATCH 返回 0 条；
//     SPEC 里「默认 FTS5 搜队列命中 0 条」的记录与此一致。
//   · 因此按 SPEC 口径保留真实 FTS5 索引，同时用 instr() 字面子串扫描补足召回，
//     两路结果按折叠 ID 去重合并。
//   · 用 instr 而不是 LIKE，查询串里的 % 和 _ 不会被当成通配符。
//
// 使用内存库：索引不落地，不会出现索引与 .md 内容不一致，也没有需要清理的临时文件。
// 注意：Qt SQL 连接绑定线程，同一实例的 rebuild/search 必须在同一线程调用。
//
// 本类不含 Q_OBJECT，不依赖 Widgets，可脱离窗口单独编译与验证。
class SqliteSearchIndex final : public SearchIndex, public SqlProbe
{
public:
    SqliteSearchIndex();
    ~SqliteSearchIndex() override;

    SqliteSearchIndex(const SqliteSearchIndex&) = delete;
    SqliteSearchIndex& operator=(const SqliteSearchIndex&) = delete;

    // 用整批笔记全量重建。任一步失败整体回滚，保留上一次的可用索引。
    [[nodiscard]] StorageStatus rebuild(const QList<Note>& notes) override;
    // 按去首尾空白后的查询词做不区分大小写的字面子串匹配。
    // 空查询与无命中都返回成功的空列表。
    [[nodiscard]] StorageResult<QList<SearchHit>> search(const QString& query) const override;

    // 以下为诊断与验收辅助，不属于共享接口。
    // FTS5 + trigram 是否真正生效，用于把降级情况明确报给 A。
    [[nodiscard]] bool ftsAvailable() const { return ftsReady_; }
    [[nodiscard]] int indexedNoteCount() const { return indexedCount_; }
    [[nodiscard]] QString modeDescription() const;
    // 本机 SQLite / FTS5 / trigram 能力自述，写进验收记录用。
    [[nodiscard]] static QString engineReport();
    [[nodiscard]] SqlCheck checkSql(bool current) const override;

private:
    [[nodiscard]] StorageStatus ensureOpen();
    // 建立（或重建）FTS5 影子表并同步内容，失败返回 false 并退回子串模式。
    bool recreateFtsTable();

    // 分别取标题命中与正文命中的折叠 ID；queryFolded 已去空白并折叠。
    [[nodiscard]] StorageStatus collectTitleHits(const QString& queryFolded, QStringList* foldedIds) const;
    [[nodiscard]] StorageStatus collectBodyHits(const QString& queryFolded, QStringList* foldedIds) const;
    // FTS MATCH 命中，仅用于交叉验证与补足，失败不阻断检索。
    void collectFtsHits(const QString& query, QStringList* foldedIds) const;

    // 按折叠 ID 取回真实 id/title/body 并组装命中项。
    [[nodiscard]] StorageResult<SearchHit> makeHit(const QString& foldedId,
                                                   const QString& queryFolded) const;
    // 正文命中取含关键词的原文片段；仅标题命中取正文（或标题）首行。
    static QString makeSnippet(const QString& title, const QString& body, const QString& queryFolded);

    QString connectionName_;
    bool opened_ = false;
    bool ftsReady_ = false;
    int indexedCount_ = 0;
};

} // namespace p3
