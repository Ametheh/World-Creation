// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationRoofActor.h"

class AActor;
class UWorld;
class UMaterialInterface;
class AWorldCreationFloorActor;
class AWorldCreationRailingActor;
class AWorldCreationRoofActor;

/**
 * 从闭合墙体拓扑中提取出的单个房间轮廓
 */
struct WORLDCREATIONEDITOR_API FWorldCreationRoomLoop
{
	TArray<FVector> Vertices;
	float AverageWallHeight = 300.0f;
	float BaseZ = 0.0f;
	float AreaCm2 = 0.0f;
};

/**
 * 建筑拓扑联动求解器：
 * 1. 闭合墙体最小环路识别 -> 一键生成地板 / 天花板
 * 2. T 字 / 十字路口墙体吸附与自动打断（自动迁移门洞）
 * 3. 楼梯 / 坡道自动对上层楼板挖楼梯井洞口
 */
class WORLDCREATIONEDITOR_API FWorldCreationArchitectureSolver
{
public:
	/** 使用平面半边法从同层墙体集合中提取全部有界闭合房间环路 */
	static TArray<FWorldCreationRoomLoop> DetectClosedWallLoops(
		const TArray<AWorldCreationWallActor*>& Walls,
		float EndpointSnapTolerance = 25.0f,
		float MinRoomAreaCm2 = 2500.0f);

	/**
	 * 从闭合墙体一键生成地板或天花板（支持全层墙体或指定墙体子集）
	 * 返回本次新生成的楼板 Actor 列表；整体包裹在单个 FScopedTransaction 中
	 */
	static TArray<AWorldCreationFloorActor*> GenerateSlabsFromClosedWalls(
		UWorld* World,
		int32 FloorLevel,
		float WorkPlaneZ,
		float SlabThickness,
		UMaterialInterface* SlabMaterial,
		bool bIsCeiling,
		const TArray<AWorldCreationWallActor*>* OptionalWalls = nullptr,
		FString* OutStatusMsg = nullptr);

	/** 查找点 RawPos 附近可吸附的同层墙体中段投影点（用于 T 字路口吸附，排除已有端点） */
	static bool FindSnapPointOnWallSegment(
		UWorld* World,
		int32 FloorLevel,
		const FVector& RawPos,
		float SnapThreshold,
		FVector& OutSnapPos,
		AWorldCreationWallActor*& OutTargetWall,
		float EndpointExclusionMargin = 15.0f);

	/** 在指定世界点将一面现有墙体打断为两段，自动迁移原有门洞并重算相邻斜切 */
	static bool SplitWallAtPoint(
		UWorld* World,
		AWorldCreationWallActor* TargetWall,
		const FVector& SplitPoint,
		AWorldCreationWallActor*& OutFirstHalf,
		AWorldCreationWallActor*& OutSecondHalf);

	/**
	 * 生成新墙体并自动处理 T 字 / 十字交叉打断（需由调用方包裹在 FScopedTransaction 中）
	 * 返回本次新生成的墙段列表
	 */
	static TArray<AWorldCreationWallActor*> SpawnWallWithAutoSplit(
		UWorld* World,
		const FWallParameters& NewWallParams,
		bool bEnableAutoSplit,
		const FString& LabelPrefix = TEXT("Wall"));

	/** 根据选中的楼梯或坡道，自动向上方覆盖的楼板挖出矩形楼梯井洞口 */
	static AWorldCreationFloorActor* CutStairwellHoleForActor(
		UWorld* World,
		AActor* StairOrRampActor,
		float MarginCm = 15.0f,
		FString* OutStatusMsg = nullptr);

	/** 沿选中的楼梯或坡道自动生成左右两侧斜向护栏 */
	static TArray<AWorldCreationRailingActor*> GenerateRailingsForStairOrRamp(
		UWorld* World,
		AActor* StairOrRampActor,
		float RailingHeight = 105.0f,
		UMaterialInterface* RailingMaterial = nullptr,
		FString* OutStatusMsg = nullptr);

	/** 沿选中的楼板外边缘或楼梯井洞口边缘自动生成护栏（自动跳过已有墙体/护栏覆盖的边） */
	static TArray<AWorldCreationRailingActor*> GenerateRailingsForFloor(
		UWorld* World,
		AWorldCreationFloorActor* FloorActor,
		float RailingHeight = 105.0f,
		UMaterialInterface* RailingMaterial = nullptr,
		bool bOnlyHoles = false,
		FString* OutStatusMsg = nullptr);

	/** 从闭合墙体一键在墙顶生成屋顶（可选同步贴合下方山墙/斜顶墙），整体包裹在单个 FScopedTransaction 中 */
	static TArray<AWorldCreationRoofActor*> GenerateRoofsFromClosedWalls(
		UWorld* World,
		int32 FloorLevel,
		float WorkPlaneZ,
		const FRoofParameters& TemplateParams,
		bool bAutoFitWalls = true,
		const TArray<AWorldCreationWallActor*>* OptionalWalls = nullptr,
		FString* OutStatusMsg = nullptr);

	/**
	 * 将指定屋顶下方的所有直线墙体自动调整为 Sloped / GablePeak 轮廓以无缝贴合屋顶底面
	 * 返回调整过的墙体数量
	 */
	static int32 FitWallsToRoof(
		UWorld* World,
		AWorldCreationRoofActor* RoofActor,
		bool bWrapTransaction = true,
		FString* OutStatusMsg = nullptr);
};
