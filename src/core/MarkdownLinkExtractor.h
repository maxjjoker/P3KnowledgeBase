#pragma once

#include "p3/Contracts.h"

namespace p3 {

// 纯文本解析，不依赖窗口、文件系统或笔记库，可在模块内独立验收。
class MarkdownLinkExtractor final : public LinkExtractor
{
public:
    [[nodiscard]] QStringList extractLinks(const QString& markdown) const override;

    // Checks [[title]] syntax only. The store validates the filename separately.
    [[nodiscard]] static bool canLinkTo(const QString& title);
    // Rewrites every occurrence, including self-links, without reformatting the note.
    [[nodiscard]] static QString rewriteLinks(const QString& markdown,
                                              const QString& oldId, const QString& newId);
};

} // namespace p3
