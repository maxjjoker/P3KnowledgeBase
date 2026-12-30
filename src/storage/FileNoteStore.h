#pragma once

#include "p3/Contracts.h"

#include <QDir>
#include <QLockFile>
#include <QStringList>

namespace p3 {

// D 模块：本地文件版笔记存储、回收站与重命名。
//
// 依据 SPEC.md 首轮规格与 include/p3/Contracts.h 的冻结接口：
//   · 构造时接收一个已存在的知识库目录，目录内平铺 UTF-8 编码的 .md 文件。
//   · NoteId 就是文件名去掉 .md 后的名称，上层只传 ID，不传路径。
//   · title 与 id 完全相同，改名时同步改写库中双链。
//   · ID 比较统一使用 QString::toCaseFolded()；读写结果保留文件名原有大小写。
//   · 只处理库根目录内的普通 .md 文件，跳过目录与符号链接。
//
// 本类不依赖 Widgets，不含 Q_OBJECT，可脱离窗口单独编译与验证。
class FileNoteStore : public NoteStore
{
public:
    explicit FileNoteStore(const QString& libraryDir);

    [[nodiscard]] StorageResult<QList<NoteSummary>> listNotes() const override;
    [[nodiscard]] StorageResult<Note> loadNote(const NoteId& id) const override;
    [[nodiscard]] StorageStatus saveNote(const Note& note, SaveMode mode) override;

    [[nodiscard]] StorageResult<Note> loadListedNote(const NoteSummary& entry) const override;
    [[nodiscard]] StorageStatus updateNote(const Note& note, const QString& expectedMarkdown) override;
    [[nodiscard]] StorageStatus moveToTrash(const Note& expected) override;
    [[nodiscard]] StorageResult<QList<TrashEntry>> listTrash() const override;
    [[nodiscard]] StorageStatus restoreNote(const QString& token) override;
    [[nodiscard]] StorageStatus renameNote(const Note& expected, const QString& newId,
                                           const LinkRewriter& rewrite) override;

    // 供 A 接线与测试使用。
    [[nodiscard]] QString libraryDirPath() const { return dir_.absolutePath(); }
    [[nodiscard]] bool isLibraryUsable() const;

    // 以下两个函数只做规则判断，不访问磁盘，便于脱离文件系统单独验证。
    [[nodiscard]] static StorageStatus checkNoteId(const QString& id);
    [[nodiscard]] static StorageStatus checkCaseFoldConflict(const QStringList& ids);

    static constexpr const char* kNoteExtension = ".md";

private:
    // 列出库目录内所有候选笔记 ID（保留文件名原有大小写）。目录不可访问返回 ReadFailed。
    [[nodiscard]] StorageStatus collectIds(QStringList* ids) const;
    // 在 ID 列表中找出与 id 折叠后相同的项，按原样写入 matches。
    static void matchIds(const QStringList& ids, const QString& id, QStringList* matches);
    // 列举 + 折叠冲突检查，供三个公开接口复用。
    [[nodiscard]] StorageStatus scanIds(QStringList* ids) const;
    [[nodiscard]] QString pathForId(const QString& id) const;

    StorageStatus writeNote(const Note& note, SaveMode mode, const QString* expectedMarkdown);
    StorageStatus lockForWrite(QLockFile& lock) const;
    StorageStatus checkExpected(const Note& expected) const;
    QDir dir_;
    bool validRoot_;
};

} // namespace p3
