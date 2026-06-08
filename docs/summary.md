# Minesweeper 项目总结

## 项目概述

经典扫雷游戏的纯 Java 实现，内置基于约束满足的自动求解器。从 **Wolfram Language + JLink** 架构完整迁移为独立 Java 程序，零外部依赖。

## 技术栈

| 层级 | 技术 |
|------|------|
| 语言 | Java 8+ |
| GUI | Swing |
| 构建 | Maven |
| 依赖 | 无 |

## 项目结构

```
Minesweeper/
├── pom.xml
├── minesweeper.sh
├── README.md
├── .gitignore
├── docs/
│   └── summary.md
└── src/main/
    ├── java/minesweeper/
    │   ├── MinesweeperGame.java    # 游戏引擎 + 约束求解器
    │   ├── Minesweeper.java        # Swing 主窗口
    │   ├── SolverDialog.java       # 求解器控制面板
    │   ├── BoardPane.java          # 雷区网格渲染
    │   ├── DigitPane.java          # LED 数码管显示
    │   ├── Board.java              # 游戏引擎接口
    │   ├── BoardData.java          # 渲染数据接口
    │   ├── BoardListener.java      # 观察者接口
    │   ├── Cell.java               # 坐标数据类
    │   └── LocalStrings.java       # 国际化
    └── resources/
        ├── images/                 # 经典风格图片 (30+)
        └── minesweeper/            # 国际化字符串 (中/英)
```

## 核心模块说明

### MinesweeperGame.java (~860 行)

纯 Java 游戏引擎，实现 `Board` 和 `BoardData` 接口，包含：

- **游戏逻辑**：首击安全区布雷、Cascade 展开、右键标旗、双击 Chord
- **批量通知**：递归深度计数器，仅在批量操作结束后通知 GUI
- **随机点击**：cheat 模式跳过雷，优先选择 50/50 相邻格
- **约束求解器**：完整移植自 WL `AbstractSolver`

### 求解器原理

1. **约束系统构建**
   - 遍历已揭示数字格，找出所有与种子变量相邻的 "involved" 格
   - 为每个 involved 格建立方程：`sum(全部相邻未知格) = 剩余雷数`

2. **分量分解**
   - 按变量共享关系将方程组分解为独立连通分量
   - 每个分量独立求解，避免组合爆炸

3. **回溯枚举**
   - 对每个分量（上限 24 变量，2^24 ≈ 16M 可接受）枚举所有赋值
   - 剪枝过滤不满足方程约束的赋值

4. **统一化**
   - 在所有有效解中取值一致的变量即为确定结论
   - 始终为 0 → 安全格，始终为 1 → 雷

5. **执行策略**
   - **贪心模式**：遍历所有格，累积全部推理结果后批量执行
   - **非贪心模式**：遇首个可解格即执行（Step 模式用）

6. **全局约束**
   - 剩余雷数 < 5 时，追加 `sum(所有变量) = remainingMines` 方程

### 求解器控制

| 选项 | 说明 |
|------|------|
| Solve | 持续自动求解，不暂停 |
| Step | 执行一次推理后暂停，供用户观察 |
| Greedy | 累积全部推理结果后批量执行 |
| No Flags | 只点击安全格，不标雷 |
| When uncertain | Guess（随机猜）、Cheat（避开雷）、Pause（暂停） |
| Always Run | 游戏结束后自动重开 |

## 运行方式

```bash
# 构建
mvn package

# 启动
./minesweeper.sh
# 或
java -jar target/minesweeper-1.0.jar
```

## 变更记录

| 提交 | 说明 |
|------|------|
| `0e10bc1` | 初始提交：纯 Java 引擎 + 约束求解器，移除 Mathematica/JLink 依赖 |
| `1ad49e5` | 修复成功判定：`remaining()` 统计安全格而非全部未翻开格 |
| `63edf8c` | 修复求解器：方程为所有相邻未知格的完整和 |
| `2062132` | 修复 Step 模式：收集模式通知界面刷新 |
| `977c19d` | 修复 Step 模式：改为 apply 模式直接执行求解结果 |
