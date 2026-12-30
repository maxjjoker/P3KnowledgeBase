# QVariant 类型转换

`QVariant` 是可变类型容器，Qt 6 不再隐式转换，需要显式调用 `T QVariant::value<T>()`。

## 常用写法

```cpp
QVariant v = 42;
int n = v.toInt();          // 数值类型有专门的 toXxx()
QString s = v.toString();   // 42 -> "42"
```

自定义类型要注册后才能塞进 QVariant：

```cpp
Q_DECLARE_METATYPE(MyRecord)
QVariant v = QVariant::fromValue(myRecord);
auto back = v.value<MyRecord>();
```

## 注意

`canConvert<T>()` 只判断能否转换，不保证成功；
`value<T>()` 转换失败时返回默认构造的 T，不会报错。
