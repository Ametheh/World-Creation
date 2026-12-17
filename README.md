# World Creation

![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.9-0E1128?logo=unrealengine&logoColor=white)
![Platform](https://img.shields.io/badge/Platform-Win64%20%7C%20Mac%20%7C%20Linux-blue)
![License](https://img.shields.io/badge/License-MIT-green)

**World Creation**（双模块架构：`WorldCreation` Runtime + `WorldCreationEditor` Editor）是一款面向 **Unreal Engine 5.9** 的关卡白盒（Whitebox / Greybox）与建筑快速建模插件。插件基于 `InteractiveToolsFramework` 与轻量化 `ProceduralMeshComponent` 构建，在独立的 **World Creation** 编辑器模式中提供直观的点击/拖拽交互、多层楼层管理、建筑拓扑联动以及一键烘焙 `StaticMesh` 资产能力，帮助关卡设计师高效完成可游玩、可打包的白盒关卡搭建。

---

## 核心特性

### 1. 9 大一体化建模工具（含完整 SVG 工具栏图标）
- **选择与编辑（Select）**：支持单选、`Shift` 多选与**视口 2D 框选**（`Shift` 加选 / `Alt` 减选）、按类型快选本层构件（含屋顶）、`Ctrl+D` 复制与线性阵列、墙体内外朝向翻转与斜顶/山墙编辑、共享锚点联动拖拽、Transform Gizmo 变换、楼板独立顶点拖拽/边中点加点/删除顶点、交互式**门窗/拱门开洞与门扇/玻璃占位**、**Prefab 模板（`.json`）导入导出**、**一键白盒体检**以及**分组 StaticMesh / Nanite 烘焙**。
- **墙体绘制（Wall）**：支持**连续折线 / 矩形房间拉框（可选自动配地板）/ 三点参数化弧形墙**三种绘制模式，支持**内外双面独立材质**、**平顶/单坡斜顶/双坡山墙轮廓**、终点自动闭合、L 型自动墙角斜切（Auto Miter）、**T 字 / 十字路口墙段中点吸附与自动打断**（自动迁移原有门洞并防止多墙斜切畸变）、角度/长度吸附。
- **多边形楼板（Floor）**：逐点绘制任意多边形楼板，支持网格吸附、墙顶吸附、**多洞口掏空模式**（绘制楼梯井/天井洞口，自动生成洞口内壁与逐三角凸包碰撞）。
- **楼梯绘制（Stair）**：支持**直跑 / L 型转角 / U 型双跑 / 旋转楼梯**四种形态与**实心落地 / 悬挑折板**双结构样式，支持**一键匹配当前层高与推荐台阶数**、**超坡度/过陡踏步实时标红预警 HUD**，以及全形态平滑斜坡凸包碰撞。
- **坡道绘制（Ramp）**：两点交互绘制程序化坡道，支持一键匹配层高与超过 `44.7°` 坡度标红预警 HUD，可自定义起始/终止高度、宽度与材质。
- **柱 / 过梁 / 掩体（Block）**：支持方柱、圆柱（6–64 可调分段数）、过梁/横梁与掩体盒；方柱/圆柱可自动贴合当前层高，过梁与掩体支持单击放置或拖拉两点动态定义跨度与朝向；内置**半高掩体（110cm）/ 全高掩体（220cm）/ 台座 / 贴顶过梁**一键预设。
- **护栏绘制（Railing）**：支持连续折线绘制水平或斜向参数化护栏（可调护栏高度、扶手宽度、立柱间距、中/下横杆），自动生成斜向包络凸包碰撞防止角色坠落。
- **屋顶绘制（Roof）**：支持**单坡 / 双坡人字 / 四坡 / 平顶女儿墙**四种形态，支持矩形拉框与任意多边形绘制、挑檐与双材质槽、**闭合墙体一键生屋顶**以及**下方山墙/斜顶墙自动无缝贴合**。
- **参考平面图（Reference）**：在视口中导入并叠加平面参考图，支持**两点比例尺精准校准**、**Yaw 旋转（含 ±90° 快捷旋转）**、**按楼层绑定独立参考图（切层自动切换）**，以及缩放、不透明度、偏移与高度调节。

### 2. 建筑拓扑联动与自动化
- **闭合墙体一键生成地板 / 天花板 / 屋顶**：基于平面半边法（Planar Half-Edge Minimal Cycle）自动识别同层或选中墙体围合的多个房间轮廓（含弧形墙），一键批量生成地板、墙顶天花板或屋顶。
- **墙体与屋顶无缝山墙贴合（`FitWallsToRoof`）**：解析计算屋顶底面坡度与屋脊交点，自动将下方墙体切换为单坡斜顶或双坡山墙精确贴合屋顶底面，消除三角缝隙。
- **楼梯 / 坡道自动开多边形楼梯井洞口**：选中直跑、L 型、U 型、旋转楼梯或坡道，一键按真实 2D 形态轮廓（L 型 6 边形、U 型包围盒、旋转楼梯外接圆）在上方楼板精准挖出楼梯井洞口。
- **一键生成连续护栏**：
  - 选中任意形态楼梯或坡道：一键沿直跑两侧、L/U 型双跑+休息平台或旋转楼梯外缘批量生成多段衔接的 3D 连续护栏。
  - 选中楼板：一键沿楼板无墙外边缘或楼梯井洞口边缘生成护栏（自动跳过已有墙体/护栏覆盖的边）。
- **拱形开洞与参数化门窗框**：墙体开洞支持**矩形 / 圆拱 / 哥特尖拱**，并可一键开启参数化门框/窗框占位几何与门扇/玻璃占位（带独立材质槽），内置单开门、带框门、双开门、带框窗、圆拱门、尖拱门快捷预设。

### 3. 多层楼层工作平面、分组烘焙与脚本/AI 底座
- **多层 WorkPlane 管理与工程化整理**：常驻 Slate 控制栏支持快速切换活动楼层（`B1 / 1F / 2F ...`）、**整层一键复制到上/下层**、自定义层高（Story Height）、锁定工作平面高度、视口参考网格、**单层隔离**与**隐藏上层（剖切视角）**；支持 **World Outliner 自动按楼层/类型归档**、编辑器工具参数 `GConfig` 持久化，以及**纯代码白盒刻度材质包一键生成**（1m/50cm/10cm 网格分构件配色，100% 支持烘焙与 Shipping 打包）。
- **分组烘焙 `StaticMesh` 与 Nanite 支持**：基于 `FMeshDescription` 支持**合并单资产 / 按楼层 / 按构件类型 / 按楼层与类型**批量导出带多材质槽、Lightmap UV 与可选碰撞模式的 `UStaticMesh`，支持一键开启 **Nanite** 与原地替换原白盒（可 `Ctrl+Z` 撤回）。
- **统一 JSON 蓝图协议 & `UWorldCreationSubsystem`（Blueprint / Python / AI 就绪）**：内置 `schemaVersion: "1.3"` 统一 JSON 协议，支持在界面一键保存/导入 **Prefab 白盒模板（`.json`）** 和**一键白盒体检**，同时通过 `UEditorSubsystem` 暴露完整的建模、求解、烘焙与校验 `UFUNCTION`，可直接由 UE Python、Editor Utility Widget 或外部 AI 驱动生成完整可编辑多层白盒关卡。
- **Runtime + Editor 双模块安全打包**：核心 7 类构件位于 `WorldCreation`（Runtime）模块，编辑器工具隔离于 `WorldCreationEditor`（Editor）模块，确保项目 **Packaging（Development / Shipping）** 无编辑器依赖报错，同时保持旧 `.umap` 关卡 100% 兼容。

---

## 常用快捷键

| 快捷键 | 作用 |
| --- | --- |
| `PageUp` / `PageDown` | 向上 / 向下切换当前活动楼层并同步工作平面高度 |
| `Enter` | 闭合当前楼板/洞口多边形，或结束当前墙体/护栏连续绘制链 |
| `Backspace` | 回退绘制中的上一个顶点/墙段/护栏段；选择模式下删除选中的楼板顶点或门洞 |
| `Delete` | 删除当前选中的建筑构件（支持多选）或门洞 |
| `Esc` | 取消当前绘制状态，或取消全部选中 |
| `Shift + 左键点击` | 在选择工具中多选/反选建筑构件（支持同类批量改参）；空白处拖拽支持 2D 框选（`Alt` 减选） |
| `Ctrl+D` | 原地/微偏移复制当前选中的建筑构件（支持多选批量复制） |
| `Ctrl+Z` / `Ctrl+Y` | UE 原生撤回 / 重做（覆盖所有绘制、锚点/顶点拖拽、开洞、复制、整层复制、拓扑生成与烘焙替换） |
| `Ctrl + 滚轮` | 墙体工具 / 楼梯工具 / 选择工具：按 `10 cm` 步长快捷调整宽度（墙厚 / 楼梯宽度） |
| `Shift + 滚轮` | 墙体工具 / 楼梯工具 / 选择工具：按 `10 cm` 步长快捷调整高度（墙体高度 / 楼梯总高） |

---

## 环境要求

- **引擎版本**：Unreal Engine `5.9.0`（使用了 UE 5.7+ 迁移至 `Tools/` 子目录的 `EdModeInteractiveToolsContext.h`）
- **依赖插件**：`ProceduralMeshComponent`（引擎内置，插件配置已自动启用）
- **目标平台**：`Win64` / `Mac` / `Linux`（Runtime 支持游戏打包，Editor 支持编辑器运行）
- **C++ 编译环境**：需配置对应平台的 Unreal C++ 工具链（如 Windows 下 Visual Studio 2022 + C++ 游戏开发工作负载）

---

## 安装指南

### 作为项目插件安装（推荐）

1. 将本仓库克隆或下载到你的 UE 项目的 `Plugins/` 目录下，确保文件夹名为 `WorldCreation`：

   ```bash
   git clone https://github.com/Ametheh/World-Creation.git <YourProject>/Plugins/WorldCreation
   ```

2. 右键点击你的 `.uproject` 文件，选择 **Generate Visual Studio project files**（或使用 IDE 打开项目）。
3. 编译项目并启动 Unreal Editor。
4. 在菜单栏打开 **Edit → Plugins**，确认 **World Creation** 已启用（位于 `Editor` 分类下）。

---

## 快速上手

1. 在 Unreal Editor 主工具栏左上角的 **模式下拉菜单（Selection Mode）** 中切换到 **World Creation** 模式。
2. 在面板顶部设置当前楼层（`1F / 2F`）与层高（默认 `300 cm`），在左侧工具栏选择对应工具开始搭建：

| 工具 | 功能说明 | 主要参数 / 快捷操作 |
| --- | --- | --- |
| **选择（Select）** | 多选批改、共享锚点联动、楼板顶点编辑、门窗开洞与烘焙 | 多选批量修改、楼板顶点拖拽/加点/删点、矩形/圆拱/尖拱与门窗框预设、闭合墙体生成地板/天花板、楼梯自动挖洞/生成护栏、StaticMesh 烘焙 |
| **墙体（Wall）** | 点击连续绘制墙体 | 高度、厚度、材质、自动斜切、T/十字交叉自动打断、角度/长度/锚点吸附、一键闭合房间生成地板/天花板 |
| **楼板（Floor）** | 绘制多边形楼板或洞口 | 厚度、高度（Z）、材质、网格/墙顶吸附、**开洞模式切换**（挖楼梯井/天井） |
| **楼梯（Stair）** | 两点绘制程序化楼梯 | 宽度、总高度、台阶数、材质、平滑斜坡碰撞开关 |
| **坡道（Ramp）** | 两点绘制程序化坡道 | 宽度、起始高度、终止高度、材质 |
| **柱/掩体（Block）** | 放置结构柱、过梁与关卡掩体 | 方柱/圆柱/过梁/掩体切换、自动贴合层高、半高/全高掩体预设、拖拉跨距、+45°/+90° 旋转 |
| **护栏（Railing）** | 连续绘制水平或斜向护栏 | 护栏高度、扶手宽度、立柱间距、中/下横杆、连续链绘制与回退 |
| **参考图（Reference）** | 导入平面图作为视口描图叠加层 | 加载/清除图像、尺寸缩放（cm）、不透明度、X/Y 偏移、Z 高度 |

---

## 目录结构

```text
WorldCreation/
├── WorldCreation.uplugin                            # 插件清单（双模块配置与依赖）
├── Resources/                                       # 插件图标与 9 大工具栏 SVG 图标
│   ├── Icon128.png
│   └── Icons/
│       ├── SelectTool.svg
│       ├── WallTool.svg
│       ├── FloorTool.svg
│       ├── StairTool.svg
│       ├── RampTool.svg
│       ├── BlockTool.svg
│       ├── RailingTool.svg
│       ├── RoofTool.svg
│       └── ReferenceTool.svg
└── Source/
    ├── WorldCreation/                               # Runtime 模块（支持游戏打包，无 Editor 依赖）
    │   ├── WorldCreation.Build.cs
    │   ├── Public/
    │   │   ├── WorldCreationModule.h
    │   │   ├── WorldCreationMeshBuilder.h           # 统一几何构建器（法线/切线/Planar UV/多段写入）
    │   │   ├── WorldCreationWallActor.h             # 墙体、弧形墙、斜顶/山墙轮廓、内外双材质、拱形开洞与门扇/玻璃占位
    │   │   ├── WorldCreationFloorActor.h            # 多边形楼板与多洞口三角剖分（Eberly + Ear Clipping）
    │   │   ├── WorldCreationStairActor.h            # 全形态楼梯（直跑/L/U/旋转 + 实心/悬挑 + 平滑斜坡凸包）
    │   │   ├── WorldCreationRampActor.h             # 程序化坡道
    │   │   ├── WorldCreationBlockActor.h            # 方柱 / 圆柱 / 过梁 / 掩体块
    │   │   ├── WorldCreationRailingActor.h          # 水平 / 斜向参数化护栏
    │   │   └── WorldCreationRoofActor.h             # 程序化屋顶（单坡/双坡/四坡/平顶女儿墙与底面高度采样）
    │   └── Private/
    │       └── *.cpp
    └── WorldCreationEditor/                         # Editor 模块（编辑器模式、交互工具与烘焙/脚本管线）
        ├── WorldCreationEditor.Build.cs
        ├── Public/
        │   ├── WorldCreationEditorModule.h
        │   ├── WorldCreationStyle.h                 # SVG 样式集注册
        │   ├── WorldCreationEditorMode.h            # 编辑器模式、多层 WorkPlane、整层复制与 Outliner 归档
        │   ├── WorldCreationEditorModeCommands.h    # 工具命令与热键绑定
        │   ├── WorldCreationEditorModeToolkit.h     # 自定义 Slate 控制栏与上下文快捷面板
        │   ├── WorldCreationEditorSettings.h        # EditorPerProjectUserSettings 配置与分楼层参考图持久化
        │   ├── WorldCreationMaterialFactory.h       # 纯代码白盒刻度材质资产生成器（1m/50cm/10cm 网格）
        │   ├── WorldCreationMeshBaker.h             # FMeshDescription 分组 StaticMesh 烘焙与 Nanite 配置器
        │   ├── WorldCreationArchitectureSolver.h    # 闭合房间识别、T/十字打断、生屋顶/山墙贴合、多边形挖洞与护栏生成
        │   ├── WorldCreationBlueprintSchema.h       # 统一 v1.3 JSON 蓝图与白盒体检诊断数据结构
        │   ├── WorldCreationSubsystem.h             # UEditorSubsystem（Blueprint/Python/AI 脚本建模、Prefab 与体检 API）
        │   └── WorldCreationFloorPlanActor.h        # 参考平面图叠加 Actor（支持 Yaw 旋转与两点校准）
        └── Private/
            ├── *.cpp
            └── Tools/
                ├── WorldCreationSelectTool.{h,cpp}
                ├── WorldCreationWallTool.{h,cpp}
                ├── WorldCreationFloorTool.{h,cpp}
                ├── WorldCreationStairTool.{h,cpp}
                ├── WorldCreationRampTool.{h,cpp}
                ├── WorldCreationBlockTool.{h,cpp}
                ├── WorldCreationRailingTool.{h,cpp}
                ├── WorldCreationRoofTool.{h,cpp}
                └── WorldCreationReferenceTool.{h,cpp}
```

---

## 维护与未来规划

- **更新日志**：各版本详细变更记录请查看 [CHANGELOG.md](CHANGELOG.md)。
- **持续更新与维护**：本项目将持续更新与维护，不断完善现有建模工具、修复问题并迭代新功能。
- **AI 赋能白盒关卡制作**：后续将重点研究如何结合 AI 调用与驱动本插件，探索更加规范化、自动化的白盒关卡（Whitebox）制作工作流。

如果你在使用过程中遇到 Bug、兼容性问题或有功能建议，欢迎前往 [Issues](https://github.com/Ametheh/World-Creation/issues) 反馈交流。

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源。
