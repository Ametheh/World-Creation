// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldCreationWallActor.generated.h"

class UProceduralMeshComponent;

/**
 * 墙体参数结构体
 */
USTRUCT(BlueprintType)
struct FWallParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "墙体高度", ClampMin = "1.0"))
	float Height = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "墙体厚度", ClampMin = "1.0"))
	float Thickness = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "起点"))
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "终点"))
	FVector EndPoint = FVector(100.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "墙体材质"))
	TObjectPtr<UMaterialInterface> WallMaterial = nullptr;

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
 * 墙体开洞结构体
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

	/** 获取墙面水平长度 */
	float GetWallLength() const;

	/** 获取程序化网格组件（供烘焙器等读取） */
	UProceduralMeshComponent* GetProceduralMeshComponent() const { return WallProcMesh; }

	int32 GetFloorLevel() const { return WallParams.FloorLevel; }
	void SetFloorLevel(int32 InLevel) { WallParams.FloorLevel = InLevel; }

	/** 更新墙角斜切（检测同层相邻墙体并计算斜切角度） */
	UFUNCTION(BlueprintCallable, Category = "Wall Corner")
	void UpdateMiterAngles();

	/** 静态方法：更新指定墙体及其同层相邻墙的斜切 */
	static void UpdateWallAndNeighbors(AWorldCreationWallActor* TargetWall, UWorld* World);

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
	void UpdateActorTransformFromParams();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "墙体", meta = (DisplayName = "墙体参数"))
	FWallParameters WallParams;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "墙体", meta = (DisplayName = "墙体网格"))
	TObjectPtr<UProceduralMeshComponent> WallProcMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "门洞", meta = (DisplayName = "门洞列表"))
	TArray<FWallOpening> Openings;

	bool bCreatePhysicsCollision = true;
};
