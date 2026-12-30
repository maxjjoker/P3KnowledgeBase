# 0.5.0 集成增量

本次在已有四组模块上增加本机独立服务、跨进程客户端、状态窗口和集成测试。技术分工见 [源码入口](START_HERE.md)。以下为历史任务记录。

# Sprint 3 分工与交付状态

沿用四个模块的职责划分。本轮代码由 Codex 协助完成，以下为本机自动化结果。各成员用 [复测表](sprint3/Acceptance.md) 记录自己的姓名、环境、输入、实测和截图。任务编号与 [原开工任务](sprint3/Tasks-Start.md) 对应。

| 角色 | 任务号 | 实现或证据 | 状态 |
| --- | --- | --- | --- |
| A 集成 | S3-00、01 | [共享类型](include/p3/Sprint3.h)、接口格式及 [模拟服务测试](src/app/tests/ServiceTests.cpp) | 通过 |
| B 界面 | S3-02、05 | [图谱、附件、预览和查询改写](sprint3/reports/B/README.md) | 模块与集成回归通过 |
| C 核心 | S3-03、03b | [力导向算法、边界与耗时](sprint3/reports/C/README.md) | 模块与集成回归通过 |
| D 存储 | S3-04、06 | [附件复制、解析与异常测试](sprint3/reports/D/README.md) | 目录联接通过，单文件符号链接用例跳过 |
| A 集成 | S3-07、08 | [主窗口](src/app/MainWindow.cpp)、[生产装配](src/app/main.cpp) | 真实布局和附件服务已接入 |
| D、A | S3-09 | [搜索、链接、迁移与重启一致性](sprint3/reports/A/README.md) | 本机自动化通过 |
| A、全组 | S3-10 | [启动说明](README.md)、源码、运行包、测试日志与截图 | 本机打包和复测完成，跨机及组员亲测待补 |

仓库交付时由团队在自己的 Git 仓库完成验收提交及 `sprint3` 标签。当前工作区为 ZIP 副本，未代建团队分支或标签。
