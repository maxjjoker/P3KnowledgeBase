# 模型视图 Delegate

`QAbstractItemView` 通过 `QStyledItemDelegate` 负责绘制和编辑每个单元。

## 需要重写的方法

| 方法 | 作用 |
| --- | --- |
| `paint()` | 自绘单元格内容 |
| `sizeHint()` | 决定行高列宽 |
| `createEditor()` | 点进去时创建编辑控件 |
| `setEditorData()` | 把模型数据填进编辑器 |
| `setModelData()` | 把编辑器数据写回模型 |

## 提示

编辑器数据写回后记得调用 `commitData` 与 `closeEditor` 信号，
否则修改不会落到模型里，界面也不刷新。
