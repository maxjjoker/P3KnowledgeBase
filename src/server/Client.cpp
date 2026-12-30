#include "Client.h"
#include <QCoreApplication>
#include <QDir>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif
#include <QFileInfo>
#include <QRegularExpression>
using namespace wire;

namespace p3 {
Client::Client(QString path,QString endpoint):directory(path),external(endpoint)
{
    socket.setReadBufferSize(Limit+1);
#ifdef Q_OS_WIN
    process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a) {
        a->flags |= CREATE_NO_WINDOW;
    });
#endif
    process.setProcessChannelMode(QProcess::ForwardedErrorChannel);
}
Client::~Client() { stop(); }

bool Client::online() const
{
    return pid>0 && socket.state()==QLocalSocket::ConnectedState
        && (!managed() || process.state()==QProcess::Running);
}

void Client::stop()
{
    socket.abort();
    pid=0;
    // Disconnecting ends an auto-started server after its current operation.
    if (process.state()!=QProcess::NotRunning) process.waitForFinished(3000);
}

bool Client::connectService()
{
    if (online()) return true;
    stop();
    if (process.state()!=QProcess::NotRunning) {
        lastError="后台正在完成上次操作，请稍后重试。";
        return false;
    }
    QString endpoint=external;
    if (managed()) {
        auto exe=QCoreApplication::applicationDirPath()+"/P3Server";
#ifdef Q_OS_WIN
        exe+=".exe";
#endif
        process.start(exe,{"--library",directory,"--managed"});
        if (!process.waitForStarted(4000)) {
            lastError="无法启动 P3Server，请检查服务程序与 Qt6Network 组件是否在安装目录。";
            return false;
        }
        QElapsedTimer timer;
        timer.start();
        while (!process.canReadLine() && timer.elapsed()<6000)
            if (!process.waitForReadyRead(6000-int(timer.elapsed()))) break;
        endpoint=QString::fromLatin1(process.readLine().trimmed());
    }
    if (!QRegularExpression("\\Ap3-[a-f0-9]{32}\\z").match(endpoint).hasMatch()) {
        lastError="服务未启动或本机连接名称无效，请检查目录和程序版本。";
        return false;
    }
    socket.connectToServer(endpoint);
    if (!socket.waitForConnected(2500)) {
        lastError="无法连接本机服务，请检查 P3Server 是否在运行。";
        socket.abort();
        return false;
    }
    Obj info;
    const auto status=call("info",{},&info);
    const auto path=info["library"].toString();
    pid=info["pid"].toInteger();
    if (!status.ok() || pid<=0 || info["version"].toInt()!=Version
        || (managed() && pid!=process.processId()) || path.isEmpty()
        || (!directory.isEmpty() && QFileInfo(path)!=QFileInfo(directory))) {
        lastError="服务握手失败。请核对服务版本、知识库目录及是否已有其他客户端连接。";
        socket.abort();
        pid=0;
        return false;
    }
    directory=path;
    lastError.clear();
    return true;
}

StorageStatus Client::call(const QString& op,Obj request,Obj* result) const
{
    auto fail=[&](const QString& why) {
        socket.abort();
        lastError=why+"。请点击左侧后台按钮重新连接，草稿会保留。";
        return StorageStatus{StorageError::ReadFailed,lastError};
    };
    if (socket.state()!=QLocalSocket::ConnectedState) return fail("后台连接已断开");
    request["op"]=op;
    request["v"]=Version;
    request["seq"]=++sequence;
    const auto data=frame(request);
    if (data.size()>Limit) return {StorageError::WriteFailed,"请求超过 64 MiB，请缩小笔记体积。"};
    QElapsedTimer deadline;
    deadline.start();
    constexpr int timeout=12000;
    if (socket.write(data)!=data.size()) return fail("无法发送请求");
    socket.flush();
    while (!socket.canReadLine()) {
        const auto left=timeout-deadline.elapsed();
        if (left<=0 || socket.bytesAvailable()>=Limit || !socket.waitForReadyRead(int(left)))
            return fail("后台未返回完整结果，写入可能已完成，请先核对再操作");
    }
    const auto r=QJsonDocument::fromJson(socket.readLine()).object();
    const int code=r["code"].toInt(-1);
    if (r["seq"].toInteger()!=sequence || code<0 || code>int(StorageError::WriteFailed))
        return fail("后台应答无效");
    if (result) *result=r;
    return {StorageError(code),r["message"].toString()};
}

Obj Client::inspect() const
{
    Obj r;
    if (!call("info",{},&r).ok()) return {};
    return r;
}

static QList<NoteSummary> summaries(const Array& rows)
{
    QList<NoteSummary> result;
    for (auto row:rows) {
        auto a=row.toArray();
        result.append(NoteSummary{a.at(0).toString(),a.at(1).toString()});
    }
    return result;
}
StorageResult<QList<NoteSummary>> Client::listNotes() const
{
    Obj r;
    auto status=call("list",{},&r);
    return {summaries(r["rows"].toArray()),status};
}
StorageResult<Note> Client::loadNote(const NoteId& id) const
{
    Obj r;
    auto status=call("read",{{"id",id}},&r);
    return {readNote(r["note"].toObject()),status};
}
StorageStatus Client::saveNote(const Note& n,SaveMode mode)
{
    if (mode==SaveMode::CreateNew) return call("create",{{"note",note(n)}});
    const auto original=loadNote(n.id);
    if (!original.ok()) return original.status;
    return updateNote(n,original.value.markdown);
}
StorageStatus Client::updateNote(const Note& n,const QString& previous)
{
    return call("update",{{"note",note(n)},{"expected",previous}});
}
StorageStatus Client::moveToTrash(const Note& n)
{
    return call("trash",{{"note",note(n)}});
}
StorageStatus Client::renameNote(const Note& n,const QString& name,const LinkRewriter&)
{
    // The server applies its own link rewriter under the storage lock.
    return call("rename",{{"note",note(n)},{"to",name}});
}
StorageStatus Client::restoreNote(const QString& token) {return call("restore",{{"token",token}});}
StorageResult<QList<TrashEntry>> Client::listTrash() const
{
    Obj r;
    auto status=call("trashList",{},&r);
    QList<TrashEntry> items;
    for (auto v:r["rows"].toArray()) {
        const auto a=v.toArray();
        items.append(TrashEntry{a.at(0).toString(),a.at(1).toString(),
                              QDateTime::fromMSecsSinceEpoch(a.at(2).toInteger())});
    }
    return {items,status};
}
StorageResult<QString> Client::importFile(const QString& path)
{
    Obj r;
    auto status=call("import",{{"path",QFileInfo(path).absoluteFilePath()}},&r);
    return {r["path"].toString(),status};
}
StorageResult<QString> Client::resolve(const QString& path) const
{
    Obj r;
    auto status=call("resolve",{{"path",path}},&r);
    return {r["path"].toString(),status};
}
StorageStatus Client::fetch(QList<NoteSummary>& catalog,QList<Note>& notes,LinkGraph& graph) const
{
    Obj r;
    auto status=call("snapshot",{},&r);
    if (r.contains("catalog")) catalog=summaries(r["catalog"].toArray());
    if (!status.ok()) return status;
    notes.clear();
    graph={};
    graph.nodes=catalog;
    for (auto v:r["notes"].toArray()) notes.append(readNote(v.toObject()));
    for (auto v:r["edges"].toArray()) {
        const auto a=v.toArray();
        graph.edges.append(LinkEdge{a.at(0).toString(),a.at(1).toString()});
    }
    for (auto v:r["missing"].toArray()) {
        const auto a=v.toArray();
        graph.missing.append(MissingLink{a.at(0).toString(),a.at(1).toString()});
    }
    return {};
}
StorageResult<QList<SearchHit>> Client::query(const QString& text) const
{
    Obj r;
    auto status=call("search",{{"query",text}},&r);
    QList<SearchHit> hits;
    for (auto v:r["rows"].toArray()) {
        const auto a=v.toArray();
        hits.append(SearchHit{a.at(0).toString(),a.at(1).toString(),a.at(2).toString()});
    }
    return {hits,status};
}
SqlCheck Client::checkSql(bool current) const
{
    Obj r;
    auto status=call("sql",{{"current",current}},&r);
    return {r["drivers"].toVariant().toStringList(),
            r["version"].toString(),r["file"].toString(),r["read"].toString(),
            r["index"].toString(),status.ok()? r["error"].toString():status.message};
}
} // namespace p3
