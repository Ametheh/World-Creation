// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "WorldCreationStairActor.generated.h"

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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "楼梯宽度"))
	float Width = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "总高度"))
	float TotalHeight = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "台阶数"))
	int32 StepCount = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼梯", meta = (DisplayName = "楼梯材质"))
	UMaterialInterface* StairMaterial = nullptr;
};

/**
 * 楼梯 Actor - 两点绘制生成楼梯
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

	/** 设置是否在 RebuildMesh 时创建物理碰撞（预览Actor设为false） */
	void SetCreateCollision(bool bCreate) { bCreatePhysicsCollision = bCreate; }

	/** 重建楼梯网格 */
	UFUNCTION(BlueprintCallable, Category = "Stair")
	void RebuildMesh();

	virtual void PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "楼梯", meta = (DisplayName = "碰撞盒"))
	class UBoxComponent* CollisionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "楼梯", meta = (DisplayName = "楼梯网格"))
	class UProceduralMeshComponent* StairMesh;

	UPROPERTY(EditAnywhere, Category = "楼梯", meta = (DisplayName = "楼梯参数"))
	FStairParameters StairParams;

	bool bCreatePhysicsCollision = true;

	/** 更新碰撞盒以匹配网格包围盒 */
	void UpdateCollisionBox();
};
