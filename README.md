# World Creation

![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.9-0E1128?logo=unrealengine&logoColor=white)
![Platform](https://img.shields.io/badge/Platform-Win64%20%7C%20Mac%20%7C%20Linux-blue)
![License](https://img.shields.io/badge/License-MIT-green)

**World Creation**（模块名：`WorldCreation`）是一款面向 **Unreal Engine 5.9** 的关卡白盒与建筑快速建模编辑器插件。插件基于 `InteractiveToolsFramework` 与 `ProceduralMeshComponent` 构建，在编辑器模式（Editor Mode）中提供直观的点击/拖拽交互，帮助关卡设计师高效搭建墙体、开洞、多边形楼板、楼梯、坡道以及导入平面参考图进行描图搭建。

---

## 核心特性

- **6 大一体化建模工具**：集成于独立的 **World Creation** 编辑器模式中，覆盖白盒关卡搭建的常用建筑构件：
  - **选择与编辑（Select）**：选中墙体/楼梯/坡道并实时调整参数、拖拽共享锚点联动修改相连构件、Transform Gizmo 变换、以及交互式墙体**门窗开洞**模式。
  - **墙体绘制（Wall）**：点击连续绘制墙体，支持终点自动闭合、自动墙角斜切衔接（Auto Miter）、角度吸附、长度吸附与锚点捕捉。
  - **多边形楼板（Floor）**：通过逐点定义边界顶点生成任意多边形楼板，支持网格吸附与**自动吸附到墙顶锚点**。
  - **楼梯绘制（Stair）**：两点交互绘制程序化楼梯，可自定义宽度、总高度、台阶数与材质，自动生成碰撞体。
  - **坡道绘制（Ramp）**：两点交互绘制程序化坡道，支持自定义起始/终止高度、宽度与材质，自动生成碰撞体。
  - **参考平面图（Reference）**：在视口中导入并叠加平面参考图，支持缩放、不透明度、X/Y 偏移与 Z 高度调节，便于按图描边搭建。
- **程序化网格与动态开洞**：无洞墙体使用轻量 `StaticMesh`，开洞后自动切换为 `ProceduralMeshComponent` 实时重建几何体。
- **内置命令历史系统**：独立的 `UWorldCreationCommandHistory` 支持生成、移动锚点、删除与修改等操作的撤回（Undo）与重做（Redo）。
- **工具参数持久化**：在同一次编辑会话中切换工具时自动保留上一次使用的尺寸、吸附与材质设置。

---

## 环境要求

- **引擎版本**：Unreal Engine `5.9.0`（使用了 UE 5.7+ 迁移至 `Tools/` 子目录的 `EdModeInteractiveToolsContext.h`）
- **依赖插件**：`ProceduralMeshComponent`（引擎内置，插件配置已自动启用）
- **目标平台**：`Win64` / `Mac` / `Linux`（Editor 模块）
- **C++ 编译环境**：需配置对应平台的 Unreal C++ 工具链（如 Windows 下 Visual Studio 2022 + C++ 游戏开发工作负载）

---

## 安装指南

### 方式一：作为项目插件安装（推荐）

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
2. 在左侧工具栏选择对应工具开始搭建：

| 工具 | 功能说明 | 主要参数 / 能力 |
| --- | --- | --- |
| **选择（Select）** | 选中并编辑已有构件、拖拽锚点、墙体开洞 | 墙体/楼梯/坡道参数编辑、Transform Gizmo、门洞模式（宽度/高度/离地高度）、删除构件/门洞、撤回/重做 |
| **墙体（Wall）** | 点击放置起止点连续绘制墙体 | 高度、厚度、材质、闭合阈值、角度吸附、长度吸附、自动墙角斜切（Auto Miter） |
| **楼板（Floor）** | 逐点绘制多边形楼板 | 楼板厚度、高度（Z）、材质、网格吸附、吸附到墙顶、一键闭合/完成绘制 |
| **楼梯（Stair）** | 两点绘制程序化楼梯 | 楼梯宽度、总高度、台阶数、材质、角度/长度/锚点吸附 |
| **坡道（Ramp）** | 两点绘制程序化坡道 | 坡道宽度、起始高度、终止高度、材质、角度/长度/锚点吸附 |
| **参考图（Reference）** | 导入平面图作为视口描图叠加层 | 加载/清除图像、尺寸缩放（cm）、不透明度、X/Y 偏移、Z 高度 |

---

## 目录结构

```text
WorldCreation/
├── WorldCreation.uplugin                   # 插件清单与依赖配置
├── Resources/                              # 插件图标与工具栏 SVG 图标
│   ├── Icon128.png
│   └── Icons/
│       ├── SelectTool.svg
│       ├── WallTool.svg
│       ├── FloorTool.svg
│       ├── StairTool.svg
│       ├── RampTool.svg
│       └── ReferenceTool.svg
└── Source/
    └── WorldCreation/
        ├── WorldCreation.Build.cs          # UBT 模块构建规则
        ├── Public/                         # 公共头文件（EditorMode、Actors、CommandHistory）
        │   ├── WorldCreationModule.h
        │   ├── WorldCreationEditorMode.h
        │   ├── WorldCreationEditorModeCommands.h
        │   ├── WorldCreationEditorModeToolkit.h
        │   ├── WorldCreationCommandHistory.h
        │   ├── WorldCreationWallActor.h
        │   ├── WorldCreationFloorActor.h
        │   ├── WorldCreationStairActor.h
        │   ├── WorldCreationRampActor.h
        │   └── WorldCreationFloorPlanActor.h
        └── Private/                        # 模块与交互工具实现
            ├── *.cpp
            └── Tools/
                ├── WorldCreationSelectTool.{h,cpp}
                ├── WorldCreationWallTool.{h,cpp}
                ├── WorldCreationFloorTool.{h,cpp}
                ├── WorldCreationStairTool.{h,cpp}
                ├── WorldCreationRampTool.{h,cpp}
                └── WorldCreationReferenceTool.{h,cpp}
```

---

## 维护与未来规划

- **持续更新与维护**：本项目将持续更新与维护，不断完善现有建模工具、修复问题并迭代新功能。
- **AI 赋能白盒关卡制作**：后续将重点研究如何结合 AI 调用与驱动本插件，探索更加规范化、自动化的白盒关卡（Whitebox）制作工作流。

如果你在使用过程中遇到 Bug、兼容性问题或有功能建议，欢迎前往 [Issues](https://github.com/Ametheh/World-Creation/issues) 反馈交流。

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源。
