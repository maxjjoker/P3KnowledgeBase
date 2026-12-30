# P3 知识库系统 0.5.0 · 独立后台版

## 先运行

用 Qt Creator 打开这一层的 CMakeLists.txt，选择 Qt 6.8.3 MinGW 64 位桌面套件。需要 Widgets、Network、Sql、QSQLITE，自动化测试还需 Qt Test。选择 P3KnowledgeBase 目标，构建时会同时生成 P3Server。两个程序应位于同一目录。

将 tests/fixtures/sprint3/library 复制到新的可写目录，例如 D:\P3Demo。前端运行参数填写 --library "D:\P3Demo" --show-sql。左侧点击“后台在线”可对照两个进程号。默认参数启动时使用同一 Windows 用户的个人库。演示前请保留原始四篇样例。

## 如何证明是两个程序

日常使用只启动 P3KnowledgeBase.exe。前端通过 QProcess 启动 P3Server.exe，两进程使用 Qt 本地套接字交换 UTF-8 JSON。Windows 上使用本机命名管道，无需访问互联网。后台提供文件读写、重命名、回收站、附件、SQLite 检索和关系图构建，前端负责编辑、预览和图形布局。没有使用网络 HTTP 服务。

要让后台在窗口退出后继续运行，打开两个终端，进入同一构建输出目录。在第一个终端执行以下命令。

~~~powershell
.\P3Server.exe --library "D:\P3Demo"
~~~

复制输出首行完整的 p3- 连接名。在第二个终端执行下列命令，粘贴连接名。

~~~powershell
$id = Read-Host "Connection name"
.\P3KnowledgeBase.exe --server $id
~~~

关闭前端，后台仍在运行。再次执行第二条命令，后台 PID 应保持不变。结束时先退出前端，再在第一个终端按 Ctrl+C。手动重启服务端后，用新的连接名启动客户端。一个服务同时处理一个客户端。

## 源码入口与分工

| 模块 | 文件 | 职责 |
| --- | --- | --- |
| A | src/app/main.cpp、src/server/Client.cpp、src/server/Server.cpp | 生命周期、握手、请求调度、窗口集成 |
| B | src/ui、src/app/BackendPanel.cpp | 编辑、结果展示、后台状态、请求记录 |
| C | src/core | 后台提取双链、改写引用并建图，前端做力导向布局 |
| D | src/storage | Markdown 存储、写锁、回收站、附件、SQLite 与驱动自检 |
| 共享 | include/p3、src/server/Protocol.h | 接口、请求和响应格式 |

[构建指南](README.md) · [服务通信说明](src/server/README.md) · [复测记录](验收记录.txt) · [构建安装包](packaging/README.md)。docs 目录附使用说明书、答辩稿和速查表。sprint3 下保留早期开发材料，历史版本的接线和用例数量以当时为准。
