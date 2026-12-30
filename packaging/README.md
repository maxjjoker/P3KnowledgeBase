# Windows 安装包的构建与核验

只编译 Qt 工程时可跳过本目录。此脚本对应 Windows x64 的 0.5.0 安装包，应用为 0.5.0。脚本从本机工具链复制 Qt、MinGW 组件及插件，读取本工程的图标、许可材料及 docs 中的六份文档。无需之前的安装包或开发者电脑上的目录。

请确保 P3Server.exe 与 P3KnowledgeBase.exe 在同一构建目录，安装包同时包含 Qt6Network.dll。先按根目录 README.md 完成 Release 构建。这里使用 Windows 64 位 CPython 3.12 自带的 msilib、Qt 6.8.3 MinGW 64 位与 MinGW 13.1。以下命令在工程根目录运行，工具路径按实际情况替换。

~~~powershell
$qt = 'D:\Qt\6.8.3\mingw_64'
$mingw = 'D:\Qt\Tools\mingw1310_64'
py -3.12 .\packaging\build_msi.py --exe .\build\P3KnowledgeBase.exe --qt $qt --mingw $mingw
~~~

四组测试脚本生成的主程序位于 build-s3-A，使用它时把 --exe 改为 .\build-s3-A\P3KnowledgeBase.exe。采用不含中文的短路径便于旧版打包工具读取文件。

生成文件为 dist\P3KnowledgeBase_0.5.0_Setup.msi，临时文件位于 dist\build-*。脚本只生成安装程序，不自动安装，不进行数字签名。该脚本沿用本次发布的产品标识，适用于复现本次提交。重复构建时 MSI 包标识及时间戳可能不同。

安装时可选目录，桌面和开始菜单的快捷方式都指向该目录中的 P3KnowledgeBase.exe，运行时自动启动同目录的 P3Server.exe。docs 下应有三份 Word 和三份 PDF。程序启动后用左下角“SQLite 自检”确认驱动、临时表和当前索引。当前账户已有笔记时，篇数取决于实际内容。卸载只管理安装文件，个人库单独保存。
