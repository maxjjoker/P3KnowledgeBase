#pragma once

#include "p3/Contracts.h"

namespace p3 {

// C（双链解析与图谱核心）Sprint 1 实现：严格按 SPEC.md 实现 LinkExtractor 契约。
// 纯文本解析，不依赖窗口、文件系统或笔记库，可在模块内独立验收。
class MarkdownLinkExtractor final : public LinkExtractor
{
public:
    [[nodiscard]] QStringList extractLinks(const QString& markdown) const override;
};

} // namespace p3
