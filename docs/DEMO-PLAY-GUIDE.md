# 《重生荒野》（Reclaimed Frontier）UE 5.8 河谷 3A 垂直切片试玩与运行指南

> 本垂直切片面向 PC 平台 **Unreal Engine 5.8（DX12 SM6 / Lumen GI / Virtual Shadow Maps / Nanite / TSR）** 构建，完整串联“14 号休眠舱破舱苏醒 → 南岸生态求生与篝火/窝棚搭建 → 登顶西南山脊瞭望塔全图测绘（新手指引终结） → 搭跳板跨越坍塌公路桥 → 拾取旧世防水篷布并建立北岸工坊与农田”的完整闭环，同时保持 `ReclaimedFrontierCore` 纯 C++20 领域逻辑与 UE5 渲染解耦（ADR-0007）。

---

## 一、快速启动

1. **双击直接开玩（1920×1080 独立免编辑器版）**：
   - 双击仓库根目录下的 [Play_ReclaimedFrontier.bat](file:///d:/program/%E8%8D%92%E9%87%8E/Play_ReclaimedFrontier.bat)。
   - 脚本会自动建立 ASCII 联接 `D:\ReclaimedFrontier` 并启动已烘焙全部 2K PBR 材质、CC0 摄影测量模型、WAV 音频及 `D3D12Core.dll` 运行时的独立客户端。
2. **源码 / 资产本地重生成（开发参考）**：
   - 纯 C++20 领域测试：`scripts\build_core.cmd` -> `build\core\ReclaimedFrontierTests.exe`（`17/17` 通过）。
   - CC0 摄影测量资源下载与导入：`python scripts\fetch_cc0_assets.py` -> `python scripts\fetch_3a_assets.py` -> `UnrealEditor-Cmd.exe ... -run=pythonscript -script="D:\ReclaimedFrontier\scripts\import_3a_overhaul.py"` -> `scripts\fix_3a_materials.py`（因单文件 `fir_tree_01_a_LOD0.uasset` 超 100 MB，`Content/Assets/` 不随 Git 提交）。
   - UE5 源码、编辑器与烘焙：`scripts\build_ue5.cmd` -> `scripts\build_ue5_editor.cmd` -> `scripts\stage_ue5_demo.cmd`。

---

## 二、主菜单、设置与键位操作

- **实时 3D 主菜单**：支持 **开始新旅程（标准生存）**、**铁人模式（硬核单档）**、**继续庇护所存档**、**画质与帧率设置**（低 / 中 / 高 / 影视；30 / 60 / 120 FPS 上限）。

| 按键 | 功能说明 |
| :--- | :--- |
| **W A S D / 鼠标** | 第一人称移动与视角转向（手持写实手斧 / 建造铁锤，带行走晃动与挥动动画） |
| **Shift / Space / C** | 冲刺 / 跳跃 / 蹲伏潜行（可安静接近梅花鹿而不惊走） |
| **E** | 智能情境交互（采集节点、读取 8 处众生相档案、登塔测绘、搭桥跳板、拾取防水篷布、农田耕作、开合木门、狩猎、饮水） |
| **F** | 点亮 / 熄灭手持黄铜提灯（实时动态暖光照明并惊退周围 25m 灰狼） |
| **F3** | 开关极简调试信息（默认隐藏 FPS / 帧耗时 / 坐标与内部 ID，按 `F3` 切换诊断栏） |
| **B / 左键 / G / 右键 / X** | **B** 开启或切换 3D 绿/红半透明建造预览 / **左键或 G** 网格吸附放置 / **右键** 收起建造预览 / **X** 100% 无损拆解 |
| **H** | 循环随身/工坊快捷制作（草绳 → 钻木火具 → 火把 → 石斧 → 烤肉 → 绷带 → 夹板 → 背包 → 弓箭等） |
| **1 – 6** | 快捷栏：**1** 烤肉 / **2** 浆果 / **3** 洁净水 / **4** 草药绷带 / **5** 木夹板 / **6** 热姜肉汤 |
| **M / K / J** | **M** 开关 20×20 彩色河谷测绘地形图 / **K** 放置或移除自定义路标 / **J** 打开求生手记与众生相档案 |
| **R / F5 / F9** | **R / F5** 庇护所内休整并保存检查点 (`latest.json`) / **F9** 读取存档恢复 |
| **F6 / F7 / Esc** | **F6** 切换晴朗/暴雨/大雾/寒潮（实时触发湿地高光与雨丝）/ **F7** 快进 4 时辰 / **Esc** 休整暂停与画质设置 |

---

## 三、实机渲染验收画面（RTX 4060 · DX12 SM6 · 1920×1080）

- **主菜单与苏醒营地**：[00_main_menu.png](file:///d:/program/%E8%8D%92%E9%87%8E/docs/screenshots/00_main_menu.png) · [01_dawn_cryovault.png](file:///d:/program/%E8%8D%92%E9%87%8E/docs/screenshots/01_dawn_cryovault.png)
- **流动溪水与瞭望塔晨雾**：[02_creek_flowing_water.png](file:///d:/program/%E8%8D%92%E9%87%8E/docs/screenshots/02_creek_flowing_water.png) · [03_watchtower_panorama.png](file:///d:/program/%E8%8D%92%E9%87%8E/docs/screenshots/03_watchtower_panorama.png)
- **暴雨跨桥、20×20 测绘与北岸 4C 工坊**：[04_rainstorm_bridge_cross.png](file:///d:/program/%E8%8D%92%E9%87%8E/docs/screenshots/04_rainstorm_bridge_cross.png) · [05_map_and_journal_hud.png](file:///d:/program/%E8%8D%92%E9%87%8E/docs/screenshots/05_map_and_journal_hud.png) · [06_north_forge_farm.png](file:///d:/program/%E8%8D%92%E9%87%8E/docs/screenshots/06_north_forge_farm.png)
