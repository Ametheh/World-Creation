// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "WorldCreationStairActor.generated.h"

class UProceduralMeshComponent;

/**
 * 楼梯参数结构体
 */
USTRUCT(BlueprintType)
struct FStairParameters
{
	GENERATED_BODY()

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
 * 楼梯 Actor - 两点绘制生成程序化楼梯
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
	void UpdateCollisionBox(float HalfRun, float HalfW, float TotalH);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "楼梯", meta = (DisplayName = "碰撞盒"))
	TObjectPtr<UBoxComponent> CollisionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "楼梯", meta = (DisplayName = "楼梯网格"))
	TObjectPtr<UProceduralMeshComponent> StairMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "楼梯参数"))
	FStairParameters StairParams;

	bool bCreatePhysicsCollision = true;
};
