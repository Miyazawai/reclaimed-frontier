# 《重生荒野》（Reclaimed Frontier）UE 5.8 河谷 3A 垂直切片试玩与运行指南

> 本垂直切片面向 PC 平台 **Unreal Engine 5.8（DX12 SM6 / Lumen GI / Virtual Shadow Maps / Nanite / TSR）** 构建，完整串联“14 号休眠舱破舱苏醒 → 南岸生态求生与篝火/窝棚搭建 → 登顶西南山脊瞭望塔全图测绘（新手指引终结） → 搭跳板跨越坍塌公路桥 → 拾取旧世防水篷布并建立北岸工坊与农田”的完整闭环，同时保持 `ReclaimedFrontierCore` 纯 C++20 领域逻辑与 UE5 渲染解耦（ADR-0007）。

---

## 一、快速启动

1. **双击直接开玩（默认原生 2K 2560×1440，支持 1080P DPI 自适应）**：
   - 双击仓库根目录下的 [Play_ReclaimedFrontier.bat](Play_ReclaimedFrontier.bat)（优先拉起 **Shipping + IoStore 发布版客户端**，RTX 4060 Laptop 原生 2K 默认画质预设下实测均帧 **87.20 FPS** / 1080P **107.34 FPS**；也可传入 `-ResX=1920 -ResY=1080` 或在设置面板中实时切换分辨率与 4 档画质）。
   - 脚本会自动建立 ASCII 联接 `D:\ReclaimedFrontier` 并启动已烘焙全部 2K PBR 材质、Blender 定制自研建筑与动物模型、CC0 摄影测量原始森林模型及 `D3D12Core.dll` 运行时的独立客户端。
2. **源码 / 资产本地重生成（开发参考）**：
   - **纯 C++20 领域测试**：`scripts\build_core.cmd` -> CTest `1/1` `ReclaimedFrontierCoreTests`（`18/18` 用例通过）。
   - **Blender 自定义模型、手绘地图、声景音频与 UI 资源**：`blender.exe --background --python scripts\build_blender_assets.py` -> `python scripts\generate_handdrawn_map.py` -> `python scripts\generate_aaa_ui_assets.py` -> `python scripts\generate_audio_wavs.py` -> `UnrealEditor-Cmd.exe ... -run=pythonscript -script="D:\ReclaimedFrontier\scripts\import_custom_overhaul.py"`（`Content/Assets/` 保持 `.gitignore` 忽略）。
   - **UE5 编译、自动化验证与 IoStore 打包**：`scripts\build_ue5_editor.cmd` -> `scripts\build_ue5.cmd Shipping`（或 `Development`）-> `scripts\stage_ue5_demo.cmd Shipping`。
   - **原生 2K 性能基准门禁**：`ReclaimedFrontier-Win64-Shipping.exe -Benchmark2K -ResX=2560 -ResY=1440 -ForceRes -Windowed -nosound -unattended -vsync=0`（输出 JSON 至 `Saved/Benchmarks/benchmark_2k.json`）。

---

## 二、主菜单、设置与键位操作

- **实时 3D 主菜单**：支持 **开始新旅程（标准生存）**、**铁人模式（硬核单档）**、**继续庇护所存档**、**3 槽位独立存档切换 (`1 / 2 / 3`)**、**设置中心**（`性能 2K60 / 均衡 / 高 / 影视` 4 档画质、30/60/120 FPS 上限、1080P/原生 2K、FOV `75°–105°`、鼠标灵敏度、主/音效/环境音乐三路音量调节）。

| 按键 | 功能说明 |
| :--- | :--- |
| **W A S D / 鼠标** | 第一人称移动与视角转向（含挥斧/饮水/啃肉/缠绷带手部演播、视角滞后与四材质动态脚步声） |
| **左键 / 右键** | 持斧：4 斧物理砍树震颤+木屑倒伏 / 敲矿火花；持弓：**右键屏息拉弦 + 左键抛物线射箭（可回收箭矢）**；持矛：轻重击与右键格挡（格挡降至 `4.5` 伤并免除流血） |
| **Shift / Space / C** | 冲刺 / 跳跃 / 蹲伏潜行（可安静接近受惊逃窜的梅花鹿；涉水时产生水花环并减缓移速） |
| **E** | 智能情境交互：**沿瞭望塔 33 级垂直木梯连续上下攀爬**、恢复瞭望台 VHF 应急电台、检视 8 处羊皮纸旧世档案、剥皮采集猎物与追踪地面血迹、篝火烤肉架上架/取肉、往幽灵蓝图填喂原木、农田耕作、开合木门、饮水 |
| **Tab / Q (长按)** | **Tab** 打开毛玻璃可视化行囊与分类制作工坊；**长按 Q** 唤出 8 扇区武器/工具/补给/建造快捷轮盘 |
| **F / F3** | **F** 点亮或熄灭黄铜提灯（照亮林地并惊退夜袭灰狼）；**F3** 开关极简帧率调试栏 |
| **B / V / 滚轮 / G / X** | **B** 开启/切换 3D 建造预览（支持 `mod_*` 屋体自动磁吸）；**滚轮 / R** 以 `15°` 旋转朝向；**V** 切换“分步幽灵建造 / 速建”；**左键/G** 放置；**右键** 收起；**X** 100% 拆解 |
| **1 – 6** | 快捷栏：**1** 烤肉 / **2** 浆果 / **3** 洁净水 / **4** 草药绷带 / **5** 木夹板 / **6** 热姜肉汤 |
| **M / K / J** | **M** 开关 2K 手绘等高线河谷勘测图与云雾战争迷雾 / **K** 放置或移除路标 / **J** 打开求生手记与档案总览 |
| **R / F5 / F9 / F6 / F7 / Esc** | **R/F5** 庇护所内休整并存至当前槽位（室内触发低通避雨音效）；**F9** 读档恢复；**F6** 切换晴/雷暴/雾/寒潮；**F7** 快进 4 时辰；**Esc** 暂停菜单与设置中心 |

---

## 三、实机渲染验收画面（DX12 SM6 · 2560×1440 原生 2K）

完整 10 张图集预览与说明见 [docs/screenshots/README.md](screenshots/README.md)：

- **主菜单与苏醒营地**：[00_main_menu.png](screenshots/00_main_menu.png) · [01_dawn_cryovault.png](screenshots/01_dawn_cryovault.png)
- **流动溪水与瞭望塔全景**：[02_creek_flowing_water.png](screenshots/02_creek_flowing_water.png) · [03_watchtower_panorama.png](screenshots/03_watchtower_panorama.png)
- **暴雨跨桥、羊皮纸手图与北岸 4C 工坊**：[04_rainstorm_bridge_cross.png](screenshots/04_rainstorm_bridge_cross.png) · [05_map_and_journal_hud.png](screenshots/05_map_and_journal_hud.png) · [06_north_forge_farm.png](screenshots/06_north_forge_farm.png)
- **行囊工坊、狩猎烤肉与野外微地标**：[07_inventory_crafting_ui.png](screenshots/07_inventory_crafting_ui.png) · [08_wildlife_roast_action.png](screenshots/08_wildlife_roast_action.png) · [09_wilderness_pois.png](screenshots/09_wilderness_pois.png)
