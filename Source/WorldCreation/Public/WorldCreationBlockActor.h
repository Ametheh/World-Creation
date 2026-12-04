// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldCreationBlockActor.generated.h"

class UProceduralMeshComponent;

/**
 * 柱 / 过梁 / 掩体块形态枚举
 */
UENUM(BlueprintType)
enum class EWorldCreationBlockShape : uint8
{
	SquareColumn UMETA(DisplayName = "方柱"),
	RoundColumn  UMETA(DisplayName = "圆柱"),
	Beam         UMETA(DisplayName = "过梁/横梁"),
	CoverBox     UMETA(DisplayName = "掩体/箱体")
};

/**
 * 柱 / 过梁 / 掩体参数结构体
 */
USTRUCT(BlueprintType)
struct FBlockParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "构件类型"))
	EWorldCreationBlockShape Shape = EWorldCreationBlockShape::SquareColumn;

	/** 底部中心在当前楼层参考面上的世界坐标 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "基准位置"))
	FVector Location = FVector::ZeroVector;

	/** 绕 Z 轴朝向角（度） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "朝向角 (Yaw)"))
	float Yaw = 0.0f;

	/** 沿局部 X 轴的长度/宽度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "长度/宽度 X (cm)", ClampMin = "2.0"))
	float Width = 40.0f;

	/** 沿局部 Y 轴的厚度/深度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "深度/厚度 Y (cm)", ClampMin = "2.0"))
	float Depth = 40.0f;

	/** 构件高度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "高度 Z (cm)", ClampMin = "2.0"))
	float Height = 300.0f;

	/** 相对基准面的垂直抬升偏移 (cm)，常用于过梁贴顶放置 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "离地偏移 (cm)"))
	float ZOffset = 0.0f;

	/** 圆柱截面边数（仅圆柱生效） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "圆柱分段数", ClampMin = "6", ClampMax = "64"))
	int32 CylinderSides = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "材质"))
	TObjectPtr<UMaterialInterface> BlockMaterial = nullptr;

	/** 所属楼层（0 = 1F, 1 = 2F, -1 = B1） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼层", meta = (DisplayName = "所属楼层"))
	int32 FloorLevel = 0;
};

/**
 * 通用结构块与掩体 Actor（支持方柱、圆柱、过梁与半高/全高掩体）
 */
UCLASS(BlueprintType)
class WORLDCREATION_API AWorldCreationBlockActor : public AActor
{
	GENERATED_BODY()

public:
	AWorldCreationBlockActor();

	UFUNCTION(BlueprintCallable, Category = "Block")
	void SetBlockParameters(const FBlockParameters& InParams);

	UFUNCTION(BlueprintCallable, Category = "Block")
	const FBlockParameters& GetBlockParameters() const { return BlockParams; }

	/** 设置是否生成物理碰撞（预览 Actor 设为 false） */
	void SetCreateCollision(bool bCreate);

	/** 重建网格与凸包碰撞 */
	UFUNCTION(BlueprintCallable, Category = "Block")
	void RebuildMesh();

	/** 从当前 Actor Transform 反向同步 Location / Yaw / 尺寸 */
	void SyncParametersFromActorTransform();

	/** 获取程序化网格组件（供 StaticMesh 烘焙器读取） */
	UProceduralMeshComponent* GetProceduralMeshComponent() const { return BlockMesh; }

	int32 GetFloorLevel() const { return BlockParams.FloorLevel; }
	void SetFloorLevel(int32 InLevel) { BlockParams.FloorLevel = InLevel; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditUndo() override;
#endif

protected:
	void UpdateActorTransformFromParams();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "构件", meta = (DisplayName = "构件网格"))
	TObjectPtr<UProceduralMeshComponent> BlockMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "构件", meta = (DisplayName = "构件参数"))
	FBlockParameters BlockParams;

	bool bCreatePhysicsCollision = true;
};
