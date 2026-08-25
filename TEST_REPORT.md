# NppAlign v0.1.1-rc5 测试报告

## 本轮目标

新增 `\s` 空白对齐后的统一输出填充方式，并确保新功能不会重新引入“重复执行后越对越乱”、界定符序号变化或非空白字符被修改的问题。

支持三种输出：

```text
空格
Tab
Tab + 空格
```

其中 `Tab` / `Tab + 空格` 使用当前编辑器 Tab Width；核心算法测试覆盖 1~8 的不同 Tab Width。

## 设计约束

- `\s` 的输入界定符仍严格为 `[ \t]+`。
- `输出填充`只改变 `\s` 对齐产生的列间空白，不改变字段内容。
- 显式“空格”模式仍然只输出 Space；即使 UI 上一次选择了 Tab，也不会向“空格”模式插入 Tab。
- `Tab` 模式把目标列调整到 Tab stop，保证只用 Tab 也可以让各行下一字段落在同一视觉列。
- `Tab + 空格` 模式先使用尽可能多的 Tab，再使用 Space 精确补齐。

## 精确测试

基础测试新增：

```text
输入：
A 1
LONG 2

Space 输出：
A     1
LONG  2

Tab 输出（TabWidth=4）：
A<TAB><TAB>1
LONG<TAB>2

Tab + Space 输出（TabWidth=4）：
A<TAB><SPACE><SPACE>1
LONG<SPACE><SPACE>2
```

还覆盖 `TabWidth=8`，验证目标列会调整到兼容的 8-column Tab stop。

PCIe module offset 用户样例同时用 `Tab` 与 `Tab + 空格` 输出，自动检查每一行十六进制 Value 的**显示列坐标完全一致**，不是仅比较字符串长度。

## 自动测试结果

GCC / CMake：

```text
NppAlignCoreTests        PASS
NppAlignRegressionTests  PASS
NppAlignPropertyTests    PASS (50,000 randomized cases)

100% tests passed
```

Clang + ASan + UBSan：

```text
-Wall -Wextra -Wpedantic -Wconversion -Wshadow
-fsanitize=address,undefined
```

结果：全部通过，编译日志无 warning/error。

额外压力测试：

```text
200,000 randomized cases
ASan + UBSan
PASS
```

随机测试现在会同时随机：

- `; = : | , => :: Tab Space \s`
- 起始界定符序号
- 对齐数量
- Tab Width 1~8
- 输出填充 Space / Tab / Tab+Space
- CRLF / LF / CR
- 不规则空格与 Tab 混排

## 强制性质

1. `Align(Align(x)) == Align(x)`：同一参数重复执行不继续改变结果。
2. `Shrink(Shrink(x)) == Shrink(x)`。
3. Align/Shrink 不改变任何非 Space/Tab 字节。
4. 原始 CRLF / LF / CR 序列不被改写。
5. 第 N 个界定符和限定数量在重复执行后保持稳定。
6. `\s` 的三种输出模式都保持视觉列一致。

## 仍需 Windows 实机确认

当前环境可以完整编译和压力测试核心算法，但不能加载真实 Notepad++ DLL。需要在 Windows + Notepad++ 中最终确认：

- 下拉框布局/DPI；
- `SCI_GETTABWIDTH` 读取到的实际 Tab Width 与当前文档设置一致；
- Tab/Tab+Space 在用户当前字体和 Notepad++ 显示设置下的视觉效果；
- Undo/Redo 实际手感。
