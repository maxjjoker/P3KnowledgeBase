#include "MarkdownLinkExtractor.h"

namespace p3 {
namespace {

// 按 SPEC.md：用 toCaseFolded() 做大小写折叠去重，保留首次写法与顺序。
QString foldKey(const QString& title)
{
    return title.trimmed().toCaseFolded();
}

bool containsFolded(const QStringList& seen, const QString& folded)
{
    for (const QString& item : seen) {
        if (foldKey(item) == folded) {
            return true;
        }
    }
    return false;
}

// 校验原始内容，以免去除空白时把标记内的换行一并去掉。
bool hasValidTitleCharacters(const QString& title)
{
    for (const QChar ch : title) {
        if (ch == u'[' || ch == u']' || ch == u'\n' || ch == u'\r') {
            return false;
        }
    }
    return true;
}

} // namespace

QStringList MarkdownLinkExtractor::extractLinks(const QString& markdown) const
{
    QStringList result;
    QStringList seen;
    int cursor = 0;
    const int length = markdown.size();

    while (cursor < length) {
        const int open = markdown.indexOf(u"[[", cursor);
        if (open < 0) {
            break;
        }
        const int close = markdown.indexOf(u"]]", open + 2);
        if (close < 0) {
            // 未闭合标记：跳过，不报错
            break;
        }
        // 闭合前又出现 [[：外层 opener 视为畸形，改从内层重新扫描
        const int nested = markdown.indexOf(u"[[", open + 2);
        if (nested >= 0 && nested < close) {
            cursor = nested;
            continue;
        }

        const QString raw = markdown.mid(open + 2, close - (open + 2));
        const QString title = raw.trimmed();
        const QString key = foldKey(title);
        if (!title.isEmpty() && hasValidTitleCharacters(raw) && !containsFolded(seen, key)) {
            seen.append(title);
            result.append(title);
        }
        cursor = close + 2;
    }
    return result;
}

} // namespace p3
