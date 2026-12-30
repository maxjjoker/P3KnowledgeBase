#pragma once
#include "SavedNoteSnapshot.h"
#include "Protocol.h"
#include "SqlCheck.h"
#include <QProcess>

namespace p3 {
class Client final : public NoteStore, public SnapshotSource, public AttachmentStore, public SqlProbe {
public:
    explicit Client(QString library, QString endpoint = {});
    ~Client() override;
    bool connectService();
    void disconnectService() { stop(); }
    bool online() const;
    bool managed() const { return external.isEmpty(); }
    QString library() const { return directory; }
    QString errorMessage() const { return lastError; }
    qint64 serverPid() const { return pid; }
    wire::Obj inspect() const;
    StorageResult<QList<NoteSummary>> listNotes() const override;
    StorageResult<Note> loadNote(const NoteId&) const override;
    StorageStatus saveNote(const Note&, SaveMode) override;
    StorageStatus updateNote(const Note&,const QString&) override;
    StorageStatus moveToTrash(const Note&) override;
    StorageResult<QList<TrashEntry>> listTrash() const override;
    StorageStatus restoreNote(const QString&) override;
    StorageStatus renameNote(const Note&,const QString&,const LinkRewriter&) override;
    StorageStatus fetch(QList<NoteSummary>&,QList<Note>&,LinkGraph&) const override;
    StorageResult<QList<SearchHit>> query(const QString&) const override;
    StorageResult<QString> importFile(const QString&) override;
    StorageResult<QString> resolve(const QString&) const override;
    SqlCheck checkSql(bool) const override;
private:
    void stop();
    StorageStatus call(const QString&,wire::Obj={},wire::Obj* result=nullptr) const;
    QString directory,external;
    QProcess process;
    mutable QLocalSocket socket;
    mutable QString lastError;
    mutable qint64 sequence=0;
    qint64 pid=0;
};
} // namespace p3
