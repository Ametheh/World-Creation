# 更新日志 (Changelog)

本文档记录 **World Creation** 插件各版本的主要架构演进、新增特性、体验优化与问题修复。

---

## [v1.1.0] - 2026-12-04

本次更新完成了 **Phase 1 – Phase 4** 全阶段优化与功能升级，将插件重构为可安全打包的 **Runtime + Editor 双模块架构**，扩充至 **8 大一体化白盒建模工具**，补齐多层工作平面、建筑拓扑联动与 `StaticMesh` 烘焙管线，并修复了多处核心几何、撤销与编辑器交互问题。

### 架构与工程底座（Phase 1）
- **Runtime + Editor 双模块拆分**
  - 在 `WorldCreation.uplugin` 中拆分为 `WorldCreation`（`Type: Runtime`）与 `WorldCreationEditor`（`Type: Editor`）双模块。
  - 核心建筑构件 Actor 保留在原模块名 `WorldCreation` 中，消除编辑器头文件依赖，支持项目 **Development / Shipping** 正常 Cook 与打包，同时保持旧 `.umap` 关卡 100% 兼容。
- **统一几何构建器（`FWorldCreationMeshBuilder`）**
  - 统一墙体、楼板、楼梯、坡道、柱/掩体与护栏的网格生成，使用单面正确绕序法线与世界比例 Planar UV（默认 `100cm = 1 tile`），彻底消除正反重叠双面三角形引起的 Lumen 自阴影黑斑与 Z-fighting。
  - 优化碰撞体生成：墙体、楼板、坡道、掩体与护栏自动生成凸包简单碰撞；楼梯支持**平滑斜坡碰撞**与逐级台阶碰撞切换。
- **全面接入 UE 原生事务撤销系统**
  - 移除旧版自研 `UWorldCreationCommandHistory` 与布尔撤销属性。
  - 所有生成、参数修改、锚点/顶点拖拽、Gizmo 变换、开洞、拓扑联动与烘焙替换操作均接入 `FScopedTransaction` / `Modify()`，完整支持 `Ctrl+Z` / `Ctrl+Y` 与关卡脏标记。
- **一键烘焙 `StaticMesh` 资产（`FWorldCreationMeshBaker`）**
  - 基于 `FMeshDescription` 支持单选导出或合并全关卡白盒构件为带多材质槽、UV0 与凸包碰撞的 `UStaticMesh` 资产，支持一键原地替换为 `AStaticMeshActor`（可撤销）。

### 交互体验与多层工作流（Phase 2）
- **多层工作平面（WorkPlane）与楼层视图过滤**
  - 新增全局 `WorkPlaneZ` 与楼层管理（`B1 / 1F / 2F ...`、自定义层高 Story Height、工作平面锁定与参考网格），支持在空白关卡或空中直接绘制多层建筑。
  - 支持**单层隔离**与**隐藏上层（剖切视角）**，方便查看与编辑多层室内结构。
- **选择工具增强与快捷键体系**
  - `SelectTool` 新增楼板选中、楼板独立顶点拖拽、边中点加点与删除顶点功能。
  - 支持 `Shift + 左键` 多选构件并批量修改同类参数与材质。
  - 接入标准快捷键：`PageUp / PageDown` 切层、`Enter` 闭合/结束绘制、`Backspace` 回退/删点、`Delete` 删除构件/洞口、`Esc` 取消。
- **自定义 Slate 工具面板与 SVG 图标样式集（`FWorldCreationStyle`）**
  - 正式注册 `FSlateStyleSet` 加载 8 个工具栏 SVG 图标与模式图标。
  - 重构 `FWorldCreationEditorModeToolkit`，将常驻楼层控制栏、门窗预设与常用上下文操作迁移为原生 Slate 按钮，并按选中构件类型动态过滤 Details 面板属性。

### 建筑拓扑联动（Phase 3）
- **多边形楼板多洞口掏空**
  - `AWorldCreationFloorActor` 支持多洞口列表（`FFloorHole`），升级三角剖分算法（Eberly 桥接 + Ear Clipping），自动生成洞口内壁与逐三角凸包碰撞。
  - `FloorTool` 新增开洞模式；选中楼梯/坡道支持**一键在上方楼板自动挖出楼梯井洞口**。
- **闭合墙体一键生成地板 / 天花板（`FWorldCreationArchitectureSolver`）**
  - 基于平面半边最小环算法（Planar Half-Edge Minimal Cycle）自动识别同层或选中墙体围合的房间轮廓，一键批量生成地板或墙顶天花板（自动跳过已存在重复楼板）。
- **T 字 / 十字路口墙体吸附与自动打断**
  - 绘制墙体起终点落在已有墙体中段时，自动吸附到墙体中心线并打断原墙为两段，自动迁移原有门洞至对应子墙，避免多墙斜切畸变。

### 新增白盒建筑构件与开洞增强（Phase 4）
- **新增 柱 / 过梁 / 掩体 工具（`BlockTool` / `AWorldCreationBlockActor`）**
  - 支持方柱、圆柱（6–64 分段）、过梁/横梁与通用掩体块；柱体可自动贴合当前层高，过梁与掩体支持单击放置或两点拖拉跨距，内置半高掩体（110cm）、全高掩体（220cm）、台座、贴顶过梁预设，附带 `BlockTool.svg` 图标。
- **新增 护栏 工具（`RailingTool` / `AWorldCreationRailingActor`）**
  - 支持连续折线绘制水平或斜向参数化护栏（可调高度、扶手宽度、立柱间距、中/下横杆），自动生成防跌落斜向包络凸包碰撞，附带 `RailingTool.svg` 图标。
  - 支持选中楼梯/坡道**一键生成两侧斜向护栏**，以及选中楼板**一键沿无墙外边缘或洞口边缘生成护栏**。
- **拱形开洞与参数化门窗框**
  - 墙体开洞支持**矩形 / 圆拱 / 哥特尖拱**，支持一键生成参数化门框/窗框与凸出窗台板（含独立 `FrameMaterial` 材质槽），新增单开门、带框门、双开门、带框窗、圆拱门、尖拱门快捷预设。

### 问题修复
- **修复选中建筑触发 `Ensure condition failed: UseThis`（`TransformGizmoUtil.cpp:194`）**：在 `UWorldCreationEditorMode::Enter()` 中注册 `UCombinedTransformGizmoContextObject`（`UE::TransformGizmoUtil::RegisterTransformGizmoContextObject`），并在 `UWorldCreationSelectTool` 的 Gizmo 创建/销毁路径补齐空指针防护。
- 修复保存并重新打开关卡后墙体程序化网格消失的问题（补全 `OnConstruction` / `PostLoad` 自动重建）。
- 修复 Gizmo 拖拽墙体时因高度基准不一致导致的 Z 轴半高偏移问题。
- 修复删除墙体最后一个门洞后退化为默认 `100×100×100` Cube 的问题。
- 修复多层建筑墙角斜切（Auto Miter）跨层串扰问题（增加 Z 高度区间过滤）。
- 修复楼梯/坡道重建时动态材质实例泄漏以及 UV 硬编码 `0~1` 拉伸畸变问题。
- 修复 `EditorMode` 缓存材质裸指针缺少 `UPROPERTY()` 保护，以及切换工具时预览 Actor 残留的问题。

---

## [v1.0.0] - 2026-12-02

### 初始发布
- 发布面向 Unreal Engine 5.9 的关卡白盒建模插件，完成由 `WallBuilder` 到 `WorldCreation` 的插件模块、文件与符号重命名。
- 包含基础 6 大交互工具：选择（Select）、墙体（Wall）、楼板（Floor）、楼梯（Stair）、坡道（Ramp）与参考平面图（Reference）。
- 支持连续绘墙、自动墙角斜切、共享锚点吸附与墙体矩形开洞。
