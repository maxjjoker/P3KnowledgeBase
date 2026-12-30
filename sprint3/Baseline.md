# S3-00 开工检查

从第二轮 ABCD 整合包建立。未改动 `src/` 下原实现、两份旧共享头或旧样例。新增 Sprint3.h、附件路径格式检查、接口测试、第三轮样例和协作文件。测试配置下新增 S3-00-Contracts。

本机使用 Windows、Qt 6.8.3、MinGW 13.1、Release、Ninja。执行 `.\sprint3\check.ps1 -Role All`。下列为本机 CTest 输出摘录，覆盖共享类型、路径格式及前两轮回归。

```text
1/2 Test #1: S3-00-Contracts ..................   Passed    0.06 sec
2/2 Test #2: S2-05-Snapshot ...................   Passed    0.24 sec
100% tests passed out of 2
1/2 Test #1: p3_b_editor_tests ................   Passed    0.10 sec
2/2 Test #2: p3_b_sprint2_tests ...............   Passed    0.37 sec
100% tests passed out of 2
1/2 Test #1: p3_core_test .....................   Passed    0.07 sec
2/2 Test #2: p3_core_s2_03_test ...............   Passed    0.06 sec
100% tests passed out of 2
1/3 Test #1: S1-04-FileNoteStore ..............   Passed    0.09 sec
2/3 Test #2: S1-04-Fixtures ...................   Passed    0.06 sec
3/3 Test #3: S2-04-SearchIndex ................   Passed    0.09 sec
100% tests passed out of 3
```

第三轮真实布局、附件读写和点击、跨机复现尚待对应任务交付。
