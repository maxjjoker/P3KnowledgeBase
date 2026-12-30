// D 模块：示例库一致性检查。
//
// 独立控制台程序，只链接 Qt6::Core，不依赖窗口。
// 用法：FixturesCheck.exe [示例库目录]
//   不传参数时使用可执行文件相对路径 tests/fixtures/示例库。
// 退出码：0 示例库与 SPEC 口径一致，1 存在偏差。
//
// 目的：让 A/B/C 能一条命令确认示例库内容没被误改，同时把 listNotes()
// 的真实顺序与逐条读回结果打印出来，作为验收证据的一部分。

#include "FileNoteStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTextStream>

namespace {

using p3::FileNoteStore;
using p3::StorageError;

QTextStream& out()
{
    static QTextStream stream(stdout);
    return stream;
}

int g_failed = 0;

void expect(bool cond, const QString& detail)
{
    if (cond) {
        out() << "  [PASS] " << detail << "\n";
    } else {
        ++g_failed;
        out() << "  [FAIL] " << detail << "\n";
    }
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    // 命令行传中文路径在某些 shell 下会丢编码，因此默认从当前工作目录推导，
    // 其次尝试可执行文件所在目录。
    QStringList candidates;
    const QStringList args = QCoreApplication::arguments();
    if (args.size() > 1 && !args.at(1).isEmpty()) {
        candidates << args.at(1);
    }
    candidates << QDir::currentPath() + QStringLiteral("/tests/fixtures/示例库")
               << QCoreApplication::applicationDirPath() + QStringLiteral("/../tests/fixtures/示例库")
               << QCoreApplication::applicationDirPath() + QStringLiteral("/tests/fixtures/示例库");

    QString lib;
    for (const QString& candidate : candidates) {
        const QString absolute = QDir(candidate).absolutePath();
        if (QDir(absolute).exists()) {
            lib = absolute;
            break;
        }
    }
    if (lib.isEmpty()) {
        lib = QDir(candidates.last()).absolutePath();
    }

    out() << "========================================================\n";
    out() << "P3 知识库 · D 模块 · 示例库一致性检查\n";
    out() << "示例库目录: " << lib << "\n";
    out() << "========================================================\n";

    if (!QDir(lib).exists()) {
        out() << "示例库目录不存在，请把它作为参数传入。\n";
        out().flush();
        return 1;
    }

    FileNoteStore store(lib);
    expect(store.isLibraryUsable(), QStringLiteral("示例库目录可访问"));

    const auto listed = store.listNotes();
    expect(listed.ok(), QStringLiteral("listNotes() 成功"));

    QStringList ids;
    for (const auto& summary : listed.value) {
        ids.append(summary.id);
        out() << "      列出: id=" << summary.id << "  title=" << summary.title << "\n";
    }

    const QStringList expected = {
        QStringLiteral("Qt事件循环"),
        QStringLiteral("qvariant 类型转换"),
        QStringLiteral("信号槽语法与新旧风格"),
        QStringLiteral("模型视图Delegate"),
    };
    expect(ids == expected, QStringLiteral("顺序与数量等于预期 4 条，实际 %1 条: %2").arg(ids.size()).arg(ids.join(QStringLiteral("、"))));
    expect(!ids.contains(QStringLiteral("说明")), QStringLiteral("已跳过非 .md 文件 说明.txt"));
    expect(!ids.contains(QStringLiteral("嵌套笔记")), QStringLiteral("已跳过子目录内的 嵌套笔记.md"));
    expect(!ids.contains(QStringLiteral("旧版备份")), QStringLiteral("已跳过备份文件 旧版备份.md.p3bak"));

    for (const QString& id : expected) {
        const auto loaded = store.loadNote(id);
        expect(loaded.ok(), QStringLiteral("loadNote(%1) 成功").arg(id));
        if (loaded.ok()) {
            QFile original(QDir(lib).filePath(id + QStringLiteral(".md")));
            expect(original.open(QIODevice::ReadOnly)
                       && loaded.value.markdown == QString::fromUtf8(original.readAll()),
                   QStringLiteral("%1: 保留文件末尾与原有换行").arg(id));
            const QStringList lines = loaded.value.markdown.split(QLatin1Char('\n'));
            expect(loaded.value.id == id && loaded.value.title == id,
                   QStringLiteral("%1: id 与 title 等于文件名").arg(id));
            const bool hasCr = loaded.value.markdown.contains(QLatin1Char('\r'));
            if (id == QStringLiteral("Qt事件循环")) {
                expect(hasCr, QStringLiteral("CRLF 文件原样读回，\\r 保留"));
                out() << "      说明: 本文件磁盘为 CRLF，读回含 "
                      << loaded.value.markdown.count(QLatin1Char('\r')) << " 个 \\r；"
                      << "存储层按 \\n 切分仍得到 " << lines.size() << " 行\n";
            } else {
                expect(!hasCr, QStringLiteral("%1: 磁盘为 LF，读回正文不含 \\r，共 %2 行、%3 字")
                                   .arg(id)
                                   .arg(lines.size())
                                   .arg(loaded.value.markdown.size()));
            }
            out() << "      " << id << " 首行: " << lines.first() << "\n";
        }
    }

    const auto missing = store.loadNote(QStringLiteral("旧版备份"));
    expect(missing.status.code == StorageError::NotFound,
           QStringLiteral("loadNote(旧版备份) 返回 NotFound，实际 %1").arg(static_cast<int>(missing.status.code)));

    out() << "\n========================================================\n";
    out() << QStringLiteral("结果: %1\n").arg(g_failed == 0 ? QStringLiteral("示例库与 SPEC 口径一致") : QStringLiteral("存在 %1 项偏差").arg(g_failed));
    out() << QStringLiteral("退出码: %1\n").arg(g_failed == 0 ? 0 : 1);
    out().flush();
    return g_failed == 0 ? 0 : 1;
}
