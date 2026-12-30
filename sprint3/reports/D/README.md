# D 模块自动验收 · S3-04 / S3-06

附件导入、解析和原存储回归已在 Windows 11、Qt 6.8.3、MinGW 13.1、Ninja、Release 环境执行。测试使用临时目录，素材来自随包样例。[CTest 摘录](CTest.txt) 记录四个测试目标的结果，[QtTest 输出](AttachmentTests.txt) 记录附件用例详情。

## 本机结果

| 检查 | 实测 |
| --- | --- |
| 重复导入 `input/图谱 样例.png` | 生成两条不同的相对链接，两个副本和源文件逐字节相同。移动整个库后用新目录仍能解析，旧目录返回 NotFound。 |
| 预置附件 | 解析到当前库的真实文件。移走后返回 NotFound。用普通文本替换 PNG 文件后返回 ReadFailed。 |
| 越界输入 | 绝对路径、父目录、反斜杠、外部 URL、查询串及伪造后缀均拒绝，错误值无可打开路径。 |
| 导入异常 | 缺失源文件、目录、非法类型、网络路径、Windows 数据流均拒绝。当 attachments 被普通文件占用时，返回 WriteFailed，原文件保持不变。 |
| 多块复制 | 混合大小写 PNG、JPG、JPEG、PDF 后缀统一转小写。使用超过 1 MiB 的文件头模拟样本检查分块与末尾余数，读回字节一致。 |
| Windows 目录联接 | 在临时库中将 attachments 指向库外。真实目标文件可由联接访问，服务拒绝读取和写入，目标文件列表与内容保持不变。 |
| 单文件符号链接 | 本机创建符号链接失败，测试记录错误码 40，跳过此项。需在可创建文件符号链接的环境复测。 |

D 的 4 个 CTest 目标均通过。附件 QtTest 含 6 个通过的业务用例及初始化、清理，0 失败、1 跳过。实现前的空方法运行同组测试时有 6 个业务用例失败。自动测试不调用系统应用，实际打开效果和另一台电脑复测由整组验收记录。

## 复测

在工程根目录运行以下命令。按本机安装位置调整 Qt 和编译器路径。

```powershell
$qt = 'D:\Qt\6.8.3\mingw_64'
$mingw = 'D:\Qt\Tools\mingw1310_64'
.\sprint3\check.ps1 -Role D -Qt $qt -MinGW $mingw
$env:Path = "$mingw\bin;$qt\bin;$env:Path"
& .\build-s3-D\AttachmentTests.exe -o build-s3-D/attachment-results.txt,txt
Get-Content .\build-s3-D\attachment-results.txt
```

## 实现与边界

- `src/storage/FileAttachmentStore.h` 与 `FileAttachmentStore.cpp` 实现共享接口，模块 CMake 注册库和独立测试 `tests/AttachmentTests.cpp`。
- 导入前和打开时检查扩展名及常见文件头。此步骤能拦截明显的伪装文件，不能替代完整性验证或格式解码。系统查看器由主窗口调起。
- 每次最多复制 256 KiB。实际读写长度和源文件大小不一致则报错，暂存文件随作用域清理。写入完成后使用独立 UUID 名，改名成功才返回相对路径。
- 解析时先按共享头限定相对路径格式，再核对实际目录、文件位置和可读性。源文件和附件目录均拒绝符号链接或目录联接。
- 使用附件后请显式保存笔记。舍弃草稿可能留有未引用的副本，本轮不自动删除。
