#pragma once

#include <QString>

namespace P3Acceptance {

// A 交付基线 SPEC.md 的首轮 B 模块验收 Mock：两行正文，标题后紧接列表项。
inline QString mockMarkdown()
{
    return QStringLiteral("# Qt 事件循环\n- 处理队列中的事件");
}

// 老师《P3知识库系统_四人分工与Agent提示词》S1-02 的原始样例（保留兼容验收）。
inline QString teacherPromptMockMarkdown()
{
    return QStringLiteral("# Qt 信号槽\n\n- 信号与槽的连接");
}

} // namespace P3Acceptance
