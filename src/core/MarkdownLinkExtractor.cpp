#include "MarkdownLinkExtractor.h"

#include <QSet>
#include <QStringView>

namespace p3 {
namespace {

// Check before trimming. A line break touching either delimiter invalidates the link.
bool hasValidTitleCharacters(QStringView title)
{
    for (const QChar ch : title) {
        if (ch == u'[' || ch == u']' || ch == u'\n' || ch == u'\r') {
            return false;
        }
    }
    return true;
}

// Extraction and renaming must agree on every span. Track the most recent [[
// so that a malformed outer opener does not hide a valid inner link.
template <typename Visitor>
void visitLinks(QStringView text, Visitor visit)
{
    qsizetype start = -1;
    for (qsizetype i = 0; i + 1 < text.size(); ++i) {
        const auto symbol = text[i];
        if ((symbol != u'[' && symbol != u']') || text[i + 1] != symbol) {
            continue;
        }
        if (symbol == u'[') {
            start = i + 2;
        } else if (start >= 0) {
            const auto raw = text.sliced(start, i - start);
            const auto title = raw.trimmed();
            if (!title.isEmpty() && hasValidTitleCharacters(raw)) {
                visit(title);
            }
            start = -1;
        }
        ++i; // consume the second delimiter character
    }
}

} // namespace

QStringList MarkdownLinkExtractor::extractLinks(const QString& markdown) const
{
    QStringList result;
    QSet<QString> seen;
    visitLinks(markdown, [&](QStringView span) {
        const auto title = span.toString();
        const auto key = title.toCaseFolded();
        if (!seen.contains(key)) {
            seen.insert(key);
            result.append(title);
        }
    });
    return result;
}

bool MarkdownLinkExtractor::canLinkTo(const QString& title)
{
    return !title.isEmpty() && title == title.trimmed() && hasValidTitleCharacters(title);
}

QString MarkdownLinkExtractor::rewriteLinks(const QString& markdown,
                                            const QString& oldId, const QString& newId)
{
    if (oldId == newId || !canLinkTo(oldId) || !canLinkTo(newId)) {
        return markdown;
    }

    const QString key = oldId.toCaseFolded();
    const QStringView source(markdown);
    QString result;
    qsizetype copied = 0;
    visitLinks(source, [&](QStringView title) {
        if (title.toString().toCaseFolded() != key) {
            return;
        }
        // Copy only unchanged spans. Delimiters, spaces and original CRLF survive.
        const qsizetype offset = title.data() - source.data();
        result += source.sliced(copied, offset - copied);
        result += newId;
        copied = offset + title.size();
    });
    if (copied == 0) return markdown;
    result += source.sliced(copied);
    return result;
}

} // namespace p3
