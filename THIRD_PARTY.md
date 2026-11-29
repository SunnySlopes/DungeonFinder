# 第三方来源与许可

本仓库自有代码采用 [GPL-3.0-only](LICENSE)。

## Cubiomes（子模块）

| 项 | 值 |
|---|---|
| 路径 | `third_party/cubiomes` |
| 上游 | https://github.com/xpple/cubiomes（与 All-In-One Finder `tools/cubiomes` 同源） |
| 钉死提交 | `aee74239609f3b371747e4573808c04a72518979` |
| 许可 | MIT（见子模块 `LICENSE`） |

## Cubiomes overlay（本仓库抄入）

| 项 | 值 |
|---|---|
| 路径 | `third_party/cubiomes-overlay` |
| 来源 | geode-native `third_party/cubiomes` 快照（维护分支补丁：CubiomesModules、Java263、26.3 float Perlin/气候表等） |
| 对齐 | geode `cubiomes-lock.json` 提交 `ea575d85536eba8e89a4e2a0528a60d2094221c8` |
| 许可 | 主体 MIT；`extensions/java263_noise.hpp` 为 **GPL-3.0-only** |

构建时将子模块与 overlay 合并（overlay 覆盖同名文件）后再编译 Biomes + Java263。

## geode 地形栈（vendor）

| 项 | 值 |
|---|---|
| 路径 | `vendor/geode_terrain` |
| 来源 | [geode-native](https://github.com/SunnySlopes/geode-native) 抽出的 Terrain / carver / structures / geode / overwrites / structure_layout |
| 许可 | GPL-3.0-only（见 `vendor/geode_terrain/LICENSE`） |

## 游戏行为参照

Minecraft Java Edition（Mojang / Microsoft）为地牢生成行为参照。本仓库不分发游戏 JAR 或官方资源。
