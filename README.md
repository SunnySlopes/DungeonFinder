# dungeon-finder

独立刷怪笼搜索器：按种子、版本与水平范围，**精确确认**会生成的笼子，输出方块坐标与种类。

- **地牢（Monster Room）**：`skeleton` / `zombie` / `spider`
- **废弃矿井**：`cave_spider`（毒蜘蛛笼；需版本 ≥ **1.18.2**）

支持 `--source dungeon|mineshaft|all`（默认 `all`）、单点列表与多联挂机点（两种笼子可混算）。

许可证：**GPL-3.0-only**（见 [LICENSE](LICENSE)）。第三方说明见 [THIRD_PARTY.md](THIRD_PARTY.md）。

---

## 构建

需要 CMake、Ninja、C++20（Windows 推荐 MinGW UCRT64）。

```powershell
git submodule update --init --recursive
.\build.ps1
```

生成 `build\dungeon-finder.exe`。

### JNI（可选）

```powershell
# 需设置 JAVA_HOME
.\build-jni.bat
```

生成 `build\dungeonjni.dll` 与 `build\java\com\sunnyslopes\dungeonfinder\*.class`。

```java
package com.example;

import com.sunnyslopes.dungeonfinder.Dungeon;
import com.sunnyslopes.dungeonfinder.DungeonBridge;
import com.sunnyslopes.dungeonfinder.Cluster;

System.loadLibrary("dungeonjni");

Dungeon[] hits = DungeonBridge.search(
    "12345", "1.21.1", -256, 256, -256, 256, 8, "zombie", "all");

Cluster[] clusters = DungeonBridge.searchMulti(
    "12345", "1.21.1", -512, 512, -512, 512, 8, "all", 2);
```

运行时将含 `dungeonjni` 的目录加入 `java.library.path`（或 `PATH`）。

---

## CLI 用法

```text
dungeon-finder --seed <n> --version <ver>
  [--mode single|multi] [--links N]
  [--min-x N --max-x N --min-z N --max-z N | --radius N]
  [--threads N] [--tile-size N]
  [--output DIR] [--format json|csv]
  [--mob skeleton,zombie,spider,cave_spider|all]
  [--layer normal,deep|all]
  [--source dungeon,mineshaft|all]

dungeon-finder --help
```

Windows 示例（在项目根目录）：

```powershell
.\build\dungeon-finder.exe --seed 12345 --version 1.21.1 --radius 256
```

### 参数一览

| 参数 | 默认 | 说明 |
|------|------|------|
| `--seed` | `0` | 世界种子（十进制字符串）。**建议始终显式传入** |
| `--version` | `1.21.1` | 生成配置版本（支持 1.18～1.21.11 与已发布 26.1～26.3）。**建议始终显式传入** |
| `--mode` | `single` | `single`：列出笼子；`multi`：多联挂机点 |
| `--links` | `2` | 仅 `multi`：球内至少几个笼子（最小 2） |
| `--radius` | （无） | 以原点为中心的正方形半边长：`[-R,R]×[-R,R]`。与 AABB 二选一 |
| `--min-x` `--max-x` `--min-z` `--max-z` | 各 `±512` | 水平 AABB。未指定 `--radius` 且未改 AABB 时用此默认 |
| `--threads` | `0` | 工作线程数；`0` = 自动取硬件并发 |
| `--tile-size` | `2048` | 水平分块边长（格）。大范围扫描时限制峰值内存；`0` = 整图一次（可能 OOM） |
| `--output` | `results` | 结果目录（自动创建） |
| `--format` | `json` | `json` 或 `csv` |
| `--mob` | `all` | 种类：`skeleton` / `zombie` / `spider` / `cave_spider`，逗号组合，或 `all` |
| `--layer` | `all` | 仅地牢：`normal` / `deep` / 组合 / `all`。**`multi` 忽略**；矿井毒蜘蛛笼无 layer |
| `--source` | `all` | `dungeon`（地牢）/ `mineshaft`（矿井毒蜘蛛笼）/ 组合 / `all` |
| `-h` `--help` | — | 打印用法 |

### 退出码

| 码 | 含义 |
|----|------|
| `0` | 成功 |
| `1` | 运行失败（版本非法、写文件失败等） |
| `2` | 用法错误（未知参数、非法 `--mob` / `--mode` 等） |

---

## 模式说明

### single（默认）

在范围内搜索**通过原版可行性检查**的地牢笼子，以及（默认开启的）废弃矿井洞穴蜘蛛笼，输出刷怪笼**方块坐标**、种类与来源。

结果文件：

- `results/dungeons.json` 或 `results/dungeons.csv`

CSV 列：`x,y,z,mob,layer,source,xr,zr`  
JSON：`spawners[]` 含 `source`（`dungeon` / `mineshaft`）

```powershell
.\build\dungeon-finder.exe --seed 12345 --version 1.21.1 --radius 256 `
  --mob skeleton,spider --layer deep --format csv --output results

# 仅矿井毒蜘蛛笼
.\build\dungeon-finder.exe --seed 0 --version 1.21.1 --radius 512 `
  --source mineshaft --mob cave_spider
```

### multi（多联 / 挂机）

在范围内找挂机点：该点 **16 格欧氏球形半径**内，至少有 `--links` 个已确认笼子。

- 可用 `--mob` / `--source` 限制种类与来源；**地牢笼与矿井毒蜘蛛笼可混算**  
- **不区分** normal / deep（`--layer` 无效）  
- 排序：**联数从多到少**；同联数按 **距原点距离**升序  

结果文件：`results/clusters.json` / `.csv`（`spawners` 为 `x:y:z:mob:source;...`）

```powershell
.\build\dungeon-finder.exe --seed 12345 --version 1.21.1 --radius 512 `
  --mode multi --links 2 --mob zombie --format json
```

### 矿井精度说明

矿井毒蜘蛛笼走与 AIO loots 相同的走廊 `postProcess` 回放（`MS_FLAG_SPIDER` + `isInterior`）。回放按固定 `ChunkPos.pack` 顺序，**不重放**邻块 decoration（地牢 / 熔岩湖 / 紫水晶等）对方块的预先写入；与某次进游戏的世界在极端重叠区可能差笼。

---

## 范围与分块

- **`--radius R`**：搜索水平范围 `x,z ∈ [-R, R]`（覆盖 `--min/max-*`）。  
- **AABB**：直接指定 `--min-x` 等四者。  
- **`--tile-size`**：默认 2048。单点模式按块扫描并去重；多联模式每块带 **16 格晕**，仅保留 AFK 落在核心块内的结果，避免跨块重复与大矩阵爆内存。

大图示例：

```powershell
.\build\dungeon-finder.exe --seed 0 --version 1.21.4 `
  --min-x -10000 --max-x 10000 --min-z -10000 --max-z 10000 `
  --mode multi --links 2 --tile-size 2048 --threads 8
```

---

## 常用示例

```powershell
# 帮助
.\build\dungeon-finder.exe --help

# 小范围列出全部笼子
.\build\dungeon-finder.exe --seed 12345 --version 1.21.1 --radius 128

# 只要僵尸笼
.\build\dungeon-finder.exe --seed 12345 --version 1.21.1 --radius 256 --mob zombie

# 二联挂机（任意种类）
.\build\dungeon-finder.exe --seed 12345 --version 1.21.1 --radius 512 --mode multi --links 2

# 三联 + 仅骷髅/蜘蛛 + CSV
.\build\dungeon-finder.exe --seed 12345 --version 1.21.1 --radius 1024 `
  --mode multi --links 3 --mob skeleton,spider --format csv
```

---

## 依赖结构

- `third_party/cubiomes`：xpple/cubiomes **git 子模块**
- `third_party/cubiomes-overlay`：从 geode 抄入的 CubiomesModules / Java263 / 26.3 等额外文件
- `vendor/geode_terrain`：从 geode-native 抽出的地形判定栈
- `vendor/mineshaft_gen` + `src/mineshaft/`：废弃矿井 piece 图与精确蜘蛛笼回放（源自 geode / loots）
