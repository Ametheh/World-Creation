// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldCreationRailingActor.generated.h"

class UProceduralMeshComponent;

/**
 * 护栏参数结构体（支持水平护栏与沿楼梯/坡道的斜向护栏）
 */
USTRUCT(BlueprintType)
struct FRailingParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "起点"))
	FVector StartPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "终点"))
	FVector EndPoint = FVector(200.0f, 0.0f, 0.0f);

	/** 起点相对 StartPoint.Z 的额外抬升高度 (cm)，用于贴合楼梯/坡道起始高度 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "起点高度偏移 (cm)"))
	float StartZOffset = 0.0f;

	/** 终点相对 EndPoint.Z 的额外抬升高度 (cm)，用于贴合楼梯/坡道终止高度 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "终点高度偏移 (cm)"))
	float EndZOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "护栏高度 (cm)", ClampMin = "20.0"))
	float RailingHeight = 105.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "扶手宽度 (cm)", ClampMin = "1.0"))
	float HandrailWidth = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "扶手厚度 (cm)", ClampMin = "1.0"))
	float HandrailThickness = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "立柱间距 (cm)", ClampMin = "20.0"))
	float PostSpacing = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "立柱尺寸 (cm)", ClampMin = "1.0"))
	float PostSize = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "包含中横杆"))
	bool bIncludeMiddleRail = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "包含下横杆"))
	bool bIncludeBottomRail = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "护栏材质"))
	TObjectPtr<UMaterialInterface> RailingMaterial = nullptr;

	/** 所属楼层（0 = 1F, 1 = 2F, -1 = B1） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼层", meta = (DisplayName = "所属楼层"))
	int32 FloorLevel = 0;
};

/**
 * 护栏 Actor - 参数化扶手、横杆与立柱，支持水平与斜向（楼梯/坡道）生成
 */
UCLASS(BlueprintType)
class WORLDCREATION_API AWorldCreationRailingActor : public AActor
{
	GENERATED_BODY()

public:
	AWorldCreationRailingActor();

	UFUNCTION(BlueprintCallable, Category = "Railing")
	void SetRailingParameters(const FRailingParameters& InParams);

	UFUNCTION(BlueprintCallable, Category = "Railing")
	const FRailingParameters& GetRailingParameters() const { return RailingParams; }

	void SetCreateCollision(bool bCreate);

	UFUNCTION(BlueprintCallable, Category = "Railing")
	void RebuildMesh();

	void SyncParametersFromActorTransform();

	float GetRailingLength() const;

	UProceduralMeshComponent* GetProceduralMeshComponent() const { return RailingMesh; }

	int32 GetFloorLevel() const { return RailingParams.FloorLevel; }
	void SetFloorLevel(int32 InLevel) { RailingParams.FloorLevel = InLevel; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditUndo() override;
#endif

protected:
	void UpdateActorTransformFromParams();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "护栏", meta = (DisplayName = "护栏网格"))
	TObjectPtr<UProceduralMeshComponent> RailingMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "护栏", meta = (DisplayName = "护栏参数"))
	FRailingParameters RailingParams;

	bool bCreatePhysicsCollision = true;
};
