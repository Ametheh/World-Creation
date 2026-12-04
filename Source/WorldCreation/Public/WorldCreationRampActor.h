// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "WorldCreationRampActor.generated.h"

class UProceduralMeshComponent;

USTRUCT(BlueprintType)
struct FRampParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "起点"))
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "终点"))
	FVector EndPoint = FVector(100.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "坡道宽度", ClampMin = "1.0"))
	float Width = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "起始高度"))
	float StartHeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "终止高度"))
	float EndHeight = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "坡道材质"))
	TObjectPtr<UMaterialInterface> RampMaterial = nullptr;

	/** 所属楼层（0 = 1F, 1 = 2F, -1 = B1） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼层", meta = (DisplayName = "所属楼层"))
	int32 FloorLevel = 0;
};

/**
 * 斜坡 Actor - 两点绘制生成程序化斜坡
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

	/** 设置是否在 RebuildMesh 时创建物理碰撞（预览 Actor 设为 false） */
	void SetCreateCollision(bool bCreate);

	/** 重建斜坡网格与碰撞 */
	UFUNCTION(BlueprintCallable, Category = "Ramp")
	void RebuildMesh();

	/** 从当前 Actor Transform 反向同步 StartPoint / EndPoint */
	void SyncParametersFromActorTransform();

	/** 获取程序化网格组件（供烘焙器等读取） */
	UProceduralMeshComponent* GetProceduralMeshComponent() const { return RampMesh; }

	int32 GetFloorLevel() const { return RampParams.FloorLevel; }
	void SetFloorLevel(int32 InLevel) { RampParams.FloorLevel = InLevel; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditUndo() override;
#endif

protected:
	void UpdateActorTransformFromParams();
	void UpdateCollisionBox(float HalfRun, float HalfW, float ZExtent);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "坡道", meta = (DisplayName = "碰撞盒"))
	TObjectPtr<UBoxComponent> CollisionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "坡道", meta = (DisplayName = "坡道网格"))
	TObjectPtr<UProceduralMeshComponent> RampMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "坡道", meta = (DisplayName = "坡道参数"))
	FRampParameters RampParams;

	bool bCreatePhysicsCollision = true;
};
