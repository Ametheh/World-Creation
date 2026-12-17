// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldCreationWallActor.generated.h"

class UProceduralMeshComponent;

/**
 * 墙体顶部轮廓类型（平顶 / 单坡斜顶 / 双坡山墙，供屋顶无缝贴合使用）
 */
UENUM(BlueprintType)
enum class EWallTopProfile : uint8
{
	Flat      UMETA(DisplayName = "平顶"),
	Sloped    UMETA(DisplayName = "单坡斜顶"),
	GablePeak UMETA(DisplayName = "双坡山墙")
};

/**
 * 墙体参数结构体
 */
USTRUCT(BlueprintType)
struct FWallParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "墙体高度", ClampMin = "1.0"))
	float Height = 300.0f;

	/** 顶部轮廓（平顶 / 单坡斜顶 / 双坡山墙） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体顶部", meta = (DisplayName = "墙顶轮廓"))
	EWallTopProfile TopProfile = EWallTopProfile::Flat;

	/** 终点侧墙体高度 (cm，仅单坡斜顶与双坡山墙生效，起点侧使用墙体高度 Height) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体顶部", meta = (DisplayName = "终点高度 (cm)", ClampMin = "1.0", EditCondition = "TopProfile != EWallTopProfile::Flat"))
	float EndHeight = 300.0f;

	/** 山墙顶点沿墙长度比例（0.05 ~ 0.95，仅双坡山墙生效） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体顶部", meta = (DisplayName = "山墙顶点位置比", ClampMin = "0.05", ClampMax = "0.95", EditCondition = "TopProfile == EWallTopProfile::GablePeak"))
	float PeakOffsetRatio = 0.5f;

	/** 山墙顶点高度 (cm，仅双坡山墙生效) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体顶部", meta = (DisplayName = "山墙顶点高度 (cm)", ClampMin = "1.0", EditCondition = "TopProfile == EWallTopProfile::GablePeak"))
	float PeakHeight = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "墙体厚度", ClampMin = "1.0"))
	float Thickness = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "起点"))
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "终点"))
	FVector EndPoint = FVector(100.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "墙体材质"))
	TObjectPtr<UMaterialInterface> WallMaterial = nullptr;

	/** 外墙面材质（+Y 侧，未指定时沿用墙体材质） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "外墙面材质 (+Y)"))
	TObjectPtr<UMaterialInterface> OuterMaterial = nullptr;

	/** 内墙面材质（-Y 侧，未指定时沿用墙体材质） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "内墙面材质 (-Y)"))
	TObjectPtr<UMaterialInterface> InnerMaterial = nullptr;

	/** 门窗框材质（未指定时自动沿用墙体材质） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "门窗框材质"))
	TObjectPtr<UMaterialInterface> FrameMaterial = nullptr;

	/** 门扇/玻璃窗占位材质（未指定时沿用门窗框或墙体材质） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "门扇/玻璃材质"))
	TObjectPtr<UMaterialInterface> LeafMaterial = nullptr;

	// === 弧形墙参数 ===
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "弧形墙", meta = (DisplayName = "启用弧形墙"))
	bool bIsCurved = false;

	/** 弧形中点垂向偏移/矢高 (cm)，正值向 +Y 拱出，负值向 -Y 凹入 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "弧形墙", meta = (DisplayName = "弧高偏移 (cm)", EditCondition = "bIsCurved"))
	float CurveArcOffset = 0.0f;

	/** 弧形墙分段数 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "弧形墙", meta = (DisplayName = "弧形分段数", EditCondition = "bIsCurved", ClampMin = "4", ClampMax = "64"))
	int32 ArcSegments = 16;

	// === 墙角斜切参数 ===
	// 起始端斜切角度（度），0=垂直，正值=向外斜切，负值=向内斜切
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙角斜切", meta = (DisplayName = "起始斜切角", ClampMin = "-60.0", ClampMax = "60.0"))
	float StartMiterAngle = 0.0f;

	// 末端斜切角度（度）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙角斜切", meta = (DisplayName = "末端斜切角", ClampMin = "-60.0", ClampMax = "60.0"))
	float EndMiterAngle = 0.0f;

	// 是否启用自动墙角衔接
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙角斜切", meta = (DisplayName = "自动墙角衔接"))
	bool bAutoMiter = true;

	// 所属楼层（0 = 1F, 1 = 2F, -1 = B1）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼层", meta = (DisplayName = "所属楼层"))
	int32 FloorLevel = 0;
};

/**
 * 门洞/窗洞轮廓形状
 */
UENUM(BlueprintType)
enum class EWallOpeningShape : uint8
{
	Rectangle   UMETA(DisplayName = "矩形"),
	RoundArch   UMETA(DisplayName = "圆拱"),
	PointedArch UMETA(DisplayName = "尖拱")
};

/**
 * 门洞/窗洞填充占位体类型
 */
UENUM(BlueprintType)
enum class EWallOpeningFillType : uint8
{
	None      UMETA(DisplayName = "无（空洞）"),
	DoorLeaf  UMETA(DisplayName = "门扇占位"),
	GlassPane UMETA(DisplayName = "玻璃窗占位")
};

/**
 * 墙体开洞结构体（支持矩形、圆拱、尖拱及参数化门窗框）
 */
USTRUCT(BlueprintType)
struct FWallOpening
{
	GENERATED_BODY()

	/** 洞中心沿墙体方向距 StartPoint 的距离 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "沿墙位置"))
	float Position = 0.0f;

	/** 洞口宽度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "门洞宽度", ClampMin = "1.0"))
	float Width = 90.0f;

	/** 洞口高度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "门洞高度", ClampMin = "1.0"))
	float Height = 210.0f;

	/** 洞口底部距地面高度 (cm)，0 = 落地的门洞 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "离地高度", ClampMin = "0.0"))
	float ZOffset = 0.0f;

	/** 洞口形状（矩形 / 圆拱 / 尖拱） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "洞口形状"))
	EWallOpeningShape Shape = EWallOpeningShape::Rectangle;

	/** 拱形曲线分段数（仅圆拱/尖拱生效） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "拱形分段数", ClampMin = "4", ClampMax = "32"))
	int32 ArchSegments = 12;

	/** 是否生成参数化门框/窗框占位体 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "生成门窗框"))
	bool bGenerateFrame = false;

	/** 门窗框边框厚度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "边框厚度 (cm)", ClampMin = "1.0", ClampMax = "30.0"))
	float FrameThickness = 6.0f;

	/** 门窗框相对墙面两侧凸出的深度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "边框凸出深度 (cm)", ClampMin = "0.0", ClampMax = "20.0"))
	float FrameDepthOffset = 2.5f;

	/** 洞口内部白盒填充占位（空洞 / 门扇 / 玻璃窗） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "占位填充"))
	EWallOpeningFillType FillType = EWallOpeningFillType::None;

	/** 门扇开启角度（度，仅门扇占位生效，0=关闭，45~90=敞开示向） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "门扇开启角", ClampMin = "0.0", ClampMax = "135.0"))
	float DoorOpenAngle = 45.0f;

	/** 翻转门扇开启朝向（默认向 +Y 外侧开启，勾选向 -Y 内侧开启） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "翻转开门朝向"))
	bool bFlipDoorSwing = false;

	/** 门扇/玻璃占位体是否生成物理碰撞（默认关闭以便 PIE 白盒跑图自由通行） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "占位体碰撞"))
	bool bFillHasCollision = false;
};

/**
 * 墙体 Actor - 程序化网格、支持自动墙角斜切与门窗开洞
 */
UCLASS(BlueprintType)
class WORLDCREATION_API AWorldCreationWallActor : public AActor
{
	GENERATED_BODY()

public:
	AWorldCreationWallActor();

	UFUNCTION(BlueprintCallable, Category = "Wall")
	void SetWallParameters(const FWallParameters& InParams);

	UFUNCTION(BlueprintCallable, Category = "Wall")
	const FWallParameters& GetWallParameters() const { return WallParams; }

	/** 设置是否生成物理碰撞（预览 Actor 可关闭） */
	void SetCreateCollision(bool bCreate);

	// === 开洞操作 ===
	UFUNCTION(BlueprintCallable, Category = "Opening")
	void AddOpening(const FWallOpening& Opening);

	UFUNCTION(BlueprintCallable, Category = "Opening")
	void RemoveOpening(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Opening")
	void UpdateOpening(int32 Index, const FWallOpening& NewOpening);

	UFUNCTION(BlueprintCallable, Category = "Opening")
	void ClearOpenings();

	UFUNCTION(BlueprintCallable, Category = "Opening")
	const TArray<FWallOpening>& GetOpenings() const { return Openings; }

	/** 重建网格与碰撞 */
	UFUNCTION(BlueprintCallable, Category = "Wall")
	void RebuildMesh();

	/** 从当前 Actor Transform 反向同步 StartPoint / EndPoint（供 Gizmo / PostEditMove 使用） */
	void SyncParametersFromActorTransform();

	/** 获取墙面方向（水平归一化） */
	FVector GetWallDirection() const;

	/** 获取墙面水平弦长 */
	float GetWallLength() const;

	/** 获取墙面实际中心线弧长（直线墙等于弦长，弧形墙为精确弧长） */
	UFUNCTION(BlueprintCallable, Category = "Wall")
	float GetWallArcLength() const;

	/** 当前是否为有效弧形墙 */
	UFUNCTION(BlueprintCallable, Category = "Wall")
	bool IsCurvedWall() const { return WallParams.bIsCurved && FMath::Abs(WallParams.CurveArcOffset) > 1.0f; }

	/** 查询沿墙长度比例 Ratio (0=起点, 1=终点) 处的墙顶高度 (cm，相对于墙底) */
	UFUNCTION(BlueprintCallable, Category = "Wall")
	float GetTopHeightAtRatio(float Ratio) const;

	/** 翻转墙体朝向（互换内外墙面 +Y/-Y 侧，同时保持弧形、山墙与门洞世界位置不变） */
	UFUNCTION(BlueprintCallable, Category = "Wall")
	void FlipWallFacing();

	/** 采样墙体中心线世界坐标点（直墙 2 点，弧形墙 ArcSegments+1 点，供闭环房间识别与绘制预览使用） */
	UFUNCTION(BlueprintCallable, Category = "Wall")
	void SampleCenterlinePoints(TArray<FVector>& OutWorldPoints) const;

	/** 在本地坐标系下按沿墙弧长距离求中心线位置、切线与外法线 (+Y 侧) */
	FVector EvaluateLocalCenterline(float ArcDist, FVector* OutTangent = nullptr, FVector* OutNormal = nullptr) const;

	/** 获取程序化网格组件（供烘焙器等读取） */
	UProceduralMeshComponent* GetProceduralMeshComponent() const { return WallProcMesh; }

	int32 GetFloorLevel() const { return WallParams.FloorLevel; }
	void SetFloorLevel(int32 InLevel) { WallParams.FloorLevel = InLevel; }

	/** 更新墙角斜切（检测同层相邻墙体并计算斜切角度） */
	UFUNCTION(BlueprintCallable, Category = "Wall Corner")
	void UpdateMiterAngles();

	/** 更新指定墙体及其同层相邻墙的斜切（单墙入口） */
	static void UpdateWallAndNeighbors(AWorldCreationWallActor* TargetWall, UWorld* World);

	/** 批量更新目标墙体及其邻墙斜切：只取一次全场景快照，邻墙未变化时不重建 */
	static void UpdateWallsAndNeighborsBatch(const TArray<AWorldCreationWallActor*>& TargetWalls, UWorld* World);

	/** 静态方法：当墙体被删除后，更新原本相邻的墙体斜切 */
	static void UpdateNeighborsForRemovedWall(const FWallParameters& RemovedParams, UWorld* World, const AWorldCreationWallActor* IgnoreWall = nullptr);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditUndo() override;
#endif

protected:
	/** 收集场景内全部有效墙体（可按 IgnoreWall 排除） */
	static void GatherAllWalls(UWorld* World, const AWorldCreationWallActor* IgnoreWall, TArray<AWorldCreationWallActor*>& OutWalls);

	/** 基于全场景墙体快照计算本墙斜切角 */
	void ComputeMiterAnglesAgainstSnapshot(const TArray<AWorldCreationWallActor*>& AllWalls, float& OutStart, float& OutEnd) const;

	/** 基于快照刷新本墙斜切角，返回角度是否变化（变化时在编辑器下调用 Modify） */
	bool RefreshMiterAnglesFromSnapshot(const TArray<AWorldCreationWallActor*>& AllWalls);

	void UpdateActorTransformFromParams();
	void RebuildStraightMesh();
	void RebuildCurvedMesh();
	void FinalizeMeshSections(
		class FWorldCreationMeshBuilder& OuterBuilder,
		class FWorldCreationMeshBuilder& InnerBuilder,
		class FWorldCreationMeshBuilder& EdgeBuilder,
		class FWorldCreationMeshBuilder& FrameBuilder,
		class FWorldCreationMeshBuilder& FillBuilder,
		const TArray<TArray<FVector>>& ConvexBoxes);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "墙体参数"))
	FWallParameters WallParams;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "墙体", meta = (DisplayName = "墙体网格"))
	TObjectPtr<UProceduralMeshComponent> WallProcMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "门洞列表"))
	TArray<FWallOpening> Openings;

	bool bCreatePhysicsCollision = true;
};
