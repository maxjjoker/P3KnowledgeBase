// D 模块 S1-04 验收测试：单条笔记 UTF-8 读写闭环 + 笔记枚举。
//
// 独立控制台程序，不依赖窗口，只链接 Qt6::Core。
// 用法：FileNoteStoreTests.exe [临时目录的父目录]
//   默认使用系统临时目录。程序在父目录下创建独立的临时目录。
// 退出码：0 全部通过，1 存在失败项，2 无法准备测试目录。
//

#include "FileNoteStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QLockFile>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>

namespace {

using p3::FileNoteStore;
using p3::Note;
using p3::SaveMode;
using p3::StorageError;
using p3::StorageStatus;

QTextStream& out()
{
    static QTextStream stream(stdout);
    return stream;
}

int g_failed = 0;
int g_passed = 0;

#define CHECK(cond, detail)                                                                                   \
    do {                                                                                                      \
        if (cond) {                                                                                           \
            ++g_passed;                                                                                       \
            out() << "  [PASS] " << (detail) << "\n";                                                         \
        } else {                                                                                              \
            ++g_failed;                                                                                       \
            out() << "  [FAIL] " << (detail) << "  (行 " << __LINE__ << ")\n";                                \
        }                                                                                                     \
    } while (false)

QString errorName(StorageError code)
{
    switch (code) {
    case StorageError::None:
        return QStringLiteral("None");
    case StorageError::InvalidNoteId:
        return QStringLiteral("InvalidNoteId");
    case StorageError::NotFound:
        return QStringLiteral("NotFound");
    case StorageError::NameConflict:
        return QStringLiteral("NameConflict");
    case StorageError::ReadFailed:
        return QStringLiteral("ReadFailed");
    case StorageError::WriteFailed:
        return QStringLiteral("WriteFailed");
    }
    return QStringLiteral("Unknown");
}

void printStatus(const QString& label, const StorageStatus& status)
{
    out() << "      " << label
          << QStringLiteral(": code=%1(%2) message=%3\n")
                 .arg(static_cast<int>(status.code))
                 .arg(errorName(status.code), status.message.isEmpty() ? QStringLiteral("(空)") : status.message);
}

Note makeNote(const QString& id, const QString& markdown)
{
    Note note;
    note.id = id;
    note.title = id;
    note.markdown = markdown;
    return note;
}

// 用例 1：S1-04 核心 —— 保存后生成文件，读回内容与写入完全一致。
void testRoundTrip(const QString& lib)
{
    out() << "\n[用例1] 保存并读回一条中文笔记（S1-04 核心验收）\n";
    FileNoteStore store(lib);
    const QString body = QStringLiteral("# 事件循环\n处理队列中的事件");

    const StorageStatus saved = store.saveNote(makeNote(QStringLiteral("Qt事件循环"), body), SaveMode::CreateNew);
    printStatus(QStringLiteral("saveNote CreateNew"), saved);
    CHECK(saved.ok(), QStringLiteral("新建保存返回成功"));

    const QString filePath = lib + QStringLiteral("/Qt事件循环.md");
    CHECK(QFile::exists(filePath), QStringLiteral("库目录生成文件 Qt事件循环.md"));

    QFile diskFile(filePath);
    diskFile.open(QIODevice::ReadOnly);
    const QByteArray raw = diskFile.readAll();
    diskFile.close();
    CHECK(raw == body.toUtf8(), QStringLiteral("磁盘字节等于正文 UTF-8，共 %1 字节").arg(raw.size()));
    CHECK(!raw.contains("\r"), QStringLiteral("按 \\n 保存，未混入 \\r"));
    CHECK(raw.count('\n') == 1, QStringLiteral("正文含 1 个换行"));

    const auto loaded = store.loadNote(QStringLiteral("Qt事件循环"));
    printStatus(QStringLiteral("loadNote"), loaded.status);
    CHECK(loaded.ok(), QStringLiteral("读回成功"));
    CHECK(loaded.value.markdown == body, QStringLiteral("读回两行中文正文与写入完全一致"));
    CHECK(loaded.value.id == QStringLiteral("Qt事件循环"), QStringLiteral("读回 id 等于文件名原名"));
    CHECK(loaded.value.title == loaded.value.id, QStringLiteral("首轮 title 与 id 相同"));
    out() << "      读回正文: [" << loaded.value.markdown << "]\n";
    out() << "      磁盘字节(前48): " << raw.toHex(' ').left(48) << "\n";
}

// 用例 2：用新正文覆盖保存，再读到新内容。
void testOverwrite(const QString& lib)
{
    out() << "\n[用例2] 覆盖保存后读到新内容\n";
    FileNoteStore store(lib);
    const QString updated =
        QStringLiteral("# 事件循环（修订）\n1. 信号触发槽函数\n2. 队列按顺序处理\n3. 中文与换行都要保持");

    const StorageStatus saved =
        store.saveNote(makeNote(QStringLiteral("Qt事件循环"), updated), SaveMode::UpdateExisting);
    printStatus(QStringLiteral("saveNote UpdateExisting"), saved);
    CHECK(saved.ok(), QStringLiteral("更新保存返回成功"));

    const auto loaded = store.loadNote(QStringLiteral("Qt事件循环"));
    CHECK(loaded.ok(), QStringLiteral("更新后读回成功"));
    CHECK(loaded.value.markdown == updated, QStringLiteral("读回等于新正文（4 行）"));
    CHECK(loaded.value.markdown.count(QLatin1Char('\n')) == 3, QStringLiteral("换行数保持为 3"));
    out() << "      更新后正文:\n";
    const QStringList lines = updated.split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        out() << "        | " << line << "\n";
    }

    const QStringList files = QDir(lib).entryList({QStringLiteral("*事件循环.md")}, QDir::Files);
    CHECK(files.size() == 1, QStringLiteral("覆盖保存后库里仍只有 1 个同名文件，实际 %1").arg(files.size()));
}

// 用例 3：读取缺失笔记返回明确错误，程序继续正常运行。
void testMissing(const QString& lib)
{
    out() << "\n[用例3] 缺失笔记返回 NotFound\n";
    FileNoteStore store(lib);
    const auto loaded = store.loadNote(QStringLiteral("不存在的笔记"));
    printStatus(QStringLiteral("loadNote 缺失"), loaded.status);
    CHECK(loaded.status.code == StorageError::NotFound, QStringLiteral("错误码为 NotFound"));
    CHECK(!loaded.status.message.isEmpty(), QStringLiteral("带可读中文提示"));
    CHECK(!loaded.ok(), QStringLiteral("ok() 为 false，调用方可直接判断"));

    const StorageStatus updated =
        store.saveNote(makeNote(QStringLiteral("不存在的笔记"), QStringLiteral("内容")), SaveMode::UpdateExisting);
    printStatus(QStringLiteral("saveNote UpdateExisting 缺失"), updated);
    CHECK(updated.code == StorageError::NotFound, QStringLiteral("更新缺失笔记返回 NotFound"));
    CHECK(store.listNotes().ok(), QStringLiteral("出错后状态正常，列举仍可成功"));
}

// 用例 4：非法编号按契约返回 InvalidNoteId。
void testInvalidId(const QString& lib)
{
    out() << "\n[用例4] 非法编号返回 InvalidNoteId\n";
    FileNoteStore store(lib);
    struct Case
    {
        const char* label;
        QString id;
    };
    const Case cases[] = {
        {"空字符串", QString()},
        {"点", QStringLiteral(".")},
        {"双点", QStringLiteral("..")},
        {"相对路径 ../逃逸", QStringLiteral("../逃逸")},
        {"反斜杠路径", QStringLiteral("sub\\note")},
        {"正斜杠路径", QStringLiteral("sub/note")},
        {"Windows 禁用字符冒号", QStringLiteral("笔记:1")},
        {"Windows 禁用字符问号", QStringLiteral("笔记?")},
        {"保留设备名 CON", QStringLiteral("CON")},
        {"以点结尾", QStringLiteral("笔记.")},
    };

    for (const Case& item : cases) {
        const StorageStatus saved = store.saveNote(makeNote(item.id, QStringLiteral("正文")), SaveMode::CreateNew);
        CHECK(saved.code == StorageError::InvalidNoteId,
              QStringLiteral("saveNote %1 -> %2").arg(QString::fromUtf8(item.label), errorName(saved.code)));
        const auto loaded = store.loadNote(item.id);
        CHECK(loaded.status.code == StorageError::InvalidNoteId,
              QStringLiteral("loadNote %1 -> %2").arg(QString::fromUtf8(item.label), errorName(loaded.status.code)));
    }
    const int beforeCount = QDir(lib).entryList({QStringLiteral("*.md")}, QDir::Files).size();
    printStatus(QStringLiteral("非法编号后的提示语"),
                store.saveNote(makeNote(QStringLiteral("../逃逸"), QStringLiteral("正文")), SaveMode::CreateNew));
    const int afterCount = QDir(lib).entryList({QStringLiteral("*.md")}, QDir::Files).size();
    CHECK(beforeCount == afterCount, QStringLiteral("非法编号不会在库内创建任何文件"));
}

// 用例 5：title 与 id 不一致归入 InvalidNoteId。
void testTitleMismatch(const QString& lib)
{
    out() << "\n[用例5] title 与 id 不一致返回 InvalidNoteId\n";
    FileNoteStore store(lib);
    Note note;
    note.id = QStringLiteral("信号槽");
    note.title = QStringLiteral("Qt 信号槽");
    note.markdown = QStringLiteral("# 信号槽");
    const StorageStatus saved = store.saveNote(note, SaveMode::CreateNew);
    printStatus(QStringLiteral("saveNote title 不一致"), saved);
    CHECK(saved.code == StorageError::InvalidNoteId, QStringLiteral("错误码为 InvalidNoteId"));
}

// 用例 6：重名新建返回 NameConflict，且不破坏原笔记。
void testNameConflict(const QString& lib)
{
    out() << "\n[用例6] 重名新建返回 NameConflict（含大小写折叠）\n";
    FileNoteStore store(lib);
    const StorageStatus again =
        store.saveNote(makeNote(QStringLiteral("Qt事件循环"), QStringLiteral("重复内容")), SaveMode::CreateNew);
    printStatus(QStringLiteral("同名新建"), again);
    CHECK(again.code == StorageError::NameConflict, QStringLiteral("已存在时新建返回 NameConflict"));

    const StorageStatus folded =
        store.saveNote(makeNote(QStringLiteral("qt事件循环"), QStringLiteral("重复内容")), SaveMode::CreateNew);
    CHECK(folded.code == StorageError::NameConflict, QStringLiteral("小写 qt事件循环 新建同样返回 NameConflict"));

    const QStringList sameFold = QDir(lib).entryList({QStringLiteral("*事件循环.md")}, QDir::Files | QDir::Hidden);
    CHECK(sameFold.size() == 1, QStringLiteral("失败的新建不会多出文件，实际 %1 个").arg(sameFold.size()));

    const auto original = store.loadNote(QStringLiteral("Qt事件循环"));
    CHECK(original.ok() && original.value.markdown.startsWith(QStringLiteral("# 事件循环（修订）")),
          QStringLiteral("重名失败未破坏原笔记内容"));
}

// 用例 7：listNotes 枚举、排序与过滤。
void testListNotes(const QString& lib, const QString& root)
{
    out() << "\n[用例7] 笔记枚举、排序与过滤\n";
    FileNoteStore store(lib);
    const StorageStatus seed1 =
        store.saveNote(makeNote(QStringLiteral("模型视图"), QStringLiteral("# 模型视图")), SaveMode::CreateNew);
    CHECK(seed1.ok(), QStringLiteral("追加示例笔记 模型视图"));
    const StorageStatus seed2 =
        store.saveNote(makeNote(QStringLiteral("信号槽"), QStringLiteral("# 信号槽")), SaveMode::CreateNew);
    CHECK(seed2.ok(), QStringLiteral("追加示例笔记 信号槽"));

    QFile notMarkdown(lib + QStringLiteral("/说明.txt"));
    notMarkdown.open(QIODevice::WriteOnly);
    notMarkdown.write("not a note");
    notMarkdown.close();
    QDir(lib).mkpath(QStringLiteral("子目录"));
    QFile innerMd(lib + QStringLiteral("/子目录/嵌套.md"));
    innerMd.open(QIODevice::WriteOnly);
    innerMd.write("# nested");
    innerMd.close();

    const auto listed = store.listNotes();
    printStatus(QStringLiteral("listNotes"), listed.status);
    CHECK(listed.ok(), QStringLiteral("列举成功"));

    QStringList ids;
    for (const auto& summary : listed.value) {
        ids.append(summary.id);
        out() << "      列出: id=" << summary.id << " title=" << summary.title << "\n";
    }
    CHECK(!ids.contains(QStringLiteral("说明")), QStringLiteral("跳过非 .md 文件"));
    CHECK(!ids.contains(QStringLiteral("嵌套")), QStringLiteral("跳过子目录内的 .md"));
    CHECK(ids.contains(QStringLiteral("Qt事件循环")), QStringLiteral("包含中文笔记 Qt事件循环"));
    CHECK(!ids.isEmpty() && ids.first() == QStringLiteral("Qt事件循环"),
          QStringLiteral("按折叠后 ID 升序，首项为 Qt事件循环"));
    bool sorted = true;
    for (int i = 1; i < ids.size(); ++i) {
        if (ids.at(i - 1).toCaseFolded() > ids.at(i).toCaseFolded()) {
            sorted = false;
        }
    }
    CHECK(sorted, QStringLiteral("列表整体按折叠后 ID 升序排列"));
    CHECK(ids.size() == 3, QStringLiteral("库内共 3 条笔记，实际 %1").arg(ids.size()));
    bool titleMatchesId = true;
    for (const auto& summary : listed.value) {
        if (summary.title != summary.id) {
            titleMatchesId = false;
        }
    }
    CHECK(titleMatchesId, QStringLiteral("每条 title 等于 id"));

    const QString emptyLib = root + QStringLiteral("/empty-kb");
    QDir().mkpath(emptyLib);
    FileNoteStore emptyStore(emptyLib);
    const auto emptyList = emptyStore.listNotes();
    CHECK(emptyList.ok() && emptyList.value.isEmpty(), QStringLiteral("空库返回成功且列表为空"));
}

// 用例 8：库目录不可访问返回 ReadFailed（只构造路径，不删除任何东西）。
void testUnreadableLibrary(const QString& root)
{
    out() << "\n[用例8] 库目录不可访问返回 ReadFailed\n";
    const QString missing = root + QStringLiteral("/missing-kb-not-created");
    FileNoteStore store(missing);
    CHECK(!store.isLibraryUsable(), QStringLiteral("isLibraryUsable() 为 false"));
    const auto listed = store.listNotes();
    printStatus(QStringLiteral("listNotes 目录缺失"), listed.status);
    CHECK(listed.status.code == StorageError::ReadFailed, QStringLiteral("目录不可访问返回 ReadFailed"));
    const auto loaded = store.loadNote(QStringLiteral("任意笔记"));
    CHECK(loaded.status.code == StorageError::ReadFailed, QStringLiteral("缺失目录下读取返回 ReadFailed"));
}

// 用例 9：折叠后同名的冲突判定（函数级，不依赖文件系统大小写敏感性）。
void testCaseFoldConflict()
{
    out() << "\n[用例9] 折叠后同名的冲突判定\n";
    const StorageStatus clash =
        FileNoteStore::checkCaseFoldConflict({QStringLiteral("Abc笔记"), QStringLiteral("abc笔记")});
    printStatus(QStringLiteral("checkCaseFoldConflict 同名"), clash);
    CHECK(clash.code == StorageError::NameConflict, QStringLiteral("大小写不同但折叠相同 -> NameConflict"));
    const StorageStatus unique = FileNoteStore::checkCaseFoldConflict(
        {QStringLiteral("信号槽"), QStringLiteral("Qt事件循环"), QStringLiteral("qt模型")});
    CHECK(unique.ok(), QStringLiteral("折叠后互不相同 -> 无冲突"));
    out() << "      说明: NTFS 本身会合并同名文件，此项防止从其他机器拷入示例库时出现重复。\n";
}

// 用例 10：空正文允许保存与读回。
void testEmptyBody(const QString& lib)
{
    out() << "\n[用例10] 空正文允许保存与读回\n";
    FileNoteStore store(lib);
    const StorageStatus saved = store.saveNote(makeNote(QStringLiteral("空白笔记"), QString()), SaveMode::CreateNew);
    printStatus(QStringLiteral("saveNote 空正文"), saved);
    CHECK(saved.ok(), QStringLiteral("空正文保存成功"));
    const auto loaded = store.loadNote(QStringLiteral("空白笔记"));
    CHECK(loaded.ok() && loaded.value.markdown.isEmpty(), QStringLiteral("读回正文仍为空"));
}

// 用例 11：反复保存读回内容稳定（含空行与结尾）。
void testStableRoundTrip(const QString& lib)
{
    out() << "\n[用例11] 反复保存读回内容稳定\n";
    FileNoteStore store(lib);
    const QString body = QStringLiteral("# 稳定性\n第一行中文\n第二行\n\n结尾\n\n");
    for (int i = 0; i < 3; ++i) {
        const SaveMode mode = (i == 0) ? SaveMode::CreateNew : SaveMode::UpdateExisting;
        const StorageStatus saved = store.saveNote(makeNote(QStringLiteral("稳定性检查"), body), mode);
        CHECK(saved.ok(), QStringLiteral("第 %1 次保存成功").arg(i + 1));
        const auto loaded = store.loadNote(QStringLiteral("稳定性检查"));
        CHECK(loaded.ok() && loaded.value.markdown == body,
              QStringLiteral("第 %1 次读回与写入完全一致（含空行）").arg(i + 1));
    }
}

// 用例 12：模拟其他实例持有写锁，核对原文件和解锁后的重试。
void testWriteFailureKeepsOriginal(const QString& lib)
{
    out() << "\n[用例12] 写入失败保留原文件（故障注入）\n";
    FileNoteStore store(lib);
    const QString id = QStringLiteral("故障注入笔记");
    const QString original = QStringLiteral("# 原始内容\n不该被覆盖");
    CHECK(store.saveNote(makeNote(id, original), SaveMode::CreateNew).ok(), QStringLiteral("先正常创建一条笔记"));

    QLockFile competingWriter(QDir(lib).filePath(QStringLiteral(".p3-write.lock")));
    CHECK(competingWriter.tryLock(0), QStringLiteral("占用写锁以模拟并行保存"));

    const StorageStatus failed =
        store.saveNote(makeNote(id, QStringLiteral("# 新内容\n应当写不进去")), SaveMode::UpdateExisting);
    printStatus(QStringLiteral("saveNote 写锁占用"), failed);
    CHECK(failed.code == StorageError::WriteFailed,
          QStringLiteral("保存失败返回 WriteFailed，实际 %1").arg(errorName(failed.code)));
    CHECK(!failed.message.isEmpty(), QStringLiteral("失败带可读中文提示"));

    const auto loaded = store.loadNote(id);
    CHECK(loaded.ok() && loaded.value.markdown == original,
          QStringLiteral("失败后原文件内容完整保留，读回=[%1]").arg(loaded.value.markdown));

    competingWriter.unlock();
    const StorageStatus retry =
        store.saveNote(makeNote(id, QStringLiteral("# 原始内容\n不该被覆盖\n重试后写入")), SaveMode::UpdateExisting);
    CHECK(retry.ok(), QStringLiteral("解除故障后重试更新成功"));
    const auto updated = store.loadNote(id);
    CHECK(updated.ok() && updated.value.markdown.endsWith(QStringLiteral("重试后写入")),
          QStringLiteral("重试后从磁盘读到新内容"));
}

// 用例 13：用小写 id 更新已有笔记，仍只保留一份文件与原大小写。
void testUpdateKeepsSingleFile(const QString& lib)
{
    out() << "\n[用例13] 小写编号更新保留原文件名\n";
    FileNoteStore store(lib);
    const StorageStatus saved = store.saveNote(
        makeNote(QStringLiteral("qt事件循环"), QStringLiteral("# 事件循环\n小写编号更新")), SaveMode::UpdateExisting);
    printStatus(QStringLiteral("saveNote 小写 id 更新"), saved);
    CHECK(saved.ok(), QStringLiteral("小写编号更新已有笔记成功"));

    const QStringList files = QDir(lib).entryList({QStringLiteral("*事件循环.md")}, QDir::Files | QDir::Hidden);
    CHECK(files.size() == 1 && files.first() == QStringLiteral("Qt事件循环.md"),
          QStringLiteral("库里仍只有 Qt事件循环.md，实际 %1").arg(files.join(QStringLiteral("、"))));

    const auto loaded = store.loadNote(QStringLiteral("Qt事件循环"));
    CHECK(loaded.ok() && loaded.value.markdown == QStringLiteral("# 事件循环\n小写编号更新"),
          QStringLiteral("按原大小写读回更新后的正文"));
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    const QStringList args = QCoreApplication::arguments();
    const QDir parent(args.size() > 1 ? args.at(1) : QDir::tempPath());
    QTemporaryDir testDir(parent.absoluteFilePath(QStringLiteral("p3-s104-XXXXXX")));
    if (!testDir.isValid()) {
        out() << "无法创建独立测试目录，请传入一个已存在的可写目录。\n";
        out().flush();
        return 2;
    }
    const QString root = testDir.path();
    const QString lib = root + QStringLiteral("/kb");
    if (!QDir().mkpath(lib)) {
        out() << "无法创建测试库目录 " << lib << "，请传入一个可写目录作为参数。\n";
        out().flush();
        return 2;
    }

    out() << "========================================================\n";
    out() << "P3 知识库 · D 模块 · S1-04 验收测试（单笔记读写闭环）\n";
    out() << "测试根目录: " << root << "\n";
    out() << "临时库目录: " << lib << "\n";
    out() << "Qt 运行时: " << qVersion() << "\n";
    out() << "========================================================\n";

    testRoundTrip(lib);
    testOverwrite(lib);
    testMissing(lib);
    testInvalidId(lib);
    testTitleMismatch(lib);
    testNameConflict(lib);
    testListNotes(lib, root);
    testUnreadableLibrary(root);
    testCaseFoldConflict();
    testEmptyBody(lib);
    testStableRoundTrip(lib);
    testWriteFailureKeepsOriginal(lib);
    testUpdateKeepsSingleFile(lib);

    out() << "\n========================================================\n";
    out() << QStringLiteral("结果: 通过 %1 项, 失败 %2 项\n").arg(g_passed).arg(g_failed);
    out() << QStringLiteral("库目录最终内容: %1\n")
                 .arg(QDir(lib).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden)
                          .join(QStringLiteral(" | ")));
    out() << QStringLiteral("退出码: %1（0 = 全部通过）\n").arg(g_failed == 0 ? 0 : 1);
    out().flush();

    return g_failed == 0 ? 0 : 1;
}
