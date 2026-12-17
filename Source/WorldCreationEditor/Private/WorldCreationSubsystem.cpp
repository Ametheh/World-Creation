// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationSubsystem.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationEditorSettings.h"
#include "WorldCreationArchitectureSolver.h"
#include "WorldCreationMeshBuilder.h"

#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "WorldCreationSubsystem"

UWorld* UWorldCreationSubsystem::GetEditorWorld()
{
	return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
}

FString UWorldCreationSubsystem::MaterialToPathString(const TObjectPtr<UMaterialInterface>& Mat)
{
	return Mat ? FSoftObjectPath(Mat.Get()).ToString() : FString();
}

UMaterialInterface* UWorldCreationSubsystem::LoadMaterialFromPathString(const FString& PathStr)
{
	if (PathStr.IsEmpty()) return nullptr;
	const FSoftObjectPath SoftPath(PathStr);
	return SoftPath.IsValid() ? Cast<UMaterialInterface>(SoftPath.TryLoad()) : nullptr;
}

void UWorldCreationSubsystem::AssignFolderIfEnabled(AActor* Actor)
{
	if (!Actor || !IsValid(Actor)) return;
	const UWorldCreationEditorSettings* Settings = GetDefault<UWorldCreationEditorSettings>();
	if (Settings && !Settings->bAutoOrganizeOutliner) return;

	const FName Folder = UWorldCreationEditorMode::ComputeActorFolderPath(Actor);
	if (!Folder.IsNone())
	{
		Actor->SetFolderPath(Folder);
	}
}

bool UWorldCreationSubsystem::ExportActorsToJson(const TArray<AActor*>& Actors, bool bNormalizeOrigin, FString& OutJsonString) const
{
	OutJsonString.Reset();

	FWorldCreationLevelBlueprint BP;
	BP.SchemaVersion = TEXT("1.3");
	if (const UWorldCreationEditorSettings* Settings = GetDefault<UWorldCreationEditorSettings>())
	{
		BP.StoryHeight = Settings->StoryHeight;
	}

	// 计算归一化原点（仅在作为 Prefab 模板导出时使用）
	FVector OriginOffset = FVector::ZeroVector;
	if (bNormalizeOrigin)
	{
		FBox Bounds(ForceInit);
		int32 MinFloor = MAX_int32;
		for (AActor* Actor : Actors)
		{
			if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient)) continue;
			if (!FWorldCreationMeshBaker::GetBuildActorProceduralMesh(Actor)) continue;
			Bounds += Actor->GetComponentsBoundingBox(true);
			bool bIsBuild = false;
			const int32 FL = UWorldCreationEditorMode::GetActorFloorLevel(Actor, bIsBuild);
			if (bIsBuild) MinFloor = FMath::Min(MinFloor, FL);
		}
		if (Bounds.IsValid)
		{
			OriginOffset = FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
		}
	}

	for (AActor* Actor : Actors)
	{
		if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient)) continue;

		if (const AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Actor))
		{
			const FWallParameters& P = W->GetWallParameters();
			FWCWallBlueprint Item;
			Item.Label = W->GetActorLabel();
			Item.StartPoint = P.StartPoint - OriginOffset;
			Item.EndPoint = P.EndPoint - OriginOffset;
			Item.Height = P.Height;
			Item.Thickness = P.Thickness;
			Item.TopProfile = P.TopProfile;
			Item.EndHeight = P.EndHeight;
			Item.PeakOffsetRatio = P.PeakOffsetRatio;
			Item.PeakHeight = P.PeakHeight;
			Item.bIsCurved = P.bIsCurved;
			Item.CurveArcOffset = P.CurveArcOffset;
			Item.ArcSegments = P.ArcSegments;
			Item.bAutoMiter = P.bAutoMiter;
			Item.FloorLevel = P.FloorLevel;
			Item.WallMaterialPath = MaterialToPathString(P.WallMaterial);
			Item.OuterMaterialPath = MaterialToPathString(P.OuterMaterial);
			Item.InnerMaterialPath = MaterialToPathString(P.InnerMaterial);
			Item.FrameMaterialPath = MaterialToPathString(P.FrameMaterial);
			Item.LeafMaterialPath = MaterialToPathString(P.LeafMaterial);

			for (const FWallOpening& Op : W->GetOpenings())
			{
				FWCWallOpeningBlueprint OBP;
				OBP.Position = Op.Position;
				OBP.Width = Op.Width;
				OBP.Height = Op.Height;
				OBP.ZOffset = Op.ZOffset;
				OBP.Shape = Op.Shape;
				OBP.ArchSegments = Op.ArchSegments;
				OBP.bGenerateFrame = Op.bGenerateFrame;
				OBP.FrameThickness = Op.FrameThickness;
				OBP.FrameDepthOffset = Op.FrameDepthOffset;
				OBP.FillType = Op.FillType;
				OBP.DoorOpenAngle = Op.DoorOpenAngle;
				OBP.bFlipDoorSwing = Op.bFlipDoorSwing;
				OBP.bFillHasCollision = Op.bFillHasCollision;
				Item.Openings.Add(MoveTemp(OBP));
			}
			BP.Walls.Add(MoveTemp(Item));
		}
		else if (const AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Actor))
		{
			const FFloorParameters& P = F->GetFloorParameters();
			FWCFloorBlueprint Item;
			Item.Label = F->GetActorLabel();
			for (const FVector& V : F->GetVertices()) Item.Vertices.Add(V - OriginOffset);
			for (const FFloorHole& H : F->GetHoles())
			{
				FWCFloorHoleBlueprint HBP;
				for (const FVector& HV : H.Vertices) HBP.Vertices.Add(HV - OriginOffset);
				Item.Holes.Add(MoveTemp(HBP));
			}
			Item.Thickness = P.Thickness;
			Item.Height = P.Height - OriginOffset.Z;
			Item.FloorLevel = P.FloorLevel;
			Item.FloorMaterialPath = MaterialToPathString(P.FloorMaterial);
			BP.Floors.Add(MoveTemp(Item));
		}
		else if (const AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Actor))
		{
			const FStairParameters& P = S->GetStairParameters();
			FWCStairBlueprint Item;
			Item.Label = S->GetActorLabel();
			Item.Shape = P.Shape;
			Item.Style = P.Style;
			Item.SlabThickness = P.SlabThickness;
			Item.StartPoint = P.StartPoint - OriginOffset;
			Item.EndPoint = P.EndPoint - OriginOffset;
			Item.Width = P.Width;
			Item.TotalHeight = P.TotalHeight;
			Item.StepCount = P.StepCount;
			Item.bTurnRight = P.bTurnRight;
			Item.FirstFlightStepRatio = P.FirstFlightStepRatio;
			Item.LandingDepth = P.LandingDepth;
			Item.WellGap = P.WellGap;
			Item.InnerRadius = P.InnerRadius;
			Item.OuterRadius = P.OuterRadius;
			Item.TotalSweepAngle = P.TotalSweepAngle;
			Item.bClockwise = P.bClockwise;
			Item.bUseRampSimpleCollision = P.bUseRampSimpleCollision;
			Item.FloorLevel = P.FloorLevel;
			Item.StairMaterialPath = MaterialToPathString(P.StairMaterial);
			BP.Stairs.Add(MoveTemp(Item));
		}
		else if (const AWorldCreationRampActor* R = Cast<AWorldCreationRampActor>(Actor))
		{
			const FRampParameters& P = R->GetRampParameters();
			FWCRampBlueprint Item;
			Item.Label = R->GetActorLabel();
			Item.StartPoint = P.StartPoint - OriginOffset;
			Item.EndPoint = P.EndPoint - OriginOffset;
			Item.Width = P.Width;
			Item.StartHeight = P.StartHeight;
			Item.EndHeight = P.EndHeight;
			Item.FloorLevel = P.FloorLevel;
			Item.RampMaterialPath = MaterialToPathString(P.RampMaterial);
			BP.Ramps.Add(MoveTemp(Item));
		}
		else if (const AWorldCreationBlockActor* B = Cast<AWorldCreationBlockActor>(Actor))
		{
			const FBlockParameters& P = B->GetBlockParameters();
			FWCBlockBlueprint Item;
			Item.Label = B->GetActorLabel();
			Item.Shape = P.Shape;
			Item.Location = P.Location - OriginOffset;
			Item.Yaw = P.Yaw;
			Item.Width = P.Width;
			Item.Depth = P.Depth;
			Item.Height = P.Height;
			Item.ZOffset = P.ZOffset;
			Item.CylinderSides = P.CylinderSides;
			Item.FloorLevel = P.FloorLevel;
			Item.BlockMaterialPath = MaterialToPathString(P.BlockMaterial);
			BP.Blocks.Add(MoveTemp(Item));
		}
		else if (const AWorldCreationRailingActor* Rl = Cast<AWorldCreationRailingActor>(Actor))
		{
			const FRailingParameters& P = Rl->GetRailingParameters();
			FWCRailingBlueprint Item;
			Item.Label = Rl->GetActorLabel();
			Item.StartPoint = P.StartPoint - OriginOffset;
			Item.EndPoint = P.EndPoint - OriginOffset;
			Item.StartZOffset = P.StartZOffset;
			Item.EndZOffset = P.EndZOffset;
			Item.RailingHeight = P.RailingHeight;
			Item.HandrailWidth = P.HandrailWidth;
			Item.HandrailThickness = P.HandrailThickness;
			Item.PostSpacing = P.PostSpacing;
			Item.PostSize = P.PostSize;
			Item.bIncludeMiddleRail = P.bIncludeMiddleRail;
			Item.bIncludeBottomRail = P.bIncludeBottomRail;
			Item.FloorLevel = P.FloorLevel;
			Item.RailingMaterialPath = MaterialToPathString(P.RailingMaterial);
			BP.Railings.Add(MoveTemp(Item));
		}
		else if (const AWorldCreationRoofActor* Rf = Cast<AWorldCreationRoofActor>(Actor))
		{
			const FRoofParameters& P = Rf->GetRoofParameters();
			FWCRoofBlueprint Item;
			Item.Label = Rf->GetActorLabel();
			Item.RoofType = P.RoofType;
			for (const FVector& V : Rf->GetBaseVertices()) Item.BaseVertices.Add(V - OriginOffset);
			Item.BaseZ = P.BaseZ - OriginOffset.Z;
			Item.PitchAngle = P.PitchAngle;
			Item.bUseExplicitRidgeHeight = P.bUseExplicitRidgeHeight;
			Item.RidgeHeight = P.RidgeHeight;
			Item.OrientationYaw = P.OrientationYaw;
			Item.RidgeOffset = P.RidgeOffset;
			Item.Overhang = P.Overhang;
			Item.RoofThickness = P.RoofThickness;
			Item.ParapetHeight = P.ParapetHeight;
			Item.ParapetThickness = P.ParapetThickness;
			Item.FloorLevel = P.FloorLevel;
			Item.RoofMaterialPath = MaterialToPathString(P.RoofMaterial);
			Item.FasciaMaterialPath = MaterialToPathString(P.FasciaMaterial);
			BP.Roofs.Add(MoveTemp(Item));
		}
	}

	return FJsonObjectConverter::UStructToJsonObjectString(BP, OutJsonString, 0, 0);
}

bool UWorldCreationSubsystem::ExportLevelToJson(FString& OutJsonString) const
{
	UWorld* World = GetEditorWorld();
	if (!World) return false;
	const TArray<AActor*> AllActors = FWorldCreationMeshBaker::GatherAllWorldCreationActors(World);
	return ExportActorsToJson(AllActors, false, OutJsonString);
}

bool UWorldCreationSubsystem::SaveActorsToJsonFile(const TArray<AActor*>& Actors, const FString& FilePath, bool bNormalizeOrigin) const
{
	FString JsonStr;
	if (!ExportActorsToJson(Actors, bNormalizeOrigin, JsonStr))
	{
		return false;
	}
	return FFileHelper::SaveStringToFile(JsonStr, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

TArray<AActor*> UWorldCreationSubsystem::ImportBlueprintFromJson(
	const FString& JsonString,
	FVector Offset,
	float YawDegrees,
	int32 FloorLevelOffset)
{
	TArray<AActor*> Spawned;
	UWorld* World = GetEditorWorld();
	if (!World || JsonString.IsEmpty())
	{
		return Spawned;
	}

	FWorldCreationLevelBlueprint BP;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonString, &BP, 0, 0))
	{
		return Spawned;
	}

	const FRotator Rot(0.0f, YawDegrees, 0.0f);
	auto TransformPt = [&Rot, &Offset](const FVector& P) -> FVector
	{
		return Rot.RotateVector(P) + Offset;
	};

	FScopedTransaction Transaction(LOCTEXT("ImportBlueprintJsonTx", "导入白盒 JSON 蓝图/模板"));

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags = RF_Transactional;

	TArray<AWorldCreationWallActor*> SpawnedWalls;

	{
	// 批量导入期间抑制每个 setter 的网格重建，统一在循环结束后重建一次
	const FWorldCreationRebuildSuppressor SuppressRebuild;

	for (const FWCWallBlueprint& Item : BP.Walls)
	{
		FWallParameters P;
		P.StartPoint = TransformPt(Item.StartPoint);
		P.EndPoint = TransformPt(Item.EndPoint);
		P.Height = Item.Height;
		P.Thickness = Item.Thickness;
		P.TopProfile = Item.TopProfile;
		P.EndHeight = Item.EndHeight;
		P.PeakOffsetRatio = Item.PeakOffsetRatio;
		P.PeakHeight = Item.PeakHeight;
		P.bIsCurved = Item.bIsCurved;
		P.CurveArcOffset = Item.CurveArcOffset;
		P.ArcSegments = Item.ArcSegments;
		P.bAutoMiter = Item.bAutoMiter;
		P.FloorLevel = Item.FloorLevel + FloorLevelOffset;
		P.WallMaterial = LoadMaterialFromPathString(Item.WallMaterialPath);
		P.OuterMaterial = LoadMaterialFromPathString(Item.OuterMaterialPath);
		P.InnerMaterial = LoadMaterialFromPathString(Item.InnerMaterialPath);
		P.FrameMaterial = LoadMaterialFromPathString(Item.FrameMaterialPath);
		P.LeafMaterial = LoadMaterialFromPathString(Item.LeafMaterialPath);

		if (AWorldCreationWallActor* W = World->SpawnActor<AWorldCreationWallActor>(
			AWorldCreationWallActor::StaticClass(), FTransform((P.StartPoint + P.EndPoint) * 0.5f), SpawnParams))
		{
			W->Modify();
			W->SetWallParameters(P);
			for (const FWCWallOpeningBlueprint& OBP : Item.Openings)
			{
				FWallOpening Op;
				Op.Position = OBP.Position;
				Op.Width = OBP.Width;
				Op.Height = OBP.Height;
				Op.ZOffset = OBP.ZOffset;
				Op.Shape = OBP.Shape;
				Op.ArchSegments = OBP.ArchSegments;
				Op.bGenerateFrame = OBP.bGenerateFrame;
				Op.FrameThickness = OBP.FrameThickness;
				Op.FrameDepthOffset = OBP.FrameDepthOffset;
				Op.FillType = OBP.FillType;
				Op.DoorOpenAngle = OBP.DoorOpenAngle;
				Op.bFlipDoorSwing = OBP.bFlipDoorSwing;
				Op.bFillHasCollision = OBP.bFillHasCollision;
				W->AddOpening(Op);
			}
			if (!Item.Label.IsEmpty()) W->SetActorLabel(Item.Label);
			AssignFolderIfEnabled(W);
			SpawnedWalls.Add(W);
			Spawned.Add(W);
		}
	}

	for (const FWCFloorBlueprint& Item : BP.Floors)
	{
		if (Item.Vertices.Num() < 3) continue;
		TArray<FVector> Verts;
		FVector Centroid = FVector::ZeroVector;
		for (const FVector& V : Item.Vertices)
		{
			const FVector TV = TransformPt(V);
			Verts.Add(TV);
			Centroid += TV;
		}
		Centroid /= static_cast<float>(Verts.Num());
		Centroid.Z = Item.Height + Offset.Z;

		FFloorParameters P;
		P.Thickness = Item.Thickness;
		P.Height = Item.Height + Offset.Z;
		P.FloorLevel = Item.FloorLevel + FloorLevelOffset;
		P.FloorMaterial = LoadMaterialFromPathString(Item.FloorMaterialPath);

		if (AWorldCreationFloorActor* F = World->SpawnActor<AWorldCreationFloorActor>(
			AWorldCreationFloorActor::StaticClass(), FTransform(Centroid), SpawnParams))
		{
			F->Modify();
			F->SetFloorParameters(P);
			F->SetVertices(Verts);
			for (const FWCFloorHoleBlueprint& HBP : Item.Holes)
			{
				TArray<FVector> HVerts;
				for (const FVector& HV : HBP.Vertices) HVerts.Add(TransformPt(HV));
				if (HVerts.Num() >= 3) F->AddHole(HVerts);
			}
			if (!Item.Label.IsEmpty()) F->SetActorLabel(Item.Label);
			AssignFolderIfEnabled(F);
			Spawned.Add(F);
		}
	}

	for (const FWCStairBlueprint& Item : BP.Stairs)
	{
		FStairParameters P;
		P.Shape = Item.Shape;
		P.Style = Item.Style;
		P.SlabThickness = Item.SlabThickness;
		P.StartPoint = TransformPt(Item.StartPoint);
		P.EndPoint = TransformPt(Item.EndPoint);
		P.Width = Item.Width;
		P.TotalHeight = Item.TotalHeight;
		P.StepCount = Item.StepCount;
		P.bTurnRight = Item.bTurnRight;
		P.FirstFlightStepRatio = Item.FirstFlightStepRatio;
		P.LandingDepth = Item.LandingDepth;
		P.WellGap = Item.WellGap;
		P.InnerRadius = Item.InnerRadius;
		P.OuterRadius = Item.OuterRadius;
		P.TotalSweepAngle = Item.TotalSweepAngle;
		P.bClockwise = Item.bClockwise;
		P.bUseRampSimpleCollision = Item.bUseRampSimpleCollision;
		P.FloorLevel = Item.FloorLevel + FloorLevelOffset;
		P.StairMaterial = LoadMaterialFromPathString(Item.StairMaterialPath);

		if (AWorldCreationStairActor* S = World->SpawnActor<AWorldCreationStairActor>(
			AWorldCreationStairActor::StaticClass(), FTransform((P.StartPoint + P.EndPoint) * 0.5f), SpawnParams))
		{
			S->Modify();
			S->SetStairParameters(P);
			if (!Item.Label.IsEmpty()) S->SetActorLabel(Item.Label);
			AssignFolderIfEnabled(S);
			Spawned.Add(S);
		}
	}

	for (const FWCRampBlueprint& Item : BP.Ramps)
	{
		FRampParameters P;
		P.StartPoint = TransformPt(Item.StartPoint);
		P.EndPoint = TransformPt(Item.EndPoint);
		P.Width = Item.Width;
		P.StartHeight = Item.StartHeight;
		P.EndHeight = Item.EndHeight;
		P.FloorLevel = Item.FloorLevel + FloorLevelOffset;
		P.RampMaterial = LoadMaterialFromPathString(Item.RampMaterialPath);

		if (AWorldCreationRampActor* R = World->SpawnActor<AWorldCreationRampActor>(
			AWorldCreationRampActor::StaticClass(), FTransform((P.StartPoint + P.EndPoint) * 0.5f), SpawnParams))
		{
			R->Modify();
			R->SetRampParameters(P);
			if (!Item.Label.IsEmpty()) R->SetActorLabel(Item.Label);
			AssignFolderIfEnabled(R);
			Spawned.Add(R);
		}
	}

	for (const FWCBlockBlueprint& Item : BP.Blocks)
	{
		FBlockParameters P;
		P.Shape = Item.Shape;
		P.Location = TransformPt(Item.Location);
		P.Yaw = FRotator::NormalizeAxis(Item.Yaw + YawDegrees);
		P.Width = Item.Width;
		P.Depth = Item.Depth;
		P.Height = Item.Height;
		P.ZOffset = Item.ZOffset;
		P.CylinderSides = Item.CylinderSides;
		P.FloorLevel = Item.FloorLevel + FloorLevelOffset;
		P.BlockMaterial = LoadMaterialFromPathString(Item.BlockMaterialPath);

		if (AWorldCreationBlockActor* B = World->SpawnActor<AWorldCreationBlockActor>(
			AWorldCreationBlockActor::StaticClass(), FTransform(P.Location), SpawnParams))
		{
			B->Modify();
			B->SetBlockParameters(P);
			if (!Item.Label.IsEmpty()) B->SetActorLabel(Item.Label);
			AssignFolderIfEnabled(B);
			Spawned.Add(B);
		}
	}

	for (const FWCRailingBlueprint& Item : BP.Railings)
	{
		FRailingParameters P;
		P.StartPoint = TransformPt(Item.StartPoint);
		P.EndPoint = TransformPt(Item.EndPoint);
		P.StartZOffset = Item.StartZOffset;
		P.EndZOffset = Item.EndZOffset;
		P.RailingHeight = Item.RailingHeight;
		P.HandrailWidth = Item.HandrailWidth;
		P.HandrailThickness = Item.HandrailThickness;
		P.PostSpacing = Item.PostSpacing;
		P.PostSize = Item.PostSize;
		P.bIncludeMiddleRail = Item.bIncludeMiddleRail;
		P.bIncludeBottomRail = Item.bIncludeBottomRail;
		P.FloorLevel = Item.FloorLevel + FloorLevelOffset;
		P.RailingMaterial = LoadMaterialFromPathString(Item.RailingMaterialPath);

		if (AWorldCreationRailingActor* Rl = World->SpawnActor<AWorldCreationRailingActor>(
			AWorldCreationRailingActor::StaticClass(), FTransform((P.StartPoint + P.EndPoint) * 0.5f), SpawnParams))
		{
			Rl->Modify();
			Rl->SetRailingParameters(P);
			if (!Item.Label.IsEmpty()) Rl->SetActorLabel(Item.Label);
			AssignFolderIfEnabled(Rl);
			Spawned.Add(Rl);
		}
	}

	for (const FWCRoofBlueprint& Item : BP.Roofs)
	{
		if (Item.BaseVertices.Num() < 3) continue;
		TArray<FVector> Verts;
		FVector Centroid = FVector::ZeroVector;
		for (const FVector& V : Item.BaseVertices)
		{
			const FVector TV = TransformPt(V);
			Verts.Add(TV);
			Centroid += TV;
		}
		Centroid /= static_cast<float>(Verts.Num());
		Centroid.Z = Item.BaseZ + Offset.Z;

		FRoofParameters P;
		P.RoofType = Item.RoofType;
		P.BaseZ = Item.BaseZ + Offset.Z;
		P.PitchAngle = Item.PitchAngle;
		P.bUseExplicitRidgeHeight = Item.bUseExplicitRidgeHeight;
		P.RidgeHeight = Item.RidgeHeight;
		P.OrientationYaw = FRotator::NormalizeAxis(Item.OrientationYaw + YawDegrees);
		P.RidgeOffset = Item.RidgeOffset;
		P.Overhang = Item.Overhang;
		P.RoofThickness = Item.RoofThickness;
		P.ParapetHeight = Item.ParapetHeight;
		P.ParapetThickness = Item.ParapetThickness;
		P.FloorLevel = Item.FloorLevel + FloorLevelOffset;
		P.RoofMaterial = LoadMaterialFromPathString(Item.RoofMaterialPath);
		P.FasciaMaterial = LoadMaterialFromPathString(Item.FasciaMaterialPath);

		if (AWorldCreationRoofActor* Rf = World->SpawnActor<AWorldCreationRoofActor>(
			AWorldCreationRoofActor::StaticClass(), FTransform(Centroid), SpawnParams))
		{
			Rf->Modify();
			Rf->SetRoofParameters(P);
			Rf->SetBaseVertices(Verts);
			if (!Item.Label.IsEmpty()) Rf->SetActorLabel(Item.Label);
			AssignFolderIfEnabled(Rf);
			Spawned.Add(Rf);
		}
	}
	}

	// 导入完成后统一重建网格与墙角斜切（墙体由批量斜切流程负责重建）
	for (AActor* SpawnedActor : Spawned)
	{
		if (!SpawnedActor || SpawnedActor->IsA<AWorldCreationWallActor>())
		{
			continue;
		}
		UWorldCreationEditorMode::RebuildBuildActorMesh(SpawnedActor);
	}
	if (SpawnedWalls.Num() > 0)
	{
		AWorldCreationWallActor::UpdateWallsAndNeighborsBatch(SpawnedWalls, World);
	}

	return Spawned;
}

TArray<AActor*> UWorldCreationSubsystem::ImportBlueprintFromJsonFile(
	const FString& FilePath,
	FVector Offset,
	float YawDegrees,
	int32 FloorLevelOffset)
{
	FString JsonStr;
	if (!FFileHelper::LoadFileToString(JsonStr, *FilePath))
	{
		return TArray<AActor*>();
	}
	return ImportBlueprintFromJson(JsonStr, Offset, YawDegrees, FloorLevelOffset);
}

// === 原子化建模 API ===

AWorldCreationWallActor* UWorldCreationSubsystem::CreateWall(const FWallParameters& Params, const FString& Label)
{
	UWorld* World = GetEditorWorld();
	if (!World) return nullptr;

	FScopedTransaction Tx(LOCTEXT("SubsysCreateWall", "脚本创建墙体"));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags = RF_Transactional;

	AWorldCreationWallActor* W = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		W = World->SpawnActor<AWorldCreationWallActor>(
			AWorldCreationWallActor::StaticClass(), FTransform((Params.StartPoint + Params.EndPoint) * 0.5f), SP);
		if (W)
		{
			W->Modify();
			W->SetWallParameters(Params);
			if (!Label.IsEmpty()) W->SetActorLabel(Label);
		}
	}
	if (W)
	{
		AWorldCreationWallActor::UpdateWallAndNeighbors(W, World);
		AssignFolderIfEnabled(W);
	}
	return W;
}

bool UWorldCreationSubsystem::AddWallOpening(AWorldCreationWallActor* Wall, const FWallOpening& Opening)
{
	if (!Wall || !IsValid(Wall)) return false;
	FScopedTransaction Tx(LOCTEXT("SubsysAddOpening", "脚本添加墙体门窗洞"));
	Wall->Modify();
	Wall->AddOpening(Opening);
	return true;
}

AWorldCreationFloorActor* UWorldCreationSubsystem::CreateFloor(const TArray<FVector>& Vertices, const FFloorParameters& Params, const FString& Label)
{
	UWorld* World = GetEditorWorld();
	if (!World || Vertices.Num() < 3) return nullptr;

	FVector Centroid = FVector::ZeroVector;
	for (const FVector& V : Vertices) Centroid += V;
	Centroid /= static_cast<float>(Vertices.Num());
	Centroid.Z = Params.Height;

	FScopedTransaction Tx(LOCTEXT("SubsysCreateFloor", "脚本创建楼板"));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags = RF_Transactional;

	AWorldCreationFloorActor* F = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		F = World->SpawnActor<AWorldCreationFloorActor>(
			AWorldCreationFloorActor::StaticClass(), FTransform(Centroid), SP);
		if (F)
		{
			F->Modify();
			F->SetFloorGeometry(Params, Vertices);
			if (!Label.IsEmpty()) F->SetActorLabel(Label);
		}
	}
	if (F)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(F);
		AssignFolderIfEnabled(F);
	}
	return F;
}

AWorldCreationStairActor* UWorldCreationSubsystem::CreateStair(const FStairParameters& Params, const FString& Label)
{
	UWorld* World = GetEditorWorld();
	if (!World) return nullptr;

	FScopedTransaction Tx(LOCTEXT("SubsysCreateStair", "脚本创建楼梯"));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags = RF_Transactional;

	AWorldCreationStairActor* S = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		S = World->SpawnActor<AWorldCreationStairActor>(
			AWorldCreationStairActor::StaticClass(), FTransform((Params.StartPoint + Params.EndPoint) * 0.5f), SP);
		if (S)
		{
			S->Modify();
			S->SetStairParameters(Params);
			if (!Label.IsEmpty()) S->SetActorLabel(Label);
		}
	}
	if (S)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(S);
		AssignFolderIfEnabled(S);
	}
	return S;
}

AWorldCreationRampActor* UWorldCreationSubsystem::CreateRamp(const FRampParameters& Params, const FString& Label)
{
	UWorld* World = GetEditorWorld();
	if (!World) return nullptr;

	FScopedTransaction Tx(LOCTEXT("SubsysCreateRamp", "脚本创建坡道"));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags = RF_Transactional;

	AWorldCreationRampActor* R = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		R = World->SpawnActor<AWorldCreationRampActor>(
			AWorldCreationRampActor::StaticClass(), FTransform((Params.StartPoint + Params.EndPoint) * 0.5f), SP);
		if (R)
		{
			R->Modify();
			R->SetRampParameters(Params);
			if (!Label.IsEmpty()) R->SetActorLabel(Label);
		}
	}
	if (R)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(R);
		AssignFolderIfEnabled(R);
	}
	return R;
}

AWorldCreationBlockActor* UWorldCreationSubsystem::CreateBlock(const FBlockParameters& Params, const FString& Label)
{
	UWorld* World = GetEditorWorld();
	if (!World) return nullptr;

	FScopedTransaction Tx(LOCTEXT("SubsysCreateBlock", "脚本创建柱/掩体块"));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags = RF_Transactional;

	AWorldCreationBlockActor* B = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		B = World->SpawnActor<AWorldCreationBlockActor>(
			AWorldCreationBlockActor::StaticClass(), FTransform(Params.Location), SP);
		if (B)
		{
			B->Modify();
			B->SetBlockParameters(Params);
			if (!Label.IsEmpty()) B->SetActorLabel(Label);
		}
	}
	if (B)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(B);
		AssignFolderIfEnabled(B);
	}
	return B;
}

AWorldCreationRailingActor* UWorldCreationSubsystem::CreateRailing(const FRailingParameters& Params, const FString& Label)
{
	UWorld* World = GetEditorWorld();
	if (!World) return nullptr;

	FScopedTransaction Tx(LOCTEXT("SubsysCreateRailing", "脚本创建护栏"));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags = RF_Transactional;

	AWorldCreationRailingActor* Rl = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		Rl = World->SpawnActor<AWorldCreationRailingActor>(
			AWorldCreationRailingActor::StaticClass(), FTransform((Params.StartPoint + Params.EndPoint) * 0.5f), SP);
		if (Rl)
		{
			Rl->Modify();
			Rl->SetRailingParameters(Params);
			if (!Label.IsEmpty()) Rl->SetActorLabel(Label);
		}
	}
	if (Rl)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(Rl);
		AssignFolderIfEnabled(Rl);
	}
	return Rl;
}

AWorldCreationRoofActor* UWorldCreationSubsystem::CreateRoof(const TArray<FVector>& BaseVertices, const FRoofParameters& Params, const FString& Label)
{
	UWorld* World = GetEditorWorld();
	if (!World || BaseVertices.Num() < 3) return nullptr;

	FVector Centroid = FVector::ZeroVector;
	for (const FVector& V : BaseVertices) Centroid += V;
	Centroid /= static_cast<float>(BaseVertices.Num());
	Centroid.Z = Params.BaseZ;

	FScopedTransaction Tx(LOCTEXT("SubsysCreateRoof", "脚本创建屋顶"));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags = RF_Transactional;

	AWorldCreationRoofActor* Rf = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		Rf = World->SpawnActor<AWorldCreationRoofActor>(
			AWorldCreationRoofActor::StaticClass(), FTransform(Centroid), SP);
		if (Rf)
		{
			Rf->Modify();
			Rf->SetRoofGeometry(Params, BaseVertices);
			if (!Label.IsEmpty()) Rf->SetActorLabel(Label);
		}
	}
	if (Rf)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(Rf);
		AssignFolderIfEnabled(Rf);
	}
	return Rf;
}

// === 建筑拓扑求解与烘焙 API ===

TArray<AWorldCreationFloorActor*> UWorldCreationSubsystem::GenerateSlabsFromClosedWalls(int32 FloorLevel, float WorkPlaneZ, float SlabThickness, bool bIsCeiling)
{
	UWorld* World = GetEditorWorld();
	if (!World) return TArray<AWorldCreationFloorActor*>();
	TArray<AWorldCreationFloorActor*> Out = FWorldCreationArchitectureSolver::GenerateSlabsFromClosedWalls(
		World, FloorLevel, WorkPlaneZ, SlabThickness, nullptr, bIsCeiling);
	for (AWorldCreationFloorActor* F : Out) AssignFolderIfEnabled(F);
	return Out;
}

TArray<AWorldCreationRoofActor*> UWorldCreationSubsystem::GenerateRoofsFromClosedWalls(int32 FloorLevel, float WorkPlaneZ, const FRoofParameters& TemplateParams, bool bAutoFitWalls)
{
	UWorld* World = GetEditorWorld();
	if (!World) return TArray<AWorldCreationRoofActor*>();
	TArray<AWorldCreationRoofActor*> Out = FWorldCreationArchitectureSolver::GenerateRoofsFromClosedWalls(
		World, FloorLevel, WorkPlaneZ, TemplateParams, bAutoFitWalls);
	for (AWorldCreationRoofActor* R : Out) AssignFolderIfEnabled(R);
	return Out;
}

int32 UWorldCreationSubsystem::FitWallsToRoof(AWorldCreationRoofActor* RoofActor)
{
	UWorld* World = GetEditorWorld();
	return World ? FWorldCreationArchitectureSolver::FitWallsToRoof(World, RoofActor, true) : 0;
}

AWorldCreationFloorActor* UWorldCreationSubsystem::CutStairwellHole(AActor* StairOrRampActor, float MarginCm)
{
	UWorld* World = GetEditorWorld();
	return World ? FWorldCreationArchitectureSolver::CutStairwellHoleForActor(World, StairOrRampActor, MarginCm) : nullptr;
}

TArray<AWorldCreationRailingActor*> UWorldCreationSubsystem::GenerateRailingsForStairOrRamp(AActor* StairOrRampActor, float RailingHeight)
{
	UWorld* World = GetEditorWorld();
	if (!World) return TArray<AWorldCreationRailingActor*>();
	TArray<AWorldCreationRailingActor*> Out = FWorldCreationArchitectureSolver::GenerateRailingsForStairOrRamp(
		World, StairOrRampActor, RailingHeight, nullptr);
	for (AWorldCreationRailingActor* R : Out) AssignFolderIfEnabled(R);
	return Out;
}

TArray<UStaticMesh*> UWorldCreationSubsystem::BakeLevelToStaticMeshes(const FWorldCreationBakeOptions& Options, FString& OutStatusMessage)
{
	UWorld* World = GetEditorWorld();
	if (!World)
	{
		OutStatusMessage = TEXT("编辑器世界无效");
		return TArray<UStaticMesh*>();
	}
	const TArray<AActor*> All = FWorldCreationMeshBaker::GatherAllWorldCreationActors(World);
	return FWorldCreationMeshBaker::BakeActorsGrouped(World, All, Options, &OutStatusMessage);
}

// === 白盒关卡体检 ===

FWorldCreationValidationReport UWorldCreationSubsystem::ValidateLevelLayout(FString& OutReportJson) const
{
	FWorldCreationValidationReport Report;
	UWorld* World = GetEditorWorld();
	if (!World)
	{
		FJsonObjectConverter::UStructToJsonObjectString(Report, OutReportJson, 0, 0);
		return Report;
	}

	auto AddIssue = [&Report](const FString& Severity, const FString& Category, const AActor* Act, const FString& Msg)
	{
		FWCValidationIssue Issue;
		Issue.Severity = Severity;
		Issue.Category = Category;
		Issue.ActorLabel = Act ? Act->GetActorLabel() : TEXT("Level");
		Issue.Message = Msg;
		Issue.Location = Act ? Act->GetActorLocation() : FVector::ZeroVector;
		if (Severity == TEXT("Error")) ++Report.ErrorCount;
		else if (Severity == TEXT("Warning")) ++Report.WarningCount;
		Report.Issues.Add(MoveTemp(Issue));
	};

	TArray<AWorldCreationFloorActor*> AllFloors;
	for (TActorIterator<AWorldCreationFloorActor> It(World); It; ++It)
	{
		if (*It && IsValid(*It) && !(*It)->HasAnyFlags(RF_Transient)) AllFloors.Add(*It);
	}

	const TArray<AActor*> AllActors = FWorldCreationMeshBaker::GatherAllWorldCreationActors(World);
	Report.TotalActorsChecked = AllActors.Num();

	for (AActor* Actor : AllActors)
	{
		if (const AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Actor))
		{
			const FWallParameters& P = W->GetWallParameters();
			const float ArcLen = W->GetWallArcLength();
			if (ArcLen < 15.0f)
			{
				AddIssue(TEXT("Warning"), TEXT("DegenerateWall"), W, FString::Printf(TEXT("墙体长度过短 (%.1f cm)"), ArcLen));
			}

			for (int32 i = 0; i < W->GetOpenings().Num(); ++i)
			{
				const FWallOpening& Op = W->GetOpenings()[i];
				if (Op.Position - Op.Width * 0.5f < -1.0f || Op.Position + Op.Width * 0.5f > ArcLen + 1.0f)
				{
					AddIssue(TEXT("Error"), TEXT("OpeningOutOfBounds"), W,
						FString::Printf(TEXT("洞口 #%d 超出墙体水平边界（位置 %.0f ± %.0f cm，墙长 %.0f cm）"), i, Op.Position, Op.Width * 0.5f, ArcLen));
				}
				const float Ratio = ArcLen > 1.0f ? FMath::Clamp(Op.Position / ArcLen, 0.0f, 1.0f) : 0.5f;
				const float TopH = W->GetTopHeightAtRatio(Ratio);
				if (Op.ZOffset + Op.Height > TopH + 1.0f)
				{
					AddIssue(TEXT("Error"), TEXT("OpeningExceedsWallTop"), W,
						FString::Printf(TEXT("洞口 #%d 顶部 (%.0f cm) 超出墙顶高度 (%.0f cm)"), i, Op.ZOffset + Op.Height, TopH));
				}
			}
		}
		else if (const AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Actor))
		{
			const FStairParameters& P = S->GetStairParameters();
			const float WalkLen = S->GetEffectiveWalkLength();
			const float SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(P.TotalHeight, FMath::Max(WalkLen, 1.0f)));
			const float RiserH = P.TotalHeight / static_cast<float>(FMath::Max(P.StepCount, 1));
			const float TreadD = WalkLen / static_cast<float>(FMath::Max(P.StepCount, 1));
			if (SlopeDeg > 44.7f || RiserH > 22.0f || TreadD < 20.0f)
			{
				AddIssue(TEXT("Warning"), TEXT("SteepStair"), S,
					FString::Printf(TEXT("楼梯坡度偏陡：%.1f°（踏步高 %.1f cm × 深 %.1f cm）"), SlopeDeg, RiserH, TreadD));
			}

			// 检查悬空起步（高于地面 30cm 且起点下方无楼板）
			if (P.StartPoint.Z > 30.0f)
			{
				bool bHasSupport = false;
				for (const AWorldCreationFloorActor* Fl : AllFloors)
				{
					if (FMath::Abs(Fl->GetFloorParameters().Height - P.StartPoint.Z) < 40.0f &&
						Fl->ContainsPoint2D(FVector2D(P.StartPoint.X, P.StartPoint.Y)))
					{
						bHasSupport = true;
						break;
					}
				}
				if (!bHasSupport)
				{
					AddIssue(TEXT("Warning"), TEXT("FloatingStair"), S,
						FString::Printf(TEXT("楼梯起步点位于 Z=%.0f cm，但下方未检测到承托楼板"), P.StartPoint.Z));
				}
			}
		}
		else if (const AWorldCreationRampActor* R = Cast<AWorldCreationRampActor>(Actor))
		{
			const FRampParameters& P = R->GetRampParameters();
			const float Run = FMath::Max(FVector::Dist2D(P.StartPoint, P.EndPoint), 1.0f);
			const float Rise = FMath::Abs(P.EndHeight - P.StartHeight);
			const float SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(Rise, Run));
			if (SlopeDeg > 44.7f)
			{
				AddIssue(TEXT("Error"), TEXT("UnwalkableRamp"), R,
					FString::Printf(TEXT("坡道坡度 %.1f° 超过角色默认最大可行走坡度 44.7°"), SlopeDeg));
			}
		}
		else if (const AWorldCreationFloorActor* F = Cast<AWorldCreationFloorActor>(Actor))
		{
			if (F->GetVertexCount() < 3)
			{
				AddIssue(TEXT("Error"), TEXT("DegenerateFloor"), F, TEXT("楼板顶点不足 3 个，无法构成有效面片"));
			}
		}
		else if (const AWorldCreationRoofActor* Rf = Cast<AWorldCreationRoofActor>(Actor))
		{
			if (Rf->GetBaseVertices().Num() < 3)
			{
				AddIssue(TEXT("Error"), TEXT("DegenerateRoof"), Rf, TEXT("屋顶轮廓顶点不足 3 个，无法生成屋面"));
			}
		}
	}

	FJsonObjectConverter::UStructToJsonObjectString(Report, OutReportJson, 0, 0);
	return Report;
}

#undef LOCTEXT_NAMESPACE
