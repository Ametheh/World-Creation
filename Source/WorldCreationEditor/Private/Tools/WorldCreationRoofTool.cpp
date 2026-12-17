// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationRoofTool.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationArchitectureSolver.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationMeshBuilder.h"
#include "InteractiveToolManager.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "EngineUtils.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "WorldCreationRoofTool"

UWorldCreationRoofToolProperties::UWorldCreationRoofToolProperties()
{
	DrawMode = EWorldCreationRoofDrawMode::Rectangle;
	RoofType = EWorldCreationRoofType::Gable;
	BaseZ = 300;
	PitchAngle = 30;
	OrientationYaw = 0;
	Overhang = 40;
	RoofThickness = 20;
	ParapetHeight = 100;
	ParapetThickness = 20;
	bAutoFitWalls = true;
	bEnableGridSnap = true;
	GridSize = 10;
	bSnapToWallTops = true;
	SnapAnchorThreshold = 30;
	StatusText = TEXT("点击确定矩形屋顶第一角点（Enter 闭合 / Backspace 回退 / Esc 取消）");
}

UInteractiveTool* UWorldCreationRoofToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UWorldCreationRoofTool* NewTool = NewObject<UWorldCreationRoofTool>(SceneState.ToolManager);
	NewTool->SetWorld(SceneState.World);
	NewTool->SetParentMode(ParentMode);
	return NewTool;
}

void UWorldCreationRoofTool::SetWorld(UWorld* World)
{
	TargetWorld = World;
}

void UWorldCreationRoofTool::SetParentMode(UWorldCreationEditorMode* InMode)
{
	ParentMode = InMode;
}

void UWorldCreationRoofTool::Setup()
{
	UInteractiveTool::Setup();

	Properties = NewObject<UWorldCreationRoofToolProperties>(this);
	AddToolPropertySource(Properties);

	if (ParentMode)
	{
		Properties->DrawMode = static_cast<EWorldCreationRoofDrawMode>(FMath::Clamp(ParentMode->SavedRoofDrawMode, 0, 1));
		Properties->RoofType = ParentMode->SavedRoofType;
		Properties->BaseZ = FMath::RoundToInt(ParentMode->GetActiveWorkPlaneZ() + ParentMode->StoryHeight);
		Properties->PitchAngle = ParentMode->SavedRoofPitchAngle;
		Properties->OrientationYaw = ParentMode->SavedRoofOrientationYaw;
		Properties->Overhang = ParentMode->SavedRoofOverhang;
		Properties->RoofThickness = ParentMode->SavedRoofThickness;
		Properties->ParapetHeight = ParentMode->SavedRoofParapetHeight;
		Properties->ParapetThickness = ParentMode->SavedRoofParapetThickness;
		Properties->RoofMaterial = ParentMode->SavedRoofMaterial;
		Properties->FasciaMaterial = ParentMode->SavedRoofFasciaMaterial;
		Properties->bAutoFitWalls = ParentMode->SavedRoofAutoFitWalls;
		Properties->bEnableGridSnap = ParentMode->SavedFloorGridSnap;
		Properties->GridSize = ParentMode->SavedFloorGridSize;
		Properties->bSnapToWallTops = ParentMode->SavedFloorSnapToWallTops;
		Properties->SnapAnchorThreshold = ParentMode->SavedFloorSnapThreshold;
	}

	RefreshWallTopAnchors();
	UpdateStatusText();

	UClickDragInputBehavior* ClickDragBehavior = NewObject<UClickDragInputBehavior>();
	ClickDragBehavior->Initialize(this);
	AddInputBehavior(ClickDragBehavior);

	ULocalMouseHoverBehavior* HoverBehavior = NewObject<ULocalMouseHoverBehavior>();
	HoverBehavior->Initialize();
	HoverBehavior->BeginHitTestFunc = [this](const FInputDeviceRay& PressPos) -> FInputRayHit
	{
		FVector HitPos;
		return FindRayHit(PressPos.WorldRay, HitPos);
	};
	HoverBehavior->OnUpdateHoverFunc = [this](const FInputDeviceRay& DevicePos) -> bool
	{
		FVector HitPos;
		if (FindRayHit(DevicePos.WorldRay, HitPos).bHit)
		{
			bool bSnapped = false;
			HoverPoint = SnapPoint(HitPos, bSnapped);
			bHasHighlightedAnchor = bSnapped;
			HighlightedAnchor = HoverPoint;
			bHasHoverPoint = true;
			UpdatePreview();
		}
		return true;
	};
	HoverBehavior->OnEndHoverFunc = [this]()
	{
		bHasHoverPoint = false;
		bHasHighlightedAnchor = false;
	};
	AddInputBehavior(HoverBehavior);
}

void UWorldCreationRoofTool::Shutdown(EToolShutdownType ShutdownType)
{
	if (PreviewRoofActor)
	{
		PreviewRoofActor->Destroy();
		PreviewRoofActor = nullptr;
	}
	UInteractiveTool::Shutdown(ShutdownType);
}

void UWorldCreationRoofTool::SyncHeightFromWorkPlane()
{
	if (Properties && ParentMode)
	{
		Properties->BaseZ = FMath::RoundToInt(ParentMode->GetActiveWorkPlaneZ() + ParentMode->StoryHeight);
		RefreshWallTopAnchors();
		UpdatePreview();
	}
}

void UWorldCreationRoofTool::SetDrawMode(EWorldCreationRoofDrawMode NewMode)
{
	if (!Properties) return;
	CancelDrawing();
	Properties->DrawMode = NewMode;
	if (ParentMode)
	{
		ParentMode->SavedRoofDrawMode = static_cast<int32>(NewMode);
		ParentMode->SaveSettingsToConfig();
	}
	UpdateStatusText();
}

EWorldCreationRoofDrawMode UWorldCreationRoofTool::GetDrawMode() const
{
	return Properties ? Properties->DrawMode : EWorldCreationRoofDrawMode::Rectangle;
}

void UWorldCreationRoofTool::SetRoofType(EWorldCreationRoofType NewType)
{
	if (!Properties) return;
	Properties->RoofType = NewType;
	if (ParentMode)
	{
		ParentMode->SavedRoofType = NewType;
		ParentMode->SaveSettingsToConfig();
	}
	UpdatePreview();
	UpdateStatusText();
}

EWorldCreationRoofType UWorldCreationRoofTool::GetRoofType() const
{
	return Properties ? Properties->RoofType : EWorldCreationRoofType::Gable;
}

void UWorldCreationRoofTool::RotateOrientationBy(float DeltaYaw)
{
	if (!Properties) return;
	Properties->OrientationYaw = FMath::RoundToInt(FRotator::NormalizeAxis(static_cast<float>(Properties->OrientationYaw) + DeltaYaw));
	if (ParentMode)
	{
		ParentMode->SavedRoofOrientationYaw = Properties->OrientationYaw;
		ParentMode->SaveSettingsToConfig();
	}
	UpdatePreview();
}

FInputRayHit UWorldCreationRoofTool::FindRayHit(const FRay& WorldRay, FVector& HitPos)
{
	const float PlaneZ = Properties ? static_cast<float>(Properties->BaseZ) : (ParentMode ? ParentMode->GetActiveWorkPlaneZ() + ParentMode->StoryHeight : 300.0f);
	if (FMath::Abs(WorldRay.Direction.Z) > 0.001f)
	{
		const float T = (PlaneZ - WorldRay.Origin.Z) / WorldRay.Direction.Z;
		if (T > 0.0f)
		{
			HitPos = WorldRay.Origin + WorldRay.Direction * T;
			HitPos.Z = PlaneZ;
			return FInputRayHit(T);
		}
	}
	return FInputRayHit();
}

void UWorldCreationRoofTool::RefreshWallTopAnchors()
{
	WallTopAnchors.Reset();
	if (!TargetWorld) return;

	for (TActorIterator<AWorldCreationWallActor> It(TargetWorld); It; ++It)
	{
		AWorldCreationWallActor* W = *It;
		if (!W || !IsValid(W) || W->HasAnyFlags(RF_Transient) || W->IsTemporarilyHiddenInEditor()) continue;
		const FWallParameters& WP = W->GetWallParameters();
		WallTopAnchors.AddUnique(FVector(WP.StartPoint.X, WP.StartPoint.Y, WP.StartPoint.Z + WP.Height));
		WallTopAnchors.AddUnique(FVector(WP.EndPoint.X, WP.EndPoint.Y, WP.EndPoint.Z + WP.EndHeight));
	}
}

FVector UWorldCreationRoofTool::SnapPoint(const FVector& RawPos, bool& bOutSnappedAnchor) const
{
	bOutSnappedAnchor = false;
	FVector Pos = RawPos;
	const float BaseZ = Properties ? static_cast<float>(Properties->BaseZ) : 300.0f;
	Pos.Z = BaseZ;

	if (Properties && Properties->bEnableGridSnap && Properties->GridSize > 0)
	{
		const float Grid = static_cast<float>(Properties->GridSize);
		Pos.X = FMath::RoundToFloat(Pos.X / Grid) * Grid;
		Pos.Y = FMath::RoundToFloat(Pos.Y / Grid) * Grid;
	}

	if (Properties && Properties->bSnapToWallTops && WallTopAnchors.Num() > 0)
	{
		const float Thresh = static_cast<float>(Properties->SnapAnchorThreshold);
		float BestDist = Thresh;
		FVector BestPt = Pos;
		for (const FVector& Anchor : WallTopAnchors)
		{
			const float Dist2D = FVector::Dist2D(Pos, Anchor);
			if (Dist2D < BestDist)
			{
				BestDist = Dist2D;
				BestPt = Anchor;
				bOutSnappedAnchor = true;
			}
		}
		if (bOutSnappedAnchor)
		{
			return BestPt;
		}
	}
	return Pos;
}

FInputRayHit UWorldCreationRoofTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
	FVector HitPos;
	return FindRayHit(PressPos.WorldRay, HitPos);
}

void UWorldCreationRoofTool::OnClickPress(const FInputDeviceRay& PressPos)
{
	if (!Properties) return;

	FVector HitPos;
	if (!FindRayHit(PressPos.WorldRay, HitPos).bHit) return;

	RefreshWallTopAnchors();
	bool bSnapped = false;
	FVector Pt = SnapPoint(HitPos, bSnapped);
	if (bSnapped)
	{
		Properties->BaseZ = FMath::RoundToInt(Pt.Z);
	}
	else
	{
		Pt.Z = static_cast<float>(Properties->BaseZ);
	}

	if (Properties->DrawMode == EWorldCreationRoofDrawMode::Rectangle)
	{
		if (!bHasRectStart)
		{
			RectStartPoint = Pt;
			bHasRectStart = true;
			UpdatePreview();
			UpdateStatusText();
		}
		else
		{
			const float DX = FMath::Abs(Pt.X - RectStartPoint.X);
			const float DY = FMath::Abs(Pt.Y - RectStartPoint.Y);
			if (DX > 15.0f && DY > 15.0f)
			{
				const float Z = static_cast<float>(Properties->BaseZ);
				const float MinX = FMath::Min(RectStartPoint.X, Pt.X);
				const float MaxX = FMath::Max(RectStartPoint.X, Pt.X);
				const float MinY = FMath::Min(RectStartPoint.Y, Pt.Y);
				const float MaxY = FMath::Max(RectStartPoint.Y, Pt.Y);
				TArray<FVector> RectVerts = {
					FVector(MinX, MinY, Z),
					FVector(MaxX, MinY, Z),
					FVector(MaxX, MaxY, Z),
					FVector(MinX, MaxY, Z)
				};
				// 若用户未手动设定角度，按长边方向设定屋脊朝向
				const float AutoYaw = (Properties->OrientationYaw == 0 && DY > DX) ? 90.0f : static_cast<float>(Properties->OrientationYaw);
				SpawnRoofFromVertices(RectVerts, AutoYaw);
			}
			bHasRectStart = false;
			if (PreviewRoofActor)
			{
				PreviewRoofActor->Destroy();
				PreviewRoofActor = nullptr;
			}
			UpdateStatusText();
		}
	}
	else
	{
		// 多边形模式
		if (PolygonVertices.Num() >= 3 && FVector::Dist2D(Pt, PolygonVertices[0]) < 25.0f)
		{
			TriggerClosePolygon();
			return;
		}
		PolygonVertices.Add(Pt);
		UpdatePreview();
		UpdateStatusText();
	}
}

void UWorldCreationRoofTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
}

void UWorldCreationRoofTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
}

FRoofParameters UWorldCreationRoofTool::BuildRoofParamsFromProperties(float OverrideYaw) const
{
	FRoofParameters P;
	if (!Properties) return P;
	P.RoofType = Properties->RoofType;
	P.BaseZ = static_cast<float>(Properties->BaseZ);
	P.PitchAngle = static_cast<float>(Properties->PitchAngle);
	P.OrientationYaw = (OverrideYaw > -1e10f) ? OverrideYaw : static_cast<float>(Properties->OrientationYaw);
	P.Overhang = static_cast<float>(Properties->Overhang);
	P.RoofThickness = static_cast<float>(Properties->RoofThickness);
	P.ParapetHeight = static_cast<float>(Properties->ParapetHeight);
	P.ParapetThickness = static_cast<float>(Properties->ParapetThickness);
	P.RoofMaterial = Properties->RoofMaterial;
	P.FasciaMaterial = Properties->FasciaMaterial;
	P.FloorLevel = ParentMode ? ParentMode->ActiveFloorLevel : 0;
	return P;
}

TArray<FVector> UWorldCreationRoofTool::BuildCurrentPreviewVertices() const
{
	TArray<FVector> Verts;
	if (!Properties) return Verts;
	const float Z = static_cast<float>(Properties->BaseZ);

	if (Properties->DrawMode == EWorldCreationRoofDrawMode::Rectangle)
	{
		if (bHasRectStart && bHasHoverPoint)
		{
			const float MinX = FMath::Min(RectStartPoint.X, HoverPoint.X);
			const float MaxX = FMath::Max(RectStartPoint.X, HoverPoint.X);
			const float MinY = FMath::Min(RectStartPoint.Y, HoverPoint.Y);
			const float MaxY = FMath::Max(RectStartPoint.Y, HoverPoint.Y);
			if (MaxX - MinX > 10.0f && MaxY - MinY > 10.0f)
			{
				Verts = {
					FVector(MinX, MinY, Z),
					FVector(MaxX, MinY, Z),
					FVector(MaxX, MaxY, Z),
					FVector(MinX, MaxY, Z)
				};
			}
		}
	}
	else
	{
		Verts = PolygonVertices;
		if (bHasHoverPoint && PolygonVertices.Num() >= 2)
		{
			Verts.Add(FVector(HoverPoint.X, HoverPoint.Y, Z));
		}
	}
	return Verts;
}

void UWorldCreationRoofTool::UpdatePreview()
{
	if (!TargetWorld || !Properties) return;

	const TArray<FVector> PreviewVerts = BuildCurrentPreviewVertices();
	if (PreviewVerts.Num() < 3)
	{
		if (PreviewRoofActor)
		{
			PreviewRoofActor->Destroy();
			PreviewRoofActor = nullptr;
		}
		return;
	}

	if (!PreviewRoofActor)
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		FActorSpawnParameters SpawnParams;
		SpawnParams.bAllowDuringConstructionScript = true;
		SpawnParams.ObjectFlags = RF_Transient;
		PreviewRoofActor = TargetWorld->SpawnActor<AWorldCreationRoofActor>(AWorldCreationRoofActor::StaticClass(), FTransform::Identity, SpawnParams);
		if (PreviewRoofActor)
		{
			PreviewRoofActor->SetCreateCollision(false);
			PreviewRoofActor->SetActorLabel(TEXT("PreviewRoof"));
		}
	}

	if (PreviewRoofActor)
	{
		float AutoYaw = static_cast<float>(Properties->OrientationYaw);
		if (Properties->DrawMode == EWorldCreationRoofDrawMode::Rectangle && bHasRectStart && bHasHoverPoint && Properties->OrientationYaw == 0)
		{
			if (FMath::Abs(HoverPoint.Y - RectStartPoint.Y) > FMath::Abs(HoverPoint.X - RectStartPoint.X))
			{
				AutoYaw = 90.0f;
			}
		}
		PreviewRoofActor->SetRoofGeometry(BuildRoofParamsFromProperties(AutoYaw), PreviewVerts);
	}
}

void UWorldCreationRoofTool::SpawnRoofFromVertices(const TArray<FVector>& Verts, float AutoYaw)
{
	if (!TargetWorld || Verts.Num() < 3) return;

	FScopedTransaction Transaction(LOCTEXT("SpawnRoofTx", "绘制屋顶"));

	FVector Centroid = FVector::ZeroVector;
	for (const FVector& V : Verts) Centroid += V;
	Centroid /= static_cast<float>(Verts.Num());
	Centroid.Z = static_cast<float>(Properties->BaseZ);

	FActorSpawnParameters SpawnParams;
	SpawnParams.bAllowDuringConstructionScript = true;
	SpawnParams.ObjectFlags = RF_Transactional;
	AWorldCreationRoofActor* Roof = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		Roof = TargetWorld->SpawnActor<AWorldCreationRoofActor>(
			AWorldCreationRoofActor::StaticClass(), FTransform(Centroid), SpawnParams);
		if (Roof)
		{
			Roof->Modify();
			Roof->SetRoofGeometry(BuildRoofParamsFromProperties(AutoYaw), Verts);
			Roof->SetActorLabel(FString::Printf(TEXT("Roof_%s"), ParentMode ? *ParentMode->GetActiveFloorDisplayName() : TEXT("1F")));
		}
	}

	if (Roof)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(Roof);
		if (ParentMode)
		{
			ParentMode->AssignWorldCreationFolder(Roof);
		}

		if (Properties->bAutoFitWalls)
		{
			FString FitMsg;
			FWorldCreationArchitectureSolver::FitWallsToRoof(TargetWorld, Roof, false, &FitMsg);
			Properties->StatusText = FitMsg.IsEmpty() ? TEXT("屋顶已生成并自动贴合墙体") : FitMsg;
		}
		else
		{
			Properties->StatusText = TEXT("屋顶已生成");
		}
	}
}

void UWorldCreationRoofTool::TriggerClosePolygon()
{
	if (!Properties || Properties->DrawMode != EWorldCreationRoofDrawMode::Polygon) return;
	if (PolygonVertices.Num() < 3) return;

	SpawnRoofFromVertices(PolygonVertices, static_cast<float>(Properties->OrientationYaw));
	PolygonVertices.Empty();
	if (PreviewRoofActor)
	{
		PreviewRoofActor->Destroy();
		PreviewRoofActor = nullptr;
	}
	UpdateStatusText();
}

void UWorldCreationRoofTool::RemoveLastVertex()
{
	if (!Properties) return;
	if (Properties->DrawMode == EWorldCreationRoofDrawMode::Rectangle)
	{
		bHasRectStart = false;
	}
	else if (PolygonVertices.Num() > 0)
	{
		PolygonVertices.Pop();
	}
	UpdatePreview();
	UpdateStatusText();
}

void UWorldCreationRoofTool::CancelDrawing()
{
	bHasRectStart = false;
	PolygonVertices.Empty();
	if (PreviewRoofActor)
	{
		PreviewRoofActor->Destroy();
		PreviewRoofActor = nullptr;
	}
	UpdateStatusText();
}

void UWorldCreationRoofTool::GenerateRoofsFromClosedWalls()
{
	if (!TargetWorld || !Properties || !ParentMode) return;

	FString Status;
	const FRoofParameters Template = BuildRoofParamsFromProperties();
	TArray<AWorldCreationRoofActor*> Spawned = FWorldCreationArchitectureSolver::GenerateRoofsFromClosedWalls(
		TargetWorld,
		ParentMode->ActiveFloorLevel,
		ParentMode->GetActiveWorkPlaneZ(),
		Template,
		Properties->bAutoFitWalls,
		nullptr,
		&Status);

	for (AWorldCreationRoofActor* R : Spawned)
	{
		ParentMode->AssignWorldCreationFolder(R);
	}
	Properties->StatusText = Status;
}

void UWorldCreationRoofTool::FitWallsToActiveFloorRoofs()
{
	if (!TargetWorld || !Properties || !ParentMode) return;

	FScopedTransaction Transaction(LOCTEXT("FitActiveFloorWallsToRoofs", "贴合本层墙体至屋顶"));
	int32 TotalFitted = 0;
	int32 RoofCount = 0;
	for (TActorIterator<AWorldCreationRoofActor> It(TargetWorld); It; ++It)
	{
		AWorldCreationRoofActor* Roof = *It;
		if (!Roof || !IsValid(Roof) || Roof->HasAnyFlags(RF_Transient)) continue;
		if (Roof->GetFloorLevel() != ParentMode->ActiveFloorLevel) continue;
		++RoofCount;
		TotalFitted += FWorldCreationArchitectureSolver::FitWallsToRoof(TargetWorld, Roof, false, nullptr);
	}
	Properties->StatusText = FString::Printf(TEXT("已处理 %d 个屋顶，贴合 %d 面山墙/斜顶墙"), RoofCount, TotalFitted);
}

void UWorldCreationRoofTool::UpdateStatusText()
{
	if (!Properties) return;
	if (Properties->DrawMode == EWorldCreationRoofDrawMode::Rectangle)
	{
		Properties->StatusText = bHasRectStart
			? TEXT("移动鼠标并点击确定对角点生成屋顶（Esc 取消）")
			: TEXT("矩形模式：点击放置屋顶第一角点，或点下方「闭合墙体一键生屋顶」");
	}
	else
	{
		if (PolygonVertices.Num() == 0)
			Properties->StatusText = TEXT("多边形模式：依次点击屋顶轮廓顶点（至少 3 点，Enter 闭合）");
		else if (PolygonVertices.Num() < 3)
			Properties->StatusText = FString::Printf(TEXT("已放置 %d 个顶点，继续点击添加顶点"), PolygonVertices.Num());
		else
			Properties->StatusText = FString::Printf(TEXT("已放置 %d 个顶点 — 点击首点附近或按 Enter 闭合生成屋顶"), PolygonVertices.Num());
	}
}

void UWorldCreationRoofTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	if (ParentMode && Properties)
	{
		ParentMode->SavedRoofDrawMode = static_cast<int32>(Properties->DrawMode);
		ParentMode->SavedRoofType = Properties->RoofType;
		ParentMode->SavedRoofPitchAngle = Properties->PitchAngle;
		ParentMode->SavedRoofOrientationYaw = Properties->OrientationYaw;
		ParentMode->SavedRoofOverhang = Properties->Overhang;
		ParentMode->SavedRoofThickness = Properties->RoofThickness;
		ParentMode->SavedRoofParapetHeight = Properties->ParapetHeight;
		ParentMode->SavedRoofParapetThickness = Properties->ParapetThickness;
		ParentMode->SavedRoofMaterial = Properties->RoofMaterial;
		ParentMode->SavedRoofFasciaMaterial = Properties->FasciaMaterial;
		ParentMode->SavedRoofAutoFitWalls = Properties->bAutoFitWalls;
		ParentMode->SaveSettingsToConfig();
	}
	UpdatePreview();
	UpdateStatusText();
}

void UWorldCreationRoofTool::Render(IToolsContextRenderAPI* RenderAPI)
{
	if (!RenderAPI) return;
	if (ParentMode)
	{
		ParentMode->RenderWorkPlaneGrid(RenderAPI);
	}

	FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();
	if (!PDI) return;

	// 绘制轮廓线框
	const TArray<FVector> Verts = BuildCurrentPreviewVertices();
	if (Verts.Num() >= 2)
	{
		const FLinearColor OutlineColor(1.0f, 0.55f, 0.1f, 1.0f);
		for (int32 i = 0; i < Verts.Num(); ++i)
		{
			const int32 Next = (i + 1) % Verts.Num();
			if (Properties->DrawMode == EWorldCreationRoofDrawMode::Polygon && i == Verts.Num() - 1 && Verts.Num() < 3)
			{
				continue;
			}
			PDI->DrawLine(Verts[i], Verts[Next], OutlineColor, SDPG_Foreground, 2.5f);
		}
	}

	// 绘制预览屋脊线
	if (PreviewRoofActor)
	{
		FVector RidgeA, RidgeB;
		if (PreviewRoofActor->GetRidgeSegmentWorld(RidgeA, RidgeB))
		{
			PDI->DrawLine(RidgeA, RidgeB, FLinearColor(0.1f, 0.9f, 1.0f, 1.0f), SDPG_Foreground, 3.0f);
		}
	}

	// 高亮吸附墙顶锚点
	if (bHasHighlightedAnchor)
	{
		PDI->DrawPoint(HighlightedAnchor, FLinearColor::Green, 12.0f, SDPG_Foreground);
	}
}

void UWorldCreationRoofTool::DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI)
{
	if (!Canvas || !RenderAPI || !Properties) return;
	const FSceneView* View = RenderAPI->GetSceneView();
	if (!View || !GEngine || !GEngine->GetSmallFont()) return;

	const TArray<FVector> Verts = BuildCurrentPreviewVertices();
	if (Verts.Num() < 3) return;

	FVector Center = FVector::ZeroVector;
	for (const FVector& V : Verts) Center += V;
	Center /= static_cast<float>(Verts.Num());

	FVector2D ScreenPos;
	if (View->WorldToPixel(Center, ScreenPos))
	{
		const float RidgeH = PreviewRoofActor ? PreviewRoofActor->GetEffectiveRidgeHeight() : 0.0f;
		const FString Label = (Properties->RoofType == EWorldCreationRoofType::FlatParapet)
			? FString::Printf(TEXT("平顶女儿墙 | 女儿墙高 %d cm | 基准 Z=%d cm"), Properties->ParapetHeight, Properties->BaseZ)
			: FString::Printf(TEXT("坡度 %d° | 脊高 %.0f cm | 挑檐 %d cm"), Properties->PitchAngle, RidgeH, Properties->Overhang);

		FCanvasTextItem TextItem(ScreenPos + FVector2D(12.0f, -18.0f), FText::FromString(Label), GEngine->GetSmallFont(), FLinearColor(1.0f, 0.85f, 0.25f, 1.0f));
		TextItem.EnableShadow(FLinearColor::Black);
		Canvas->DrawItem(TextItem);
	}
}

#undef LOCTEXT_NAMESPACE
