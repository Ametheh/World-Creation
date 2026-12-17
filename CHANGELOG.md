# 更新日志 (Changelog)

本文档记录 **World Creation** 插件各版本的主要架构演进、新增特性、体验优化与问题修复。

---

## [Unreleased]

### 墙体 / 楼梯快捷尺寸调整
- **修饰键 + 滚轮步进调宽调高**：在墙体工具、楼梯工具及选择工具中，`Ctrl + 滚轮` 按 `10 cm` 步长调整宽度（墙体厚度 / 楼梯宽度），`Shift + 滚轮` 按 `10 cm` 步长调整高度（墙体高度 / 楼梯总高），属性面板与视口预览即时同步；选择工具支持对多选墙体/楼梯批量步进并纳入 `Ctrl+Z` 事务。
- 工具面板补充对应快捷键提示文案。

### 交互性能与碰撞 / 网格重建优化
- **碰撞重建批量化**：所有程序化构件改用 `SetCollisionConvexMeshes` 一次性提交凸包（仅一次 `UpdateCollision`），移除逐凸包 `AddCollisionConvexMesh` 循环与 section 级 trimesh 碰撞生成，单次 `RebuildMesh` 的物理重建次数由 10+ 次降至 1 次。
- **拖拽期间延后碰撞重建**：楼板顶点、门洞、共享锚点与 Transform Gizmo 拖拽期间仅更新渲染网格、延后碰撞计算，释放 / 结束编辑时统一完整重建并恢复碰撞。
- **锚点去重与空间哈希**：`RefreshAnchors` 改用 `TSet` 去重并维护 2D 网格索引（`AnchorGrid`），悬停 / 点击锚点不再线性遍历全部锚点；拖拽期间与无关属性修改不再重复全场景刷新锚点。
- **墙体斜切批量更新**：新增 `UpdateWallsAndNeighborsBatch`，一次收集场景墙体快照；邻墙斜切角未变化时跳过 `Modify` / `RebuildMesh`。整层复制、JSON 导入、墙体自动打断 / 分割与批量属性修改统一走批量更新，消除嵌套 O(N²) 全场景扫描。
- **Spawn / 预览批量重建**：新增 `FWorldCreationRebuildSuppressor` 抑制批量创建期间的中间重建，新增 `SetFloorGeometry` / `SetRoofGeometry` 合并参数与顶点写入；JSON 导入、克隆、整层复制、拓扑生成、工具绘制与实时预览均只重建一次网格。
- **Section 覆盖写入**：section 数量不变时直接覆盖更新，减少 `ClearAllMeshSections` / `ClearMeshSection` 触发的额外物理重建。
- 已通过 UE 5.9 Win64 `WorldCreation`（Runtime）与 `WorldCreationEditor`（Editor）模块编译验证。

---

## [v1.3.0] - 2026-12-06

本次更新聚焦 **新建筑构件补全（屋顶 + 全形态楼梯）与工程管线 / AI 数据底座升级**，并已通过 UE 5.9 `UnrealEditor` / `UnrealGame Development` / `UnrealGame Shipping` 全目标实机编译验证，100% 保持旧 `.umap` 关卡向后兼容与 `CanContainContent: false` 仓库洁净度。

### 屋顶系统与墙体山墙无缝联动（1.3-A）
- **全新程序化屋顶构件（`AWorldCreationRoofActor`）与屋顶绘制工具（`RoofTool` + `RoofTool.svg`）**
  - 支持 **单坡（`Shed`）/ 双坡人字顶（`Gable`）/ 四坡顶（`Hip`）/ 平顶女儿墙（`FlatParapet`）** 四种屋顶形态。
  - 支持坡度角或固定脊高、屋脊偏移、朝向角（含 `±90°` 旋转）、挑檐宽度、屋面厚度、女儿墙高/厚，以及屋面与檐口/底板双材质槽和凸包碰撞。
  - 支持**矩形拉框**与**任意多边形点选**两种绘制模式，自动吸附墙顶端点与实时预览屋脊线。
- **墙体斜顶 / 双坡山墙支持与无缝贴合求解器**
  - `FWallParameters` 新增 `EWallTopProfile`（`Flat` / `Sloped` / `GablePeak`）及 `EndHeight`、`PeakOffsetRatio`、`PeakHeight`（默认 `Flat`，旧关卡零影响）。
  - `FWorldCreationArchitectureSolver` 新增 `GenerateRoofsFromClosedWalls`（闭合墙体一键生屋顶）与 `FitWallsToRoof`（解析求交计算屋顶底面高度与屋脊跨点，一键将下方墙体自动贴合屋顶坡面，彻底消除山墙三角缝）。

### 全形态进阶楼梯系统（1.3-B）
- **四形态楼梯 + 双结构底板样式（`AWorldCreationStairActor` / `StairTool`）**
  - 新增 `EWorldCreationStairShape`：**直跑（`Straight`）/ L 型转角带平台（`LShape`）/ U 型双跑折返（`UShape`）/ 旋转楼梯（`Spiral`）**。
  - 新增 `EWorldCreationStairStyle`：**实心落地（`Solid`）/ 悬挑折板（`OpenSlab`，厚度可调）**。
  - 升级全形态平滑斜坡/螺旋斜坡凸包碰撞与休息平台盒体碰撞，角色上下楼无台阶卡顿。
- **拓扑联动同步升级（`FWorldCreationArchitectureSolver`）**
  - `CutStairwellHoleForActor` 升级为按楼梯真实 2D 形态轮廓（L 型 6 边形、U 型包围矩形、旋转楼梯 16 边形外接圆）精准挖楼梯井洞口。
  - `GenerateRailingsForStairOrRamp` 升级为沿 L/U 型双跑+平台或旋转楼梯外缘自动批量生成多段首尾衔接的 3D 连续护栏。

### 分组烘焙管线与统一 JSON / EditorSubsystem 底座（1.3-C）
- **分组烘焙与 Nanite / 碰撞模式支持（`FWorldCreationMeshBaker`）**
  - `FWorldCreationBakeOptions` 新增 `EWorldCreationBakeGrouping`（`SingleMerged` / `ByFloor` / `ByActorType` / `ByFloorAndType`）、`bEnableNanite` 开关与 `EWorldCreationBakeCollisionMode`（简单凸包 / 复杂网格精确碰撞 / 无碰撞），全面涵盖屋顶在内的全部 7 类建筑构件。
- **统一 JSON 蓝图协议（`WorldCreationBlueprintSchema`）与 `UWorldCreationSubsystem`（`UEditorSubsystem`）**
  - 定义版本化 JSON 协议（`schemaVersion: "1.3"`），完整覆盖全部 7 类 Runtime Actor 参数与材质软路径。
  - `SelectTool` Slate 面板新增 **Prefab 模板库**（「保存为模板 (.json)」、「导入白盒模板 (.json)」）与 **一键白盒关卡体检**（自动检测超坡度楼梯/坡道、门洞越界、悬空起步楼梯与退化几何体并输出结构化 JSON 诊断报告）。
  - 所有原子化创建、拓扑求解、分组烘焙、JSON 导入导出与体检接口均通过 `UFUNCTION(BlueprintCallable)` 暴露，天然支持 UE **Python API**、Editor Utility Widget 与后续 AI/MCP 自动白盒生成管线。

---

## [v1.2.0] - 2026-12-06

本次更新聚焦 **高频白盒建模效率与现有工具深度打磨**，补齐墙体三绘制模式（含参数化弧形墙）、内外双面材质、门窗占位、视口框选、复制/阵列与整层复制、World Outliner 自动归档、配置持久化、参考图两点校准与纯代码白盒刻度材质生成器，并通过 UE 5.9 `UnrealEditor` / `UnrealGame Development` / `UnrealGame Shipping` 全目标实机编译验证。

### 墙体与门窗系统升级（1.2-A & 1.2-B）
- **墙体内外双面独立材质与朝向翻转**
  - `FWallParameters` 新增 `OuterMaterial`（`+Y` 外墙面）、`InnerMaterial`（`-Y` 内墙面）与 `LeafMaterial`（门扇/玻璃），未指定时自动回退原有 `WallMaterial`，保持旧 `.umap` 关卡 100% 兼容。
  - `AWorldCreationWallActor` 新增 `FlipWallFacing()` 及 `SelectTool` 一键「翻转墙面朝向」按钮。
- **参数化弧形墙与弧面开洞 / 闭环地板联动**
  - `AWorldCreationWallActor` 支持单个参数化弧形墙（`bIsCurved`、`CurveArcOffset` 矢高、`ArcSegments` 4–64 分段），支持沿弧长矩形开洞、门窗框与逐段凸包碰撞。
  - `FWorldCreationArchitectureSolver::DetectClosedWallLoops` 升级为调用 `SampleCenterlinePoints()`，包含弧形墙的闭合房间同样支持一键生成贴合弧边的地板与天花板。
- **墙体工具三绘制模式（`WallTool`）**
  - 支持在常驻面板或属性栏一键切换 **连续折线 / 矩形房间（两点拉框一键生四面闭合墙并可选自动配地板）/ 三点弧形墙**，附带实时面积、半径与弧长 HUD。
- **门扇 / 玻璃窗白盒占位（`FWallOpening`）**
  - 新增 `EWallOpeningFillType`（`None` / `DoorLeaf` / `GlassPane`），门扇支持自定义开启角度（`0°–135°`）、开门方向翻转与门把手占位，玻璃窗支持拱顶扇形玻璃与宽窗竖向中梃，默认关闭碰撞方便 PIE 跑图穿行。

### 选区、多层效率与工程化整理（1.2-B & 1.2-C）
- **视口 2D 框选、`Ctrl+D` 复制与线性阵列**
  - `SelectTool` 空白处拖拽支持 2D 屏幕框选（`Shift` 加选 / `Alt` 减选）；新增 `Ctrl+D` 复制选中构件、按数量与 `(dX, dY, dZ)` 步进偏移执行线性阵列复制，以及按类型（墙/楼板/楼梯/柱掩体/护栏）一键快选本层构件。
- **整层一键复制（`DuplicateActiveFloor`）**
  - 常驻楼层控制栏新增「整层→上层」与「整层→下层」按钮，完整克隆当前层全部 6 类构件并按层高偏移坐标、更新楼层号与墙角斜切（单事务可 `Ctrl+Z` 撤回）。
- **World Outliner 自动归档与编辑器配置持久化**
  - 所有工具新建或复制的构件自动按 `WorldCreation/<楼层>/<类型>` 归档，并提供一键「整理 Outliner」按钮。
  - 新增 `UWorldCreationEditorSettings`（`EditorPerProjectUserSettings`），自动持久化层高、吸附、材质软引用、门洞偏好与分楼层参考图绑定，重启编辑器无缝恢复。

### 参考图升级、坡度校验 HUD 与纯代码白盒刻度材质（1.2-D）
- **参考平面图工具全面升级（`ReferenceTool` / `FloorPlanActor`）**
  - 支持 **两点比例尺校准**（点选图上已知长度两点并按目标厘米数反算精确缩放）、**Yaw 旋转**（含 `±90°` 快捷按钮）以及 **按楼层绑定独立参考图**（`PageUp/PageDown` 切层自动切换）。
- **楼梯 / 坡道一键匹配层高与超坡度预警 HUD**
  - 新增「一键匹配当前层高」按钮（楼梯同步按 17cm 推荐踏步高自动计算台阶数）；绘制及选中阶段实时显示坡度角与单级踏步高×深，超过 UE 角色默认最大行走坡度（`44.7°`）或过陡踏步时自动标红预警。
- **纯代码白盒刻度材质生成器（`FWorldCreationMaterialFactory`）**
  - 保持插件 `CanContainContent: false` 零二进制仓库洁净度，一键在项目 `/Game/WorldCreation/Materials/` 自动生成真实持久化的 `1m / 50cm / 10cm` 刻度网格纹理、主材质、半透明玻璃材质与分构件色系材质实例，100% 兼容 `MeshBaker` 烘焙与 Shipping 打包。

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
