// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldCreationRoofActor.generated.h"

class UProceduralMeshComponent;

/**
 * 屋顶形态枚举
 */
UENUM(BlueprintType)
enum class EWorldCreationRoofType : uint8
{
	Shed        UMETA(DisplayName = "单坡屋顶"),
	Gable       UMETA(DisplayName = "双坡人字顶"),
	Hip         UMETA(DisplayName = "四坡屋顶"),
	FlatParapet UMETA(DisplayName = "平顶女儿墙")
};

/**
 * 屋顶参数结构体
 */
USTRUCT(BlueprintType)
struct FRoofParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "屋顶类型"))
	EWorldCreationRoofType RoofType = EWorldCreationRoofType::Gable;

	/** 屋顶基准平面高度 Z (cm，通常对齐墙顶高度) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "基准高度 Z (cm)"))
	float BaseZ = 300.0f;

	/** 屋面坡度角（度，仅单坡/双坡/四坡有效） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "坡度角 (°)", ClampMin = "5.0", ClampMax = "65.0"))
	float PitchAngle = 30.0f;

	/** 开启后直接使用 RidgeHeight，关闭时由坡度角和跨度自动计算脊高 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "使用固定脊高"))
	bool bUseExplicitRidgeHeight = false;

	/** 屋脊相对基准高度的抬升值 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "屋脊高度 (cm)", ClampMin = "10.0", EditCondition = "bUseExplicitRidgeHeight"))
	float RidgeHeight = 150.0f;

	/** 屋脊 / 坡向朝向角（度，0°=屋脊沿X/单坡向+Y，90°旋转方向） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "朝向角 Yaw (°)"))
	float OrientationYaw = 0.0f;

	/** 屋脊偏移比例（-0.4 ~ +0.4，0 = 居中，仅双坡有效） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "屋脊偏移", ClampMin = "-0.4", ClampMax = "0.4"))
	float RidgeOffset = 0.0f;

	/** 屋檐向外挑出宽度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "挑檐宽度 (cm)", ClampMin = "0.0", ClampMax = "200.0"))
	float Overhang = 40.0f;

	/** 屋面板厚度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "屋面厚度 (cm)", ClampMin = "5.0", ClampMax = "100.0"))
	float RoofThickness = 20.0f;

	/** 女儿墙高度 (cm，仅平顶女儿墙生效) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "女儿墙", meta = (DisplayName = "女儿墙高度 (cm)", ClampMin = "10.0", ClampMax = "300.0"))
	float ParapetHeight = 100.0f;

	/** 女儿墙厚度 (cm，仅平顶女儿墙生效) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "女儿墙", meta = (DisplayName = "女儿墙厚度 (cm)", ClampMin = "5.0", ClampMax = "100.0"))
	float ParapetThickness = 20.0f;

	/** 屋面顶坡材质 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "材质", meta = (DisplayName = "屋面材质"))
	TObjectPtr<UMaterialInterface> RoofMaterial = nullptr;

	/** 檐口 / 屋底 / 女儿墙材质（未指定时沿用屋面材质） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "材质", meta = (DisplayName = "檐口/底板材质"))
	TObjectPtr<UMaterialInterface> FasciaMaterial = nullptr;

	/** 所属楼层（0 = 1F, 1 = 2F, -1 = B1） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼层", meta = (DisplayName = "所属楼层"))
	int32 FloorLevel = 0;
};

/**
 * 屋顶 Actor - 支持单坡、双坡人字顶、四坡顶与平顶女儿墙的程序化建筑屋顶
 */
UCLASS(BlueprintType)
class WORLDCREATION_API AWorldCreationRoofActor : public AActor
{
	GENERATED_BODY()

public:
	AWorldCreationRoofActor();

	UFUNCTION(BlueprintCallable, Category = "Roof")
	void SetRoofParameters(const FRoofParameters& InParams);

	UFUNCTION(BlueprintCallable, Category = "Roof")
	const FRoofParameters& GetRoofParameters() const { return RoofParams; }

	UFUNCTION(BlueprintCallable, Category = "Roof")
	void SetBaseVertices(const TArray<FVector>& InVertices);

	/** 批量设置屋顶参数与基准顶点并只重建一次网格 */
	void SetRoofGeometry(const FRoofParameters& InParams, const TArray<FVector>& InVertices);

	UFUNCTION(BlueprintCallable, Category = "Roof")
	const TArray<FVector>& GetBaseVertices() const { return BaseVertices; }

	/** 设置是否生成物理碰撞（预览 Actor 设为 false） */
	void SetCreateCollision(bool bCreate);

	/** 重建屋顶网格与凸包碰撞 */
	UFUNCTION(BlueprintCallable, Category = "Roof")
	void RebuildMesh();

	/** 从当前 Actor Transform 反向同步 BaseVertices 与 BaseZ */
	void SyncParametersFromActorTransform();

	/** 获取基准轮廓中心（世界坐标） */
	FVector GetRoofCenter() const;

	/** 计算当前实际屋脊抬升高度 (cm) */
	UFUNCTION(BlueprintCallable, Category = "Roof")
	float GetEffectiveRidgeHeight() const;

	/**
	 * 采样任意世界 XY 坐标处的屋顶底面高度 Z（供墙体山墙无缝贴合 FitWallsToRoof 使用）
	 * 返回 true 表示该 XY 点落在屋顶覆盖范围内
	 */
	UFUNCTION(BlueprintCallable, Category = "Roof")
	bool SampleUndersideHeightAtWorldXY(const FVector2D& WorldXY, float& OutUndersideZ, float ToleranceCm = 25.0f) const;

	/** 获取双坡/四坡屋顶的主屋脊线段（世界 XY 端点 + 屋脊底面 Z），单坡/平顶返回 false */
	bool GetRidgeSegmentWorld(FVector& OutStart, FVector& OutEnd) const;

	/** 获取程序化网格组件（供 StaticMesh 烘焙器读取） */
	UProceduralMeshComponent* GetProceduralMeshComponent() const { return RoofMesh; }

	int32 GetFloorLevel() const { return RoofParams.FloorLevel; }
	void SetFloorLevel(int32 InLevel) { RoofParams.FloorLevel = InLevel; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditUndo() override;
#endif

protected:
	struct FRoofLocalFrame
	{
		FVector2D CenterXY = FVector2D::ZeroVector;
		FVector2D AxisX = FVector2D(1.0f, 0.0f);
		FVector2D AxisY = FVector2D(0.0f, 1.0f);
		float HalfX = 100.0f;
		float HalfY = 100.0f;
		TArray<FVector2D> BaseLocalCCW;
		bool bValid = false;
	};

	FRoofLocalFrame ComputeLocalFrame() const;
	float EvaluateLocalUndersideOffsetZ(const FRoofLocalFrame& Frame, const FVector2D& LocalPt) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "屋顶参数"))
	FRoofParameters RoofParams;

	/** 屋顶基准外轮廓顶点（世界坐标，至少 3 个点） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "屋顶", meta = (DisplayName = "轮廓顶点"))
	TArray<FVector> BaseVertices;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "屋顶", meta = (DisplayName = "屋顶网格"))
	TObjectPtr<UProceduralMeshComponent> RoofMesh;

	UPROPERTY(Transient)
	FTransform LastSyncedTransform = FTransform::Identity;

	bool bHasSyncedTransform = false;
	bool bCreatePhysicsCollision = true;
};
