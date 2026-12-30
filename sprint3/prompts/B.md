# B 的第三轮任务

请按顺序每次只复制一段，交付范围和依赖见根目录 Tasks.md。

### B · S3-02　图谱接收外部坐标

> 我负责 Qt 6 知识库 P3 的 B。请先读 SPEC.md 第三轮约定与 include/p3/Sprint3.h，这次只做 S3-02。只改 src/ui/。在 GraphView 增加 SPEC 约定的 setLayoutGraph，复用现有节点、有向边、缺页统计与点击逻辑。用 SPEC 四个模拟坐标，打乱传入顺序。核对 4 节点、3 边、1 缺页，原点及负坐标正确，点击《资料卡》只发一次真实 ID。测换图、缩放窗口、自环、空图及缺坐标或非有限值回退。保留 setGraph 及现有测试。交一张真实运行截图。 运行 sprint3/check.ps1 -Role B 或等效构建和测试。报告改动路径、命令、实际输入输出、未测项及需本人复测的步骤，别替我填写人工验收结论。

### B · S3-05　编辑器插入和点击附件

> 我负责 Qt 6 知识库 P3 的 B。请先读 SPEC.md 第三轮约定与 include/p3/Sprint3.h，这次只做 S3-05。只改 src/ui/。按 SPEC 扩展 noteditorpanel.h/.cpp。点击导入按钮发一次 importAttachmentRequested。测试中模拟 A 传入资料卡中的相对路径，验证在光标处插入标准 Markdown，原正文保留、可撤销、预览待刷新。手动刷新后实际点击链接，QSignalSpy 应只收到一次 attachmentActivated，参数为原相对路径。另测双链、外部 URL、非法路径、切换笔记和同步刷新回调。避免持有会在回调中失效的引用。不要访问磁盘或启动外部程序。 运行 sprint3/check.ps1 -Role B 或等效构建和测试。报告改动路径、命令、实际输入输出、未测项及需本人复测的步骤，别替我填写人工验收结论。
