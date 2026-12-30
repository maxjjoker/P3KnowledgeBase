#pragma once

#include "MarkdownLinkExtractor.h"
#include "p3/Sprint2.h"

namespace p3 {

// C（双链解析与图谱核心）S2-03 实现：按 SPEC.md「第二轮 · C 关系图」实现 LinkGraphBuilder。
// - 每条笔记对应一个节点，节点保留输入顺序；
// - 复用 MarkdownLinkExtractor 提取目标标题，按 toCaseFolded() 匹配真实笔记 ID；
// - 一篇笔记重复引用同一目标只记一条有向边，自引用保留一条自环；
// - 未匹配到笔记的目标标题按来源记入 missing，不进入节点和有效边。
class NoteGraphBuilder final : public LinkGraphBuilder
{
public:
    NoteGraphBuilder() = default;
    [[nodiscard]] LinkGraph build(const QList<Note>& notes) const override;

private:
    MarkdownLinkExtractor m_extractor;
};

} // namespace p3
