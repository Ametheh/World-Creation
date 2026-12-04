// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WorldCreationFloorActor.generated.h"

class UProceduralMeshComponent;

/**
 * 楼板参数结构体
 */
USTRUCT(BlueprintType)
struct FFloorParameters
{
	GENERATED_BODY()

	/** 楼板厚度 (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼板", meta = (DisplayName = "楼板厚度", ClampMin = "1.0"))
	float Thickness = 20.0f;

	/** 楼板高度 (顶面 Z 坐标) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼板", meta = (DisplayName = "楼板高度"))
	float Height = 0.0f;

	/** 楼板材质 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼板", meta = (DisplayName = "楼板材质"))
	TObjectPtr<UMaterialInterface> FloorMaterial = nullptr;

	/** 所属楼层（0 = 1F, 1 = 2F, -1 = B1） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼层", meta = (DisplayName = "所属楼层"))
	int32 FloorLevel = 0;
};

/**
 * 楼板 Actor - 支持任意简单多边形（含凹多边形）程序化楼板
 */
UCLASS(BlueprintType)
class WORLDCREATION_API AWorldCreationFloorActor : public AActor
{
	GENERATED_BODY()

public:
	AWorldCreationFloorActor();

	/** 设置楼板参数 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void SetFloorParameters(const FFloorParameters& InParams);

	/** 获取楼板参数 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	const FFloorParameters& GetFloorParameters() const { return FloorParams; }

	/** 设置是否生成物理碰撞（预览 Actor 可关闭） */
	void SetCreateCollision(bool bCreate);

	/** 设置顶点（世界坐标） */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void SetVertices(const TArray<FVector>& InVertices);

	/** 获取顶点（世界坐标） */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	const TArray<FVector>& GetVertices() const { return Vertices; }

	/** 添加顶点 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void AddVertex(const FVector& Vertex);

	/** 更新顶点 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void UpdateVertex(int32 Index, const FVector& NewVertex);

	/** 重建网格与碰撞 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void RebuildMesh();

	/** 从当前 Actor Transform 反向同步世界顶点与高度 */
	void SyncParametersFromActorTransform();

	/** 获取楼板中心点（世界坐标） */
	FVector GetFloorCenter() const;

	/** 获取顶点数量 */
	int32 GetVertexCount() const { return Vertices.Num(); }

	/** 获取程序化网格组件（供烘焙器等读取） */
	UProceduralMeshComponent* GetProceduralMeshComponent() const { return FloorMesh; }

	int32 GetFloorLevel() const { return FloorParams.FloorLevel; }
	void SetFloorLevel(int32 InLevel) { FloorParams.FloorLevel = InLevel; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditUndo() override;
#endif

protected:
	/** 使用 Ear Clipping 创建三角形索引 */
	TArray<int32> Triangulate(bool& bOutIsCCW) const;

	/** 检查多边形是否有效（至少3个点） */
	bool IsPolygonValid() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼板", meta = (DisplayName = "楼板参数"))
	FFloorParameters FloorParams;

	/** 楼板顶点（世界坐标，顺时针或逆时针） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼板", meta = (DisplayName = "顶点列表"))
	TArray<FVector> Vertices;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "楼板", meta = (DisplayName = "楼板网格"))
	TObjectPtr<UProceduralMeshComponent> FloorMesh;

	UPROPERTY(Transient)
	FTransform LastSyncedTransform = FTransform::Identity;

	bool bHasSyncedTransform = false;
	bool bCreatePhysicsCollision = true;
};
