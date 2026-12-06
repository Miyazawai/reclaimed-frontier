# 《重生荒野》（Reclaimed Frontier）UE 5.8 河谷 3A 垂直切片试玩与运行指南

> 本垂直切片面向 PC 平台 **Unreal Engine 5.8（DX12 SM6 / Lumen GI / Virtual Shadow Maps / Nanite / TSR）** 构建，完整串联“14 号休眠舱破舱苏醒 → 南岸生态求生与篝火/窝棚搭建 → 登顶西南山脊瞭望塔全图测绘（新手指引终结） → 搭跳板跨越坍塌公路桥 → 拾取旧世防水篷布并建立北岸工坊与农田”的完整闭环，同时保持 `ReclaimedFrontierCore` 纯 C++20 领域逻辑与 UE5 渲染解耦（ADR-0007）。

---

## 一、快速启动

1. **双击直接开玩（默认原生 2K 2560×1440，支持 1080P DPI 自适应）**：
   - 双击仓库根目录下的 [Play_ReclaimedFrontier.bat](Play_ReclaimedFrontier.bat)（也可传入 `-ResX=1920 -ResY=1080`，或在设置面板中实时切换分辨率）。
   - 脚本会自动建立 ASCII 联接 `D:\ReclaimedFrontier` 并启动已烘焙全部 2K PBR 材质、Blender 定制自研建筑与动物模型、CC0 摄影测量原始森林模型及 `D3D12Core.dll` 运行时的独立客户端。
2. **源码 / 资产本地重生成（开发参考）**：
   - **纯 C++20 领域测试**：`scripts\build_core.cmd` -> CTest `1/1` `ReclaimedFrontierCoreTests` 通过。
   - **Blender 自定义模型、手绘地图与 UI 资源**：`blender.exe --background --python scripts\build_blender_assets.py`（15 个无工业油桶的生态定制 `.glb`）-> `python scripts\generate_handdrawn_map.py`（`2048×2048` 等高线手绘卷）-> `python scripts\generate_aaa_ui_assets.py` -> `UnrealEditor-Cmd.exe ... -run=pythonscript -script="D:\ReclaimedFrontier\scripts\import_custom_overhaul.py"`（`Content/Assets/` 保持 `.gitignore` 忽略）。
   - UE5 源码、编辑器与烘焙：`scripts\build_ue5_editor.cmd` -> `scripts\build_ue5.cmd` -> `scripts\stage_ue5_demo.cmd`。

---

## 二、主菜单、设置与键位操作

- **实时 3D 主菜单**：支持 **开始新旅程（标准生存）**、**铁人模式（硬核单档）**、**继续庇护所存档**、**画质与帧率设置**（低 / 中 / 高 / 影视；30 / 60 / 120 FPS；1080P / 原生 2K 分辨率切换）。

| 按键 | 功能说明 |
| :--- | :--- |
| **W A S D / 鼠标** | 第一人称移动与视角转向（手持写实手斧 / 铁锤 / 提灯，带视角转向滞后摆动、呼吸微动、平滑蹲伏过渡与挥砍冲击） |
| **Shift / Space / C** | 冲刺 / 跳跃 / 蹲伏潜行（可安静接近梅花鹿而不惊走） |
| **E** | 智能情境交互（采集节点、读取 8 处众生相档案、**沿瞭望塔垂直木梯上下攀爬与登顶测绘**、搭桥跳板、拾取防水篷布、农田耕作、开合木门、狩猎、饮水） |
| **F** | 点亮 / 熄灭手持黄铜提灯（实时动态暖光照明并惊退周围 25m 灰狼） |
| **F3** | 开关极简调试信息（默认隐藏 FPS / 帧耗时 / 坐标与内部 ID，按 `F3` 切换诊断栏） |
| **B / 左键 / G / 右键 / X** | **B** 开启或切换 3D 绿/红半透明建造预览 / **左键或 G** 网格吸附放置 / **右键** 收起建造预览 / **X** 100% 无损拆解 |
| **H** | 循环随身/工坊快捷制作（草绳 → 钻木火具 → 火把 → 石斧 → 烤肉 → 绷带 → 夹板 → 背包 → 弓箭等） |
| **1 – 6** | 快捷栏：**1** 烤肉 / **2** 浆果 / **3** 洁净水 / **4** 草药绷带 / **5** 木夹板 / **6** 热姜肉汤 |
| **M / K / J** | **M** 开关 2K 手绘等高线河谷勘测图与平滑云雾迷雾 / **K** 放置或移除自定义路标 / **J** 打开求生手记与众生相档案 |
| **R / F5 / F9** | **R / F5** 庇护所内休整并保存检查点 (`latest.json`) / **F9** 读取存档恢复 |
| **F6 / F7 / Esc** | **F6** 切换晴朗/暴雨/大雾/寒潮（实时触发湿地高光与雨丝）/ **F7** 快进 4 时辰 / **Esc** 休整暂停与画质/分辨率设置 |

---

## 三、实机渲染验收画面（DX12 SM6 · 2560×1440 原生 2K）

完整图集预览与说明见 [docs/screenshots/README.md](screenshots/README.md)：

- **主菜单与苏醒营地**：[00_main_menu.png](screenshots/00_main_menu.png) · [01_dawn_cryovault.png](screenshots/01_dawn_cryovault.png)
- **流动溪水与瞭望塔全景**：[02_creek_flowing_water.png](screenshots/02_creek_flowing_water.png) · [03_watchtower_panorama.png](screenshots/03_watchtower_panorama.png)
- **暴雨跨桥、羊皮纸手图与北岸 4C 工坊**：[04_rainstorm_bridge_cross.png](screenshots/04_rainstorm_bridge_cross.png) · [05_map_and_journal_hud.png](screenshots/05_map_and_journal_hud.png) · [06_north_forge_farm.png](screenshots/06_north_forge_farm.png)
