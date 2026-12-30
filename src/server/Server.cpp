#include "Protocol.h"
#include "FileNoteStore.h"
#include "FileAttachmentStore.h"
#include "NoteGraphBuilder.h"
#include "MarkdownLinkExtractor.h"
#include "SqliteSearchIndex.h"
#include "SavedNoteSnapshot.h"
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLocalServer>
#include <QTimer>
#include <QUuid>
#include <cstdio>

using namespace p3;
using namespace wire;

class Service {
    FileNoteStore store;
    FileAttachmentStore attachments;
    SqliteSearchIndex index;
    NoteGraphBuilder graph;
    SavedNoteSnapshot snapshot{{&index,&graph}};
    Array history;
    qint64 count=0;
    bool dirty=true;
    StorageStatus refresh() {
        const auto status=snapshot.refresh(store);
        dirty=!status.ok();
        return status;
    }
    Obj mutation(const StorageStatus& status) {
        // A committed write remains successful even if the following index rebuild fails.
        if (status.ok()) dirty=true;
        return reply(status);
    }
    Obj dispatch(const QString& op,const Obj& q) {
        if (op=="info") {
            return reply({},{{"version",Version},{"pid",QCoreApplication::applicationPid()},
                {"library",store.libraryDirPath()},{"count",count},{"events",history},
                {"indexed",dirty ? -1 : index.indexedNoteCount()},
                {"edges",dirty ? -1 : int(snapshot.graph().edges.size())}});
        }
        if (op=="snapshot") {
            const auto status=refresh();
            Array catalog,notes,edges,missing;
            for (const auto& n:snapshot.catalog()) catalog.append(Array{n.id,n.title});
            if (status.ok()) {
                for (const auto& n:snapshot.notes()) notes.append(note(n));
                for (const auto& e:snapshot.graph().edges) edges.append(Array{e.sourceId,e.targetId});
                for (const auto& e:snapshot.graph().missing) missing.append(Array{e.sourceId,e.targetTitle});
            }
            return reply(status,{{"catalog",catalog},{"notes",notes},{"edges",edges},{"missing",missing}});
        }
        if (op=="list") {
            auto r=store.listNotes();
            Array rows;
            for (const auto& n:r.value) rows.append(Array{n.id,n.title});
            return reply(r.status,{{"rows",rows}});
        }
        if (op=="read" && q["id"].isString()) {
            auto r=store.loadNote(q["id"].toString());
            return reply(r.status,{{"note",note(r.value)}});
        }
        if (op=="create" || op=="update" || op=="trash" || op=="rename") {
            auto o=q["note"].toObject();
            const auto n=readNote(o);
            if (!o["id"].isString() || !o["body"].isString() || n.id!=n.title)
                return error("笔记字段不完整。");
            if (op=="create") return mutation(store.saveNote(n,SaveMode::CreateNew));
            if (op=="trash") return mutation(store.moveToTrash(n));
            if (op=="update" && q["expected"].isString())
                return mutation(store.updateNote(n,q["expected"].toString()));
            if (op=="rename" && q["to"].isString()) {
                const auto name=q["to"].toString();
                if (!MarkdownLinkExtractor::canLinkTo(name)) return error("笔记名称无效。");
                return mutation(store.renameNote(n,name,[&](const QString& body) {
                    return MarkdownLinkExtractor::rewriteLinks(body,n.id,name);
                }));
            }
            return error("缺少原始正文或目标名称。");
        }
        if (op=="trashList") {
            auto r=store.listTrash();
            Array rows;
            for (const auto& e:r.value) rows.append(Array{e.token,e.id,e.deletedAt.toMSecsSinceEpoch()});
            return reply(r.status,{{"rows",rows}});
        }
        if (op=="restore" && q["token"].isString()) return mutation(store.restoreNote(q["token"].toString()));
        if ((op=="import" || op=="resolve") && q["path"].isString()) {
            auto path=q["path"].toString();
            auto r=op=="import" ? attachments.importFile(path) : attachments.resolve(path);
            return reply(r.status,{{"path",r.value}});
        }
        if (op=="search" && q["query"].isString()) {
            if (dirty) {
                auto status=refresh();
                if (!status.ok()) return reply(status);
            }
            auto r=snapshot.search(q["query"].toString());
            Array hits;
            for (const auto& h:r.value) hits.append(Array{h.id,h.title,h.snippet});
            return reply(r.status,{{"rows",hits}});
        }
        if (op=="sql") {
            if (dirty) refresh();
            auto r=index.checkSql(!dirty && q["current"].toBool());
            return reply({},{{"drivers",Array::fromStringList(r.drivers)},{"version",r.version},
                {"file",r.fileResult},{"read",r.rowResult},{"index",r.indexResult},{"error",r.error}});
        }
        return error("未知操作或参数不完整。");
    }
public:
    explicit Service(const QString& dir):store(dir),attachments(dir) {}
    QByteArray handle(const QByteArray& data) {
        const auto q=QJsonDocument::fromJson(data).object();
        const auto op=q["op"].toString();
        auto response=(q["v"].toInt()==Version && q["seq"].isDouble())
            ? dispatch(op,q) : error("无效的请求或协议版本。");
        response["seq"]=q["seq"];
        QByteArray bytes=frame(response);
        if (bytes.size()>Limit) {
            response=error("响应超过 64 MiB，请缩小知识库或笔记体积。");
            response["seq"]=q["seq"];
            bytes=frame(response);
        }
        if (op!="info") {
            const bool ok=response["code"].toInt()==0 && response["error"].toString().isEmpty();
            history.prepend(Obj{{"n",++count},{"op",op.left(20)},{"ok",ok},
                {"time",QTime::currentTime().toString("HH:mm:ss")}});
            if (history.size()>10) history.removeLast();
        }
        return bytes;
    }
};

int main(int argc,char** argv)
{
    QCoreApplication app(argc,argv);
    app.setApplicationVersion("0.5.0");
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"library","Existing knowledge base directory","directory"});
    parser.addOption({"managed","Exit when the attached client disconnects"});
    parser.process(app);
    const QString dir=parser.value("library");
    if (dir.isEmpty() || !QDir(dir).exists()) {
        std::fprintf(stderr,"Use --library with an existing directory.\n");
        return 1;
    }
    const bool managed=parser.isSet("managed");
    const auto endpoint="p3-"+QUuid::createUuid().toString(QUuid::Id128);
    QLocalServer listener;
    listener.setSocketOptions(QLocalServer::UserAccessOption);
    if (!listener.listen(endpoint)) {qCritical()<<listener.errorString();return 2;}
    Service service(QDir(dir).absolutePath());
    QLocalSocket* active=nullptr;
    QTimer startup;
    startup.setSingleShot(true);
    if (managed) {
        QObject::connect(&startup,&QTimer::timeout,&app,&QCoreApplication::quit);
        startup.start(15000);
    }
    QObject::connect(&listener,&QLocalServer::newConnection,&app,[&] {
        while (auto* peer=listener.nextPendingConnection()) {
            if (active) {peer->abort();peer->deleteLater();continue;}
            active=peer;
            startup.stop();
            peer->setReadBufferSize(Limit+1);
            QObject::connect(peer,&QLocalSocket::disconnected,&app,[&,peer] {
                active=nullptr;
                peer->deleteLater();
                if (managed) app.quit();
            });
            // One newline-delimited UTF-8 request at a time, with bounded buffering.
            auto receive=[&,peer] {
                while (peer->canReadLine()) {
                    auto line=peer->readLine(Limit+1);
                    if (!line.endsWith('\n') || peer->bytesToWrite()>Limit) {peer->abort();return;}
                    const auto response=service.handle(line);
                    if (peer->write(response)!=response.size()) {peer->abort();return;}
                    peer->flush();
                }
                if (peer->bytesAvailable()>=Limit) peer->abort();
            };
            QObject::connect(peer,&QLocalSocket::readyRead,peer,receive);
            receive();
        }
    });
    // Only the random local endpoint is emitted. Never print user note contents.
    std::printf("%s\n",endpoint.toLatin1().constData());
    if (!managed) std::printf("P3Server PID %lld | Connect with P3KnowledgeBase.exe --server %s\n",
                               static_cast<long long>(app.applicationPid()),endpoint.toLatin1().constData());
    std::fflush(stdout);
    const int exitCode=app.exec();
    if (active) QObject::disconnect(active,nullptr,&app,nullptr);
    return exitCode;
}
