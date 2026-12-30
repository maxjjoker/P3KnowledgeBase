# 三轮交付记录

本仓库由项目组交付的工程快照整理。Git 时间是本次归档时间。原压缩包未包含完整的 Git 对象库，早期验收报告中提到的成员分支及短提交号仅用于追溯当时的交付。每一轮均可按标签独立检出。

| 阶段 | 本轮内容 | 快照来源 |
| --- | --- | --- |
| [第一轮](https://github.com/maxjjoker/P3KnowledgeBase/tree/sprint-1) | 整合 A 主窗口、B 编辑预览、C 双链解析和 D 文件存储，附接口约定、测试样例及集成验收资料。 | P3KnowledgeBase_Sprint1_ABCD.zip |
| [第二轮](https://github.com/maxjjoker/P3KnowledgeBase/tree/sprint-2) | 基于第一轮连接搜索结果、笔记导航与关联图，纳入第二轮测试及联调记录。 | P3KnowledgeBase_Sprint2_ABCD.zip |
| [第三轮](https://github.com/maxjjoker/P3KnowledgeBase/tree/sprint-3) | 从第三轮集成版延续到 0.5.0，包含力导向布局、附件、删除恢复、重命名、数据库自检、独立 P3Server、跨进程测试和 Windows 打包脚本。 | P3KnowledgeBase_0.5.0_ABCD_Source.zip |

第三轮保留原有迭代分工，后续的 0.4.x 笔记管理、SQLite 自检与安装向导，以及 0.5.0 独立后台均归入第三轮的最终交付。第三轮最初的 0.3.0 工程包单独列出校验值，便于与最终版区分。

## 对照两个阶段

~~~bash
git log --reverse --oneline --decorate
git diff --stat sprint-1 sprint-2
git diff --stat sprint-2 sprint-3
~~~

## 原始交付包 SHA-256

发布时保留源码、测试、演示样例和验收记录。文档中的学号和个人电脑路径做了脱敏，省略原始编译日志。下表校验值对应归档前的本地 ZIP。

| 文件 | SHA-256 |
| --- | --- |
| P3KnowledgeBase_Sprint1_ABCD.zip | e0b86f00039913ff4c3715b4d3bb7a360992aca5c3c75e953743575ae058d4a5 |
| P3KnowledgeBase_Sprint2_ABCD.zip | 8e583ce44cac4a099eaf1dcca659cb825aaae5013e1d9c55793b45f9210fd1df |
| P3KnowledgeBase_Sprint3_ABCD.zip | 7fc5bb7f314b358c368a3aaa51a34431a6233cdf5c93fd587c1c52faf3a2e4c2 |
| P3KnowledgeBase_0.5.0_ABCD_Source.zip | d1185dae804649b04ae772b64383ee0e04fa0cf531be4c6f47f8b5aeb9fbf313 |
