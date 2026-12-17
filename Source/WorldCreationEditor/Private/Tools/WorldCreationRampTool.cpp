// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationRampTool.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationMeshBuilder.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "InteractiveToolManager.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "ScopedTransaction.h"
#include "CanvasTypes.h"
#include "CanvasItem.h"

#define LOCTEXT_NAMESPACE "WorldCreationRampTool"

UInteractiveTool* UWorldCreationRampToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UWorldCreationRampTool* NewTool = NewObject<UWorldCreationRampTool>(SceneState.ToolManager);
	NewTool->SetWorld(SceneState.World);
	if (ParentMode) NewTool->SetParentMode(ParentMode);
	return NewTool;
}

UWorldCreationRampToolProperties::UWorldCreationRampToolProperties()
{
	RampWidth = 100;
	StartHeight = 0;
	EndHeight = 100;
	RampMaterial = nullptr;
	bEnableAngleSnap = false;
	SnapAngle = 15;
	bEnableLengthSnap = false;
	SnapLength = 100;
	bShowAnchors = false;
	CurrentLength = 0.0f;
	RampCount = 0;
	StatusText = TEXT("点击设置起点");
}

void UWorldCreationRampTool::SetWorld(UWorld* World)
{
	check(World);
	TargetWorld = World;
}

void UWorldCreationRampTool::SetParentMode(UWorldCreationEditorMode* InMode)
{
	ParentMode = InMode;
}

void UWorldCreationRampTool::RefreshAnchorsFromWorld()
{
	PersistentAnchors.Empty();
	if (TargetWorld && TargetWorld->PersistentLevel)
	{
		for (AActor* Actor : TargetWorld->PersistentLevel->Actors)
		{
			if (Actor && IsValid(Actor) && !Actor->HasAnyFlags(RF_Transient) && !Actor->IsTemporarilyHiddenInEditor())
			{
				if (AWorldCreationWallActor* W = Cast<AWorldCreationWallActor>(Actor))
				{
					const FWallParameters& P = W->GetWallParameters();
					if (!ParentMode || P.FloorLevel == ParentMode->ActiveFloorLevel)
					{
						PersistentAnchors.AddUnique(P.StartPoint);
						PersistentAnchors.AddUnique(P.EndPoint);
					}
				}
				else if (AWorldCreationStairActor* S = Cast<AWorldCreationStairActor>(Actor))
				{
					const FStairParameters& P = S->GetStairParameters();
					if (!ParentMode || P.FloorLevel == ParentMode->ActiveFloorLevel)
					{
						PersistentAnchors.AddUnique(P.StartPoint);
						PersistentAnchors.AddUnique(P.EndPoint);
					}
				}
				else if (AWorldCreationRampActor* R = Cast<AWorldCreationRampActor>(Actor))
				{
					const FRampParameters& P = R->GetRampParameters();
					if (!ParentMode || P.FloorLevel == ParentMode->ActiveFloorLevel)
					{
						PersistentAnchors.AddUnique(P.StartPoint);
						PersistentAnchors.AddUnique(P.EndPoint);
					}
				}
			}
		}
	}
}

void UWorldCreationRampTool::Setup()
{
	UInteractiveTool::Setup();

	UClickDragInputBehavior* ClickDragBehavior = NewObject<UClickDragInputBehavior>();
	ClickDragBehavior->Initialize(this);
	AddInputBehavior(ClickDragBehavior);

	// 悬停行为 - 用于锚点高亮
	ULocalMouseHoverBehavior* HoverBehavior = NewObject<ULocalMouseHoverBehavior>();
	HoverBehavior->Initialize();
	HoverBehavior->BeginHitTestFunc = [this](const FInputDeviceRay& PressPos) -> FInputRayHit
	{
		FVector Temp;
		return FindRayHit(PressPos.WorldRay, Temp);
	};
	HoverBehavior->OnBeginHoverFunc = [this](const FInputDeviceRay& DevicePos)
	{
		FVector HitPos;
		FInputRayHit Hit = FindRayHit(DevicePos.WorldRay, HitPos);
		if (Hit.bHit)
		{
			bHasHighlightedAnchor = false;
			if (Properties->bShowAnchors)
			{
				for (const FVector& AP : PersistentAnchors)
				{
					if (FVector::Dist2D(HitPos, AP) < 50.0f)
					{
						HighlightedAnchor = AP;
						bHasHighlightedAnchor = true;
						break;
					}
				}
			}
		}
	};
	HoverBehavior->OnUpdateHoverFunc = [this](const FInputDeviceRay& DevicePos) -> bool
	{
		FVector HitPos;
		FInputRayHit Hit = FindRayHit(DevicePos.WorldRay, HitPos);
		if (Hit.bHit)
		{
			bHasHighlightedAnchor = false;
			if (Properties->bShowAnchors)
			{
				for (const FVector& AP : PersistentAnchors)
				{
					if (FVector::Dist2D(HitPos, AP) < 50.0f)
					{
						HighlightedAnchor = AP;
						bHasHighlightedAnchor = true;
						break;
					}
				}
			}
			if (bIsDrawing && bDragActive)
			{
				FVector Pos;
				if (Properties->bShowAnchors)
				{
					bool bSnapped = false;
					Pos = SnapToAnchor(HitPos, bSnapped);
					if (!bSnapped) Pos = SnapEndPoint(HitPos);
				}
				else
				{
					Pos = SnapEndPoint(HitPos);
				}
				EndPoint = Pos;
				Properties->CurrentLength = FVector::Dist2D(StartPoint, EndPoint);
			}
		}
		return true;
	};
	HoverBehavior->OnEndHoverFunc = [this]()
	{
		bHasHighlightedAnchor = false;
	};
	AddInputBehavior(HoverBehavior);

	Properties = NewObject<UWorldCreationRampToolProperties>(this, "Ramp Settings");
	AddToolPropertySource(Properties);

	// 从 EditorMode 恢复持久化参数
	if (ParentMode)
	{
		Properties->RampWidth = ParentMode->SavedRampWidth;
		Properties->StartHeight = ParentMode->SavedRampStartHeight;
		Properties->EndHeight = ParentMode->SavedRampEndHeight;
		Properties->RampMaterial = ParentMode->SavedRampMaterial;
		Properties->bEnableAngleSnap = ParentMode->SavedRampEnableAngleSnap;
		Properties->SnapAngle = ParentMode->SavedRampSnapAngle;
		Properties->bEnableLengthSnap = ParentMode->SavedRampEnableLengthSnap;
		Properties->SnapLength = ParentMode->SavedRampSnapLength;
		Properties->bShowAnchors = ParentMode->SavedRampShowAnchors;
	}

	RefreshAnchorsFromWorld();
}

void UWorldCreationRampTool::Shutdown(EToolShutdownType ShutdownType)
{
	bIsDrawing = false;
	bDragActive = false;
	UInteractiveTool::Shutdown(ShutdownType);
}

FInputRayHit UWorldCreationRampTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
	FVector Temp;
	return FindRayHit(PressPos.WorldRay, Temp);
}

void UWorldCreationRampTool::OnClickPress(const FInputDeviceRay& PressPos)
{
	FVector HitPos;
	FInputRayHit HitResult = FindRayHit(PressPos.WorldRay, HitPos);
	if (!HitResult.bHit) return;

	bool bSnapped = false;
	StartPoint = Properties->bShowAnchors ? SnapToAnchor(HitPos, bSnapped) : HitPos;
	EndPoint = StartPoint;
	bIsDrawing = true;
	bDragActive = true;
	Properties->StatusText = TEXT("拖动设置坡道长度");
}

void UWorldCreationRampTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
	if (!bDragActive) return;

	FVector HitPos;
	if (FindRayHit(DragPos.WorldRay, HitPos).bHit)
	{
		FVector Pos;
		if (Properties->bShowAnchors)
		{
			bool bSnapped = false;
			Pos = SnapToAnchor(HitPos, bSnapped);
			if (!bSnapped) Pos = SnapEndPoint(HitPos);
		}
		else
		{
			Pos = SnapEndPoint(HitPos);
		}
		EndPoint = Pos;
		Properties->CurrentLength = FVector::Dist2D(StartPoint, EndPoint);
	}
}

void UWorldCreationRampTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
	if (!bDragActive) return;
	bDragActive = false;

	if (Properties->CurrentLength >= 10.0f)
		SpawnRampActor();

	StopDrawing();
}

void UWorldCreationRampTool::OnTerminateDragSequence()
{
	if (bDragActive)
	{
		bDragActive = false;
		StopDrawing();
	}
}

void UWorldCreationRampTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	if (PropertySet == Properties)
	{
		if (Properties->bShowAnchors) RefreshAnchorsFromWorld();

		// 保存参数到 EditorMode
		if (ParentMode)
		{
			ParentMode->SavedRampWidth = Properties->RampWidth;
			ParentMode->SavedRampStartHeight = Properties->StartHeight;
			ParentMode->SavedRampEndHeight = Properties->EndHeight;
			ParentMode->SavedRampMaterial = Properties->RampMaterial;
			ParentMode->SavedRampEnableAngleSnap = Properties->bEnableAngleSnap;
			ParentMode->SavedRampSnapAngle = Properties->SnapAngle;
			ParentMode->SavedRampEnableLengthSnap = Properties->bEnableLengthSnap;
			ParentMode->SavedRampSnapLength = Properties->SnapLength;
			ParentMode->SavedRampShowAnchors = Properties->bShowAnchors;
			ParentMode->SaveSettingsToConfig();
		}
	}
}

void UWorldCreationRampTool::FitToActiveStoryHeight()
{
	if (!Properties || !ParentMode) return;
	const int32 StoryH = FMath::Clamp(FMath::RoundToInt(ParentMode->StoryHeight), 20, 2000);
	Properties->StartHeight = 0;
	Properties->EndHeight = StoryH;
	ParentMode->SavedRampStartHeight = 0;
	ParentMode->SavedRampEndHeight = StoryH;
	ParentMode->SaveSettingsToConfig();
	Properties->StatusText = FString::Printf(TEXT("坡道已匹配当前层高（0 -> %d cm）"), StoryH);
}

void UWorldCreationRampTool::SpawnRampActor()
{
	if (!TargetWorld) return;

	FScopedTransaction Transaction(LOCTEXT("SpawnRampTransaction", "绘制坡道"));

	FRampParameters Params;
	Params.StartPoint = StartPoint;
	Params.EndPoint = EndPoint;
	Params.Width = static_cast<float>(Properties->RampWidth);
	Params.StartHeight = static_cast<float>(Properties->StartHeight);
	Params.EndHeight = static_cast<float>(Properties->EndHeight);
	Params.RampMaterial = Properties->RampMaterial;
	Params.FloorLevel = ParentMode ? ParentMode->ActiveFloorLevel : 0;

	const FVector Center((StartPoint.X + EndPoint.X) * 0.5f, (StartPoint.Y + EndPoint.Y) * 0.5f, StartPoint.Z);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags = RF_Transactional;

	AWorldCreationRampActor* NewRamp = nullptr;
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		NewRamp = TargetWorld->SpawnActor<AWorldCreationRampActor>(Center, FRotator::ZeroRotator, SpawnParams);
		if (NewRamp)
		{
			NewRamp->Modify();
			NewRamp->SetRampParameters(Params);
			NewRamp->SetActorLabel(FString::Printf(TEXT("Ramp_%d"), SpawnedRamps.Num()));
			if (ParentMode) ParentMode->AssignWorldCreationFolder(NewRamp);
		}
	}
	if (NewRamp)
	{
		UWorldCreationEditorMode::RebuildBuildActorMesh(NewRamp);
		SpawnedRamps.Add(NewRamp);
		Properties->RampCount = SpawnedRamps.Num();

		PersistentAnchors.AddUnique(StartPoint);
		PersistentAnchors.AddUnique(EndPoint);
	}
}

void UWorldCreationRampTool::StopDrawing()
{
	bIsDrawing = false;
	StartPoint = FVector::ZeroVector;
	EndPoint = FVector::ZeroVector;
	Properties->CurrentLength = 0.0f;

	if (SpawnedRamps.Num() > 0)
		Properties->StatusText = FString::Printf(TEXT("已完成（共 %d 段坡道），点击继续绘制"), SpawnedRamps.Num());
	else
		Properties->StatusText = TEXT("点击设置起点");
}

void UWorldCreationRampTool::CancelDrawing()
{
	if (bIsDrawing || bDragActive)
	{
		bDragActive = false;
		StopDrawing();
		Properties->StatusText = TEXT("已取消坡道绘制");
	}
}

FInputRayHit UWorldCreationRampTool::FindRayHit(const FRay& WorldRay, FVector& HitPos)
{
	const float WorkPlaneZ = ParentMode ? ParentMode->GetActiveWorkPlaneZ() : 0.0f;
	const bool bLockWorkPlane = ParentMode ? ParentMode->bLockToWorkPlane : true;

	if (bLockWorkPlane)
	{
		if (FMath::Abs(WorldRay.Direction.Z) > 0.001f)
		{
			const float T = (WorkPlaneZ - WorldRay.Origin.Z) / WorldRay.Direction.Z;
			if (T > 0.0f)
			{
				HitPos = WorldRay.Origin + WorldRay.Direction * T;
				return FInputRayHit(T);
			}
		}
		return FInputRayHit();
	}

	FCollisionObjectQueryParams QueryParams(FCollisionObjectQueryParams::AllObjects);
	FHitResult Result;
	if (TargetWorld->LineTraceSingleByObjectType(Result, WorldRay.Origin, WorldRay.PointAt(999999), QueryParams))
	{
		HitPos = Result.ImpactPoint;
		return FInputRayHit(Result.Distance);
	}

	if (FMath::Abs(WorldRay.Direction.Z) > 0.001f)
	{
		const float T = (WorkPlaneZ - WorldRay.Origin.Z) / WorldRay.Direction.Z;
		if (T > 0.0f)
		{
			HitPos = WorldRay.Origin + WorldRay.Direction * T;
			return FInputRayHit(T);
		}
	}
	return FInputRayHit();
}

FVector UWorldCreationRampTool::SnapEndPoint(const FVector& RawEnd) const
{
	FVector Dir2D = RawEnd - StartPoint;
	float Dist = Dir2D.Size2D();
	if (Dist < 1.0f) return RawEnd;

	if (Properties->bShowAnchors)
	{
		bool bSnapped = false;
		FVector AnchorSnap = SnapToAnchor(RawEnd, bSnapped);
		if (bSnapped) return AnchorSnap;
	}

	float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Dir2D.Y, Dir2D.X));
	if (Properties->bEnableAngleSnap)
	{
		float SnapStep = (float)Properties->SnapAngle;
		float SnappedAng = FMath::RoundToFloat(AngleDeg / SnapStep) * SnapStep;
		if (FMath::Abs(AngleDeg - SnappedAng) <= SnapStep * 0.5f) AngleDeg = SnappedAng;
	}

	float AngleRad = FMath::DegreesToRadians(AngleDeg);
	float FinalDist = Dist;
	if (Properties->bEnableLengthSnap)
	{
		float SnapUnit = (float)Properties->SnapLength;
		FinalDist = FMath::RoundToFloat(Dist / SnapUnit) * SnapUnit;
		if (FinalDist < 1.0f) FinalDist = SnapUnit;
	}

	return StartPoint + FVector(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.0f) * FinalDist;
}

FVector UWorldCreationRampTool::SnapToAnchor(const FVector& RawPos, bool& bOutSnapped) const
{
	bOutSnapped = false;
	float BestDist = 50.0f;
	FVector Best = RawPos;
	for (const FVector& AP : PersistentAnchors)
	{
		float D = FVector::Dist2D(RawPos, AP);
		if (D < BestDist) { BestDist = D; Best = AP; bOutSnapped = true; }
	}
	return Best;
}

void UWorldCreationRampTool::DrawAnchorCross(FPrimitiveDrawInterface* PDI, const FVector& Pos, FColor Col) const
{
	const float S = 15.0f;
	PDI->DrawLine(Pos + FVector( S,  S, 0), Pos + FVector(-S, -S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector( S, -S, 0), Pos + FVector(-S,  S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector( S, 0, 0), Pos + FVector(-S, 0, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(Pos + FVector(0,  S, 0), Pos + FVector(0, -S, 0), Col, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawPoint(Pos, Col, 6.0f, SDPG_Foreground);
}

void UWorldCreationRampTool::Render(IToolsContextRenderAPI* RenderAPI)
{
	if (ParentMode)
	{
		ParentMode->RenderWorkPlaneGrid(RenderAPI);
	}
	FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();

	if (Properties->bShowAnchors && PersistentAnchors.Num() > 0)
	{
		for (const FVector& AP : PersistentAnchors)
			DrawAnchorCross(PDI, AP, FColor::Yellow);

		// 绘制高亮锚点
		if (bHasHighlightedAnchor)
			DrawAnchorCross(PDI, HighlightedAnchor, FColor::Red);
	}

	if (!bIsDrawing) return;

	float Len = FVector::Dist2D(StartPoint, EndPoint);
	if (Len < 1.0f) return;

	FVector Dir = (EndPoint - StartPoint).GetSafeNormal2D();
	FVector Right = FVector::CrossProduct(FVector::UpVector, Dir) * (Properties->RampWidth * 0.5f);
	const float DeltaZ = FMath::Abs(static_cast<float>(Properties->EndHeight - Properties->StartHeight));
	const float SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(DeltaZ, Len));
	const bool bTooSteep = (SlopeDeg > 44.7f);
	const FColor RampColor = bTooSteep ? FColor(255, 70, 70) : FColor(255, 200, 100);

	// 绘制预览线框
	FVector V0 = StartPoint - Right;
	FVector V1 = StartPoint + Right;
	FVector V2 = EndPoint + Right;
	FVector V3 = EndPoint - Right;
	float ZS = (float)Properties->StartHeight;
	float ZE = (float)Properties->EndHeight;

	FVector V4 = V0 + FVector(0, 0, ZS);
	FVector V5 = V1 + FVector(0, 0, ZS);
	FVector V6 = V2 + FVector(0, 0, ZE);
	FVector V7 = V3 + FVector(0, 0, ZE);

	PDI->DrawLine(V4, V5, RampColor, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V5, V6, RampColor, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V6, V7, RampColor, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V7, V4, RampColor, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V4, V5, RampColor, SDPG_Foreground, 2.0f, 0.0f, true);
	PDI->DrawLine(V0, V4, RampColor, SDPG_Foreground, 1.0f, 0.0f, true);
	PDI->DrawLine(V1, V5, RampColor, SDPG_Foreground, 1.0f, 0.0f, true);
	PDI->DrawLine(V2, V6, RampColor, SDPG_Foreground, 1.0f, 0.0f, true);
	PDI->DrawLine(V3, V7, RampColor, SDPG_Foreground, 1.0f, 0.0f, true);
}

void UWorldCreationRampTool::DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI)
{
	if (!bIsDrawing || !Canvas) return;

	const float Len = FVector::Dist2D(StartPoint, EndPoint);
	if (Len < 1.0f) return;

	const float DeltaZ = FMath::Abs(static_cast<float>(Properties->EndHeight - Properties->StartHeight));
	const float SlopeDeg = FMath::RadiansToDegrees(FMath::Atan2(DeltaZ, Len));
	const bool bTooSteep = (SlopeDeg > 44.7f);

	const FString Line1 = FString::Printf(TEXT("水平长: %.0f cm | 坡度: %.1f°%s"),
		Len, SlopeDeg, bTooSteep ? TEXT(" [超过 UE 44.7° 最大可行走坡度!]") : TEXT(" [可正常行走]"));
	const FString Line2 = FString::Printf(TEXT("起始高度: %d cm -> 终止高度: %d cm（高差 %.0f cm）"),
		Properties->StartHeight, Properties->EndHeight, DeltaZ);

	UFont* Fnt = GEngine->GetSmallFont();
	Canvas->DrawShadowedString(20.0f, 60.0f, *Line1, Fnt, bTooSteep ? FLinearColor(1.0f, 0.3f, 0.25f) : FLinearColor(0.45f, 1.0f, 0.55f));
	Canvas->DrawShadowedString(20.0f, 80.0f, *Line2, Fnt, FLinearColor::White);
}

#undef LOCTEXT_NAMESPACE
