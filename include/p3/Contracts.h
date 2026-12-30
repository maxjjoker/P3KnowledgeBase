#pragma once

#include <QList>
#include <QString>
#include <QStringList>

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

class NoteStore {
public:
    virtual ~NoteStore() = default;

    [[nodiscard]] virtual StorageResult<QList<NoteSummary>> listNotes() const = 0;
    [[nodiscard]] virtual StorageResult<Note> loadNote(const NoteId& id) const = 0;
    [[nodiscard]] virtual StorageStatus saveNote(const Note& note, SaveMode mode) = 0;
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
