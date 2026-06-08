# Minesweeper

经典扫雷游戏，纯 Java 实现，带内置约束求解器。

## 特性

- 经典 Windows 风格扫雷界面
- 三种难度：初级 (9×9, 10雷)、中级 (16×16, 40雷)、高级 (16×30, 99雷)
- 左键翻开、右键标旗、Alt+点击翻开被标记格、双击已翻开数字格自动展开
- 中英文界面
- 内置约束求解器，支持自动求解和单步求解
- 求解器模式：贪心 / 非贪心，仅点击不标旗，不确定时猜雷/作弊/暂停

## 构建

```bash
mvn package
```

## 运行

```bash
./minesweeper.sh
```

或直接：

```bash
java -jar target/minesweeper-1.0.jar
```

## 求解器

打开 Robot 按钮旁的控制面板，可选择：

| 选项 | 说明 |
|------|------|
| Solve | 自动连续求解，直到游戏结束 |
| Step | 单步求解，每次推理一步 |
| Greedy | 遍历所有已揭示格，累积全部推理结果后批量执行 |
| No Flags | 只点击安全格，不标雷（纯点击模式） |
| When uncertain | 不确定时的行为：Guess（随机猜）、Cheat（避开雷）、Pause（暂停等待） |
| Always Run | 自动重复：游戏结束后自动重开 |

求解器基于约束满足：对每个已揭示数字格建立线性方程 `sum(相邻未揭示格) = 剩余雷数`，将方程组按连通分量分解后回溯枚举所有解，统一化得出确定性结论。

## 项目结构

```
Minesweeper/
├── pom.xml
├── minesweeper.sh
└── src/main/
    ├── java/minesweeper/
    │   ├── Minesweeper.java        # Swing GUI 主窗口
    │   ├── MinesweeperGame.java    # 游戏引擎 + 求解器
    │   ├── SolverDialog.java       # 求解器控制面板
    │   ├── BoardPane.java          # 雷区渲染
    │   ├── DigitPane.java          # 数码管显示
    │   └── ...
    └── resources/
        ├── images/                 # 经典风格图片
        └── minesweeper/            # 国际化字符串
```

## 许可

Copyright (c) 2012-2016 Cloudway Technology, Inc.
