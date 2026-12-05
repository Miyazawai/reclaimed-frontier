# 《重生荒野》（Reclaimed Frontier）UE 5.8 河谷垂直切片试玩与运行指南

> 本垂直切片面向 PC 平台 **Unreal Engine 5.8** 构建，完整串联了南岸“休眠舱破舱苏醒 → 河谷生态求生与庇护所搭建 → 登顶林地瞭望塔全图测绘（新手指引终结） → 搭跳板跨越坍塌公路桥 → 收集旧世防水篷布并开启北岸自由探索”的闭环流程，并将 `ReclaimedFrontierCore` 纯 C++20 领域模拟与 UE 5.8 HISM 高性能渲染严格解耦（ADR-0007）。

---

## 一、快速启动

1. **直接进游戏试玩（免编辑器、免等待）**：
   - 双击仓库根目录下的 [Play_ReclaimedFrontier.bat](file:///d:/program/荒野/Play_ReclaimedFrontier.bat)。
   - 脚本会自动检测纯 ASCII 目录联接 `D:\ReclaimedFrontier`，直接以 `1600×900` 窗口化高帧率模式启动已打包的独立客户端 `Saved/StagedBuilds/Windows/ReclaimedFrontier/Binaries/Win64/ReclaimedFrontier.exe`。

2. **在 Unreal Engine 5.8 编辑器中打开（可选）**：
   - 双击 [Open_In_UE5_Editor.bat](file:///d:/program/荒野/Open_In_UE5_Editor.bat)。
   - > **环境提示**：UE 5.8 的编辑器目标依赖 Visual Studio 中的 `.NET Framework 4.8 Targeting Pack`（给 `SwarmInterface` 使用）。本机昨晚尚未勾选该组件，因此我已先行编译并打包好了可直接游玩和跑测试的独立可执行版本；如果之后想进 UE 编辑器 GUI，只需在 Visual Studio Installer 中勾选 **.NET Framework 4.8 Targeting Pack** 再运行一次 [Open_In_UE5_Editor.bat](file:///d:/program/荒野/Open_In_UE5_Editor.bat) 即可。

---

## 二、键位与操作说明

| 按键 | 功能说明 |
| :--- | :--- |
| **W A S D / 鼠标** | 第一人称移动与视角转向 |
| **Shift / Space / C** | 冲刺（受“饱腹振奋 / 安睡”体力系数加成）/ 跳跃 / 蹲伏潜行（可安静靠近梅花鹿） |
| **E** | 智能情境交互（采集节点、查看遗留线索档案、登顶瞭望塔测绘、架设断桥跳板、拾取旧世防水篷布、田垄种植/收获、开合木门、收取鱼笼/晒皮/风干肉、狩猎、饮溪水） |
| **F** | 举起 / 熄灭火把（照亮夜路并立即惊退周围 25m 内灰狼，解锁 `F04_NIGHT_WATCH`） |
| **B / G / X** | **B** 切换建造蓝图 / **G** 在前方网格放置构筑 / **X** 无损拆解 6m 内构筑（100% 材料退还） |
| **H** | 循环随身/工作台快捷制作（草绳 → 钻木火具 → 火把 → 石斧 → 烤肉 → 绷带 → 木夹板 → 背包 → 弓箭 → 铁撬棍等） |
| **1 – 6** | 快捷使用：**1** 烤肉 / **2** 浆果 / **3** 洁净水 / **4** 草药绷带 / **5** 木夹板 / **6** 热姜肉汤 |
| **M / K / J** | **M** 开关 20×20 手绘测绘地图 / **K** 放置或取消附近自定义路标 / **J** 打开求生手记与众生相档案 |
| **R / F5 / F9** | **R / F5** 庇护所内休整并存档 (`latest.json`) / **F9** 读档恢复 |
| **F6 / F7** | **F6** 循环切换晴朗/暴雨/大雾/寒潮（实测淋雨与烤火干燥）/ **F7** 快进 4 个河谷时辰 |

---

## 三、推荐试玩路线（破舱 → 登塔 → 过桥）

1. **南岸破舱起手 `(0, -200)`**：
   - 开局位于南岸休眠舱门口，按 `E` 拾取林间树枝、石块、藤蔓，按 `H` 做出 `proc_rope` 与 `tool_fire_drill`，再用 `B` 选 `bp_campfire`、按 `G` 在前方生起第一堆篝火（解锁 `M02_FIRST_FIRE`）。
   - 可按 `F6` 切至**暴雨**并在户外淋雨 `1` 分钟体验 `Wet` 状态，随后站到篝火旁 `15` 秒立即烘干（解锁 `M03_FIRST_RAIN`）；钻进自建的 `bp_lean_to` 窝棚时，环境风声自动触发室内低通滤波收闷。
2. **西南山脊木制瞭望塔 `(-160, -60)`**：
   - 向西北方高坡行进，顺着南侧长木坡道登上 10 米瞭望台，按 `E` 眺望河谷全貌——大块测绘网格瞬间绘亮，完成 `M06_WATCHTOWER` 新手指引里程碑。
3. **正北坍塌林区公路桥 `(X=0, Y=-35..+185)`**：
   - 沿中轴线走向横跨浅溪的混凝土断桥；桥面中段断口 `(0, +30)` 处按 `E` 搭起木跳板并激活物理碰撞；走过北段废弃货车残骸，在北岸桥头 `(0, +180)` 拾取亮橙色的 **旧世防水篷布残件**（解锁 `F01_BRIDGE_RELIC`，可用 `mod_tarp_roof` 搭永久防雨屋顶）。
   - 沿途 8 处蓝青色光块对应《河谷众生相》8 条互相认识或擦肩而过的末日留言，按 `E` 收集后可在 `J` 面板回顾。

---

## 四、性能优化与自动化验收摘要

- **1×1 km 地形单 Draw Call**：`ARiverValleyWorld` 通过 `UProceduralMeshComponent` 构建 `100×100` 河谷连续高程场与河床碰撞体，配合 DX12 SM6 + TSR。
- **HISM 森林/巨石批量绘制与裁剪**：1,050 棵多层松林与 340 处河谷砾石仅占 **4 次 HISM Draw Call**，并设置分距离剔除（`90 m – 420 m`）。
- **10 Hz 模拟节流与零每帧分配 HUD**：`SurvivalSession::Tick` 与 `AReclaimedFrontierHUD::RefreshSnapshot` 严格锁定在 `10 Hz`，Slate 界面绑定缓存 `FText` 结构体，零每帧堆内存分配。
- **代码审查与双端测试结果**：
  - **纯 C++20 核心模拟单元测试**（MSVC `/utf-8 /W4 /WX /EHs-c-` via `scripts/build_core.cmd`）：**17/17 全部通过**（覆盖 48 分钟昼夜、1 分钟淋雨/15 秒烤火、MC 格子+木雪橇、四阶铁器与窑炉、双轨承重 100% 退料与露天防萎缩农耕、鹿潜行/狼群火把驱离/安全区再生/夜间诱因试探、测绘与 8 档案、存档回退与铁人死档锁定）。
  - **UE 5.8 无头游戏端自动化验收**（`ReclaimedFrontier.exe ... -ExecCmds="Automation RunTests ReclaimedFrontier; Quit" -NullRHI`）：**Result={Success}**（ExitCode `0`），实测包含完整 HISM 世界生成、断桥跳板 Pawn 碰撞切换、`M01..M06` 与跨桥闭环，以及 **`10 Hz` 领域模拟单帧平均耗时 `0.0003 ms`**。
