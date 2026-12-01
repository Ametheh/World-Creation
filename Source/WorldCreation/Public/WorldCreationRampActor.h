// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "WorldCreationRampActor.generated.h"

USTRUCT(BlueprintType)
struct FRampParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "起点"))
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "终点"))
	FVector EndPoint = FVector(100.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "坡道宽度"))
	float Width = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "起始高度"))
	float StartHeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "终止高度"))
	float EndHeight = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "坡道材质"))
	UMaterialInterface* RampMaterial = nullptr;
};

/**
 * 斜坡 Actor - 两点绘制生成斜坡
 */
UCLASS(BlueprintType)
class WORLDCREATION_API AWorldCreationRampActor : public AActor
{
	GENERATED_BODY()

public:
	AWorldCreationRampActor();

	UFUNCTION(BlueprintCallable, Category = "Ramp")
	void SetRampParameters(const FRampParameters& InParams);

	UFUNCTION(BlueprintCallable, Category = "Ramp")
	const FRampParameters& GetRampParameters() const { return RampParams; }
/** 设置是否在 RebuildMesh 时创建物理碰撞（预览Actor设为false） */
	void SetCreateCollision(bool bCreate) { bCreatePhysicsCollision = bCreate; }

	/** 重建斜坡网格 */
	UFUNCTION(BlueprintCallable, Category = "Ramp")
	void RebuildMesh();

	virtual void PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "坡道", meta = (DisplayName = "碰撞盒"))
	class UBoxComponent* CollisionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "坡道", meta = (DisplayName = "坡道网格"))
	class UProceduralMeshComponent* RampMesh;

	UPROPERTY(EditAnywhere, Category = "坡道", meta = (DisplayName = "坡道参数"))
	FRampParameters RampParams;

	bool bCreatePhysicsCollision = true;

	/** 更新碰撞盒以匹配网格包围盒 */
	void UpdateCollisionBox();
};
