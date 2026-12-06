// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "WorldCreationStairActor.generated.h"

class UProceduralMeshComponent;

/**
 * 楼梯形态枚举
 */
UENUM(BlueprintType)
enum class EWorldCreationStairShape : uint8
{
	Straight UMETA(DisplayName = "直跑楼梯"),
	LShape   UMETA(DisplayName = "L型转角楼梯"),
	UShape   UMETA(DisplayName = "U型双跑楼梯"),
	Spiral   UMETA(DisplayName = "旋转楼梯")
};

/**
 * 楼梯结构底板样式
 */
UENUM(BlueprintType)
enum class EWorldCreationStairStyle : uint8
{
	Solid    UMETA(DisplayName = "实心落地"),
	OpenSlab UMETA(DisplayName = "悬挑折板")
};

/**
 * 楼梯参数结构体（向后兼容旧版直跑楼梯）
 */
USTRUCT(BlueprintType)
struct FStairParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "楼梯形态"))
	EWorldCreationStairShape Shape = EWorldCreationStairShape::Straight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "底板样式"))
	EWorldCreationStairStyle Style = EWorldCreationStairStyle::Solid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "悬挑板厚 (cm)", ClampMin = "6.0", ClampMax = "60.0", EditCondition = "Style == EWorldCreationStairStyle::OpenSlab"))
	float SlabThickness = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "起点"))
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "终点"))
	FVector EndPoint = FVector(100.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "楼梯宽度", ClampMin = "1.0"))
	float Width = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "总高度", ClampMin = "1.0"))
	float TotalHeight = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "台阶数", ClampMin = "1"))
	int32 StepCount = 10;

	// === L型 / U型转角参数 ===
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "转角参数", meta = (DisplayName = "向右转折 (+Y)", EditCondition = "Shape == EWorldCreationStairShape::LShape || Shape == EWorldCreationStairShape::UShape"))
	bool bTurnRight = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "转角参数", meta = (DisplayName = "第一跑台阶占比", ClampMin = "0.2", ClampMax = "0.8", EditCondition = "Shape == EWorldCreationStairShape::LShape || Shape == EWorldCreationStairShape::UShape"))
	float FirstFlightStepRatio = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "转角参数", meta = (DisplayName = "休息平台进深 (cm)", ClampMin = "60.0", ClampMax = "400.0", EditCondition = "Shape == EWorldCreationStairShape::LShape || Shape == EWorldCreationStairShape::UShape"))
	float LandingDepth = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "转角参数", meta = (DisplayName = "U型梯井间距 (cm)", ClampMin = "0.0", ClampMax = "300.0", EditCondition = "Shape == EWorldCreationStairShape::UShape"))
	float WellGap = 30.0f;

	// === 旋转楼梯参数 ===
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "旋转参数", meta = (DisplayName = "中柱半径 (cm)", ClampMin = "8.0", ClampMax = "150.0", EditCondition = "Shape == EWorldCreationStairShape::Spiral"))
	float InnerRadius = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "旋转参数", meta = (DisplayName = "外缘半径 (cm)", ClampMin = "60.0", ClampMax = "600.0", EditCondition = "Shape == EWorldCreationStairShape::Spiral"))
	float OuterRadius = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "旋转参数", meta = (DisplayName = "总旋转角 (°)", ClampMin = "90.0", ClampMax = "720.0", EditCondition = "Shape == EWorldCreationStairShape::Spiral"))
	float TotalSweepAngle = 270.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "旋转参数", meta = (DisplayName = "顺时针盘旋", EditCondition = "Shape == EWorldCreationStairShape::Spiral"))
	bool bClockwise = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "楼梯材质"))
	TObjectPtr<UMaterialInterface> StairMaterial = nullptr;

	/** 开启后使用平滑斜坡凸包作为简单碰撞，角色上楼更顺滑；关闭则逐级生成台阶凸包 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "斜坡平滑碰撞"))
	bool bUseRampSimpleCollision = true;

	/** 所属楼层（0 = 1F, 1 = 2F, -1 = B1） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼层", meta = (DisplayName = "所属楼层"))
	int32 FloorLevel = 0;
};

/**
 * 楼梯 Actor - 支持直跑、L型、U型、旋转楼梯与实心/悬挑样式
 */
UCLASS(BlueprintType)
class WORLDCREATION_API AWorldCreationStairActor : public AActor
{
	GENERATED_BODY()

public:
	AWorldCreationStairActor();

	UFUNCTION(BlueprintCallable, Category = "Stair")
	void SetStairParameters(const FStairParameters& InParams);

	UFUNCTION(BlueprintCallable, Category = "Stair")
	const FStairParameters& GetStairParameters() const { return StairParams; }

	/** 设置是否在 RebuildMesh 时创建物理碰撞（预览 Actor 设为 false） */
	void SetCreateCollision(bool bCreate);

	/** 重建楼梯网格与碰撞 */
	UFUNCTION(BlueprintCallable, Category = "Stair")
	void RebuildMesh();

	/** 从当前 Actor Transform 反向同步 StartPoint / EndPoint */
	void SyncParametersFromActorTransform();

	/** 获取楼梯在 2D 平面上的外扩投影多边形（供楼梯井自动开洞使用，世界坐标，Z = StartPoint.Z） */
	void GetWorldFootprintPolygon(TArray<FVector>& OutPolygonWorld, float MarginCm = 0.0f) const;

	/** 获取沿楼梯边缘生成的世界空间 3D 护栏线段列表（供自动生成多段护栏使用） */
	void GetWorldRailingSegments(TArray<TPair<FVector, FVector>>& OutSegments) const;

	/** 计算当前形态下等效总踏步水平总长 (cm)，用于坡度与踏深校验 */
	UFUNCTION(BlueprintCallable, Category = "Stair")
	float GetEffectiveWalkLength() const;

	/** 获取程序化网格组件（供烘焙器等读取） */
	UProceduralMeshComponent* GetProceduralMeshComponent() const { return StairMesh; }

	int32 GetFloorLevel() const { return StairParams.FloorLevel; }
	void SetFloorLevel(int32 InLevel) { StairParams.FloorLevel = InLevel; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditUndo() override;
#endif

protected:
	void UpdateActorTransformFromParams();
	void UpdateCollisionBox(const FBox& LocalBounds);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "楼梯", meta = (DisplayName = "碰撞盒"))
	TObjectPtr<UBoxComponent> CollisionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "楼梯", meta = (DisplayName = "楼梯网格"))
	TObjectPtr<UProceduralMeshComponent> StairMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "楼梯参数"))
	FStairParameters StairParams;

	bool bCreatePhysicsCollision = true;
};
