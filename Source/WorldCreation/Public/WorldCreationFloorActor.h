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
 * 楼板内部洞口结构体（用于楼梯井、天井等）
 */
USTRUCT(BlueprintType)
struct FFloorHole
{
	GENERATED_BODY()

	/** 洞口边界顶点（世界坐标，至少 3 个点） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼板开洞", meta = (DisplayName = "洞口顶点"))
	TArray<FVector> Vertices;
};

/**
 * 楼板 Actor - 支持任意简单多边形（含凹多边形）与多洞口（楼梯井/天井）的程序化楼板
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

	/** 设置外边界顶点（世界坐标） */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void SetVertices(const TArray<FVector>& InVertices);

	/** 批量设置楼板参数与顶点并只重建一次网格 */
	void SetFloorGeometry(const FFloorParameters& InParams, const TArray<FVector>& InVertices);

	/** 获取外边界顶点（世界坐标） */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	const TArray<FVector>& GetVertices() const { return Vertices; }

	/** 添加外边界顶点 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void AddVertex(const FVector& Vertex);

	/** 更新外边界顶点 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void UpdateVertex(int32 Index, const FVector& NewVertex);

	// === 楼板洞口（楼梯井/天井）操作 ===
	UFUNCTION(BlueprintCallable, Category = "Floor|Holes")
	void AddHole(const TArray<FVector>& HoleVertices);

	UFUNCTION(BlueprintCallable, Category = "Floor|Holes")
	void RemoveHole(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Floor|Holes")
	void ClearHoles();

	UFUNCTION(BlueprintCallable, Category = "Floor|Holes")
	const TArray<FFloorHole>& GetHoles() const { return Holes; }

	/** 检测二维世界点是否落在楼板外边界多边形内 */
	bool ContainsPoint2D(const FVector2D& Point2D) const;

	/** 重建网格与碰撞 */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	void RebuildMesh();

	/** 从当前 Actor Transform 反向同步世界顶点、洞口与高度 */
	void SyncParametersFromActorTransform();

	/** 获取楼板中心点（世界坐标） */
	FVector GetFloorCenter() const;

	/** 获取外边界顶点数量 */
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
	/** 支持带洞多边形的桥接 + Ear Clipping 三角化（输出合并后的 2D 顶点与三角形索引） */
	void TriangulateWithHoles(TArray<FVector2D>& OutPolyVerts, TArray<int32>& OutTriangles, bool& bOutOuterIsCCW) const;

	/** 检查多边形是否有效（至少3个点） */
	bool IsPolygonValid() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼板", meta = (DisplayName = "楼板参数"))
	FFloorParameters FloorParams;

	/** 楼板外边界顶点（世界坐标，顺时针或逆时针） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼板", meta = (DisplayName = "顶点列表"))
	TArray<FVector> Vertices;

	/** 楼板内部洞口列表（楼梯井/天井） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "楼板", meta = (DisplayName = "洞口列表"))
	TArray<FFloorHole> Holes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "楼板", meta = (DisplayName = "楼板网格"))
	TObjectPtr<UProceduralMeshComponent> FloorMesh;

	UPROPERTY(Transient)
	FTransform LastSyncedTransform = FTransform::Identity;

	bool bHasSyncedTransform = false;
	bool bCreatePhysicsCollision = true;
};
