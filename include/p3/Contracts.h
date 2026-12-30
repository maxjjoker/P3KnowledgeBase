#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

namespace p3 {

// A note's file name without the .md extension. Teams pass this ID, never a path.
using NoteId = QString;

struct NoteSummary {
    NoteId id;
    QString title;
};

struct Note {
    NoteId id;
    QString title;
    QString markdown;
};

enum class StorageError {
    None,
    InvalidNoteId,
    NotFound,
    NameConflict,
    ReadFailed,
    WriteFailed,
};

struct StorageStatus {
    StorageError code = StorageError::None;
    QString message;

    [[nodiscard]] bool ok() const noexcept { return code == StorageError::None; }
};

template <typename Value>
struct StorageResult {
    Value value{};
    StorageStatus status;

    [[nodiscard]] bool ok() const noexcept { return status.ok(); }
};

enum class SaveMode {
    CreateNew,
    UpdateExisting,
};

struct TrashEntry {
    QString token;
    NoteId id;
    QDateTime deletedAt;
};

using LinkRewriter = std::function<QString(const QString&)>;

class NoteStore {
public:
    virtual ~NoteStore() = default;

    [[nodiscard]] virtual StorageResult<QList<NoteSummary>> listNotes() const = 0;
    [[nodiscard]] virtual StorageResult<Note> loadNote(const NoteId& id) const = 0;
    [[nodiscard]] virtual StorageStatus saveNote(const Note& note, SaveMode mode) = 0;

    // Read a canonical entry from the current listNotes() pass only.
    [[nodiscard]] virtual StorageResult<Note> loadListedNote(const NoteSummary& entry) const
    {
        return loadNote(entry.id);
    }

    // File-backed stores can check the expected body inside their write lock.
    [[nodiscard]] virtual StorageStatus updateNote(const Note& note, const QString& expectedMarkdown)
    {
        const auto current = loadNote(note.id);
        if (!current.ok()) return current.status;
        if (current.value.markdown != expectedMarkdown) return editConflict();
        return saveNote(note, SaveMode::UpdateExisting);
    }

    // The original in-memory test stores remain usable without file operations.
    [[nodiscard]] virtual StorageStatus moveToTrash(const Note&) { return unsupported(); }
    [[nodiscard]] virtual StorageResult<QList<TrashEntry>> listTrash() const
    {
        return {{}, unsupported()};
    }
    [[nodiscard]] virtual StorageStatus restoreNote(const QString&) { return unsupported(); }
    [[nodiscard]] virtual StorageStatus renameNote(const Note&, const QString&, const LinkRewriter&)
    {
        return unsupported();
    }

protected:
    static StorageStatus unsupported()
    {
        return {StorageError::WriteFailed, QStringLiteral("当前存储不支持笔记管理。")};
    }

    static StorageStatus editConflict()
    {
        return {StorageError::NameConflict, QStringLiteral(
            "磁盘上的笔记已被修改，未覆盖文件。当前草稿已保留，请先复制草稿，再重新打开笔记核对。")};
    }
};

class LinkExtractor {
public:
    virtual ~LinkExtractor() = default;

    [[nodiscard]] virtual QStringList extractLinks(const QString& markdown) const = 0;
};

// The editor exposes unsaved text. The application controls storage and navigation.
class NoteEditor {
public:
    virtual ~NoteEditor() = default;

    virtual void setMarkdown(const QString& markdown) = 0;
    [[nodiscard]] virtual QString markdown() const = 0;
};

class NoteNavigator {
public:
    virtual ~NoteNavigator() = default;

    virtual void openNote(const NoteId& id) = 0;
};

} // namespace p3
