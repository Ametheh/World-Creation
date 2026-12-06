// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationReferenceTool.h"
#include "WorldCreationEditorMode.h"
#include "InteractiveToolManager.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"
#include "Framework/Application/SlateApplication.h"
#include "SceneManagement.h"
#include "CanvasTypes.h"

// ===== Properties =====

UWorldCreationReferenceToolProperties::UWorldCreationReferenceToolProperties()
{
	bShowReferenceImage = false;
	ReferenceImageScale = 500;
	ReferenceImageOpacity = 100;
	ReferenceImageOffsetX = 0;
	ReferenceImageOffsetY = 0;
	ReferenceImageYaw = 0.0f;
	ReferenceImageHeight = 0;
	CalibrationTargetCm = 300;
	StatusText = TEXT("可导入平面图、按楼层自动切换，或点击「两点校准比例尺」精准定标");
}

// ===== Builder =====

UInteractiveTool* UWorldCreationReferenceToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UWorldCreationReferenceTool* NewTool = NewObject<UWorldCreationReferenceTool>(SceneState.ToolManager);
	NewTool->SetWorld(SceneState.World);
	NewTool->SetParentMode(ParentMode);
	return NewTool;
}

// ===== Tool =====

void UWorldCreationReferenceTool::SetWorld(UWorld* World)
{
	TargetWorld = World;
}

void UWorldCreationReferenceTool::SetParentMode(UWorldCreationEditorMode* InMode)
{
	ParentMode = InMode;
}

bool UWorldCreationReferenceTool::RaycastReferencePlane(const FRay& WorldRay, FVector& OutHitPos) const
{
	const float PlaneZ = Properties ? static_cast<float>(Properties->ReferenceImageHeight) : 0.0f;
	if (FMath::Abs(WorldRay.Direction.Z) > 0.001f)
	{
		const float T = (PlaneZ - WorldRay.Origin.Z) / WorldRay.Direction.Z;
		if (T > 0.0f)
		{
			OutHitPos = WorldRay.Origin + WorldRay.Direction * T;
			OutHitPos.Z = PlaneZ;
			return true;
		}
	}
	return false;
}

void UWorldCreationReferenceTool::Setup()
{
	USingleClickTool::Setup();

	ULocalMouseHoverBehavior* HoverBehavior = NewObject<ULocalMouseHoverBehavior>();
	HoverBehavior->Initialize();
	HoverBehavior->BeginHitTestFunc = [this](const FInputDeviceRay& DevicePos) -> FInputRayHit
	{
		FVector Temp;
		return (CalibrationStep > 0 && RaycastReferencePlane(DevicePos.WorldRay, Temp)) ? FInputRayHit(0.0f) : FInputRayHit();
	};
	HoverBehavior->OnBeginHoverFunc = [this](const FInputDeviceRay& DevicePos)
	{
		bHasCalibrationHover = RaycastReferencePlane(DevicePos.WorldRay, CalibrationHoverPos);
	};
	HoverBehavior->OnUpdateHoverFunc = [this](const FInputDeviceRay& DevicePos) -> bool
	{
		bHasCalibrationHover = RaycastReferencePlane(DevicePos.WorldRay, CalibrationHoverPos);
		return true;
	};
	HoverBehavior->OnEndHoverFunc = [this]()
	{
		bHasCalibrationHover = false;
	};
	AddInputBehavior(HoverBehavior);

	Properties = NewObject<UWorldCreationReferenceToolProperties>(this);
	AddToolPropertySource(Properties);

	ReferenceImageActor = FindExistingActor();
	CalibrationStep = 0;
	bHasCalibrationHover = false;

	SyncActiveFloorBinding();
}

void UWorldCreationReferenceTool::Shutdown(EToolShutdownType ShutdownType)
{
	CalibrationStep = 0;
	bHasCalibrationHover = false;
	ApplyPersistentSettings();
	USingleClickTool::Shutdown(ShutdownType);
}

void UWorldCreationReferenceTool::SyncActiveFloorBinding()
{
	if (!ParentMode || !Properties) return;

	const int32 ActiveFloor = ParentMode->ActiveFloorLevel;
	const float WorkZ = ParentMode->GetActiveWorkPlaneZ();

	if (const FWorldCreationFloorPlanBinding* Binding = ParentMode->ReferenceFloorBindings.Find(ActiveFloor))
	{
		Properties->bShowReferenceImage = Binding->bShowImage;
		Properties->ReferenceImageScale = FMath::Max(Binding->ScaleCm, 10);
		Properties->ReferenceImageOpacity = FMath::Clamp(Binding->Opacity, 0, 100);
		Properties->ReferenceImageOffsetX = Binding->OffsetX;
		Properties->ReferenceImageOffsetY = Binding->OffsetY;
		Properties->ReferenceImageYaw = Binding->Yaw;
		Properties->ReferenceImageHeight = FMath::RoundToInt(WorkZ) + Binding->ZOffset;
		ParentMode->SavedReferenceImagePath = Binding->ImagePath;

		if (Binding->bShowImage && !Binding->ImagePath.IsEmpty())
		{
			if (!ReferenceImageActor || ReferenceImageActor->GetLoadedFilePath() != Binding->ImagePath)
			{
				LoadReferenceImageFromPath(Binding->ImagePath);
			}
			else
			{
				UpdateReferenceImage();
				ReferenceImageActor->SetOpacity(static_cast<float>(Properties->ReferenceImageOpacity) / 100.0f);
			}
		}
		else
		{
			DestroyReferenceImage();
		}
		Properties->StatusText = FString::Printf(TEXT("已切换至 %s 参考图绑定"), *ParentMode->GetActiveFloorDisplayName());
	}
	else
	{
		// 回退到全局记忆或无绑定状态
		Properties->bShowReferenceImage = ParentMode->SavedShowReferenceImage;
		Properties->ReferenceImageScale = ParentMode->SavedReferenceImageScale;
		Properties->ReferenceImageOpacity = ParentMode->SavedReferenceImageOpacity;
		Properties->ReferenceImageOffsetX = ParentMode->SavedReferenceImageOffsetX;
		Properties->ReferenceImageOffsetY = ParentMode->SavedReferenceImageOffsetY;
		Properties->ReferenceImageYaw = ParentMode->SavedReferenceImageYaw;
		Properties->ReferenceImageHeight = FMath::RoundToInt(WorkZ) + 1;

		if (Properties->bShowReferenceImage && !ReferenceImageActor && !ParentMode->SavedReferenceImagePath.IsEmpty())
		{
			LoadReferenceImageFromPath(ParentMode->SavedReferenceImagePath);
		}
		else if (ReferenceImageActor)
		{
			UpdateReferenceImage();
		}
	}
}

void UWorldCreationReferenceTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	if (!Property) return;

	FName PropName = Property->GetFName();

	if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationReferenceToolProperties, bShowReferenceImage))
	{
		if (Properties->bShowReferenceImage)
		{
			if (!ReferenceImageActor && ParentMode && !ParentMode->SavedReferenceImagePath.IsEmpty())
			{
				LoadReferenceImageFromPath(ParentMode->SavedReferenceImagePath);
			}
		}
		else
		{
			DestroyReferenceImage();
		}
	}
	else if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationReferenceToolProperties, ReferenceImageScale) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationReferenceToolProperties, ReferenceImageOffsetX) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationReferenceToolProperties, ReferenceImageOffsetY) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationReferenceToolProperties, ReferenceImageYaw) ||
		PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationReferenceToolProperties, ReferenceImageHeight))
	{
		UpdateReferenceImage();
	}
	else if (PropName == GET_MEMBER_NAME_CHECKED(UWorldCreationReferenceToolProperties, ReferenceImageOpacity))
	{
		if (ReferenceImageActor)
			ReferenceImageActor->SetOpacity(static_cast<float>(Properties->ReferenceImageOpacity) / 100.0f);
	}

	ApplyPersistentSettings();
}

void UWorldCreationReferenceTool::ApplyPersistentSettings()
{
	if (!ParentMode || !Properties) return;

	ParentMode->SavedShowReferenceImage = Properties->bShowReferenceImage;
	ParentMode->SavedReferenceImageScale = Properties->ReferenceImageScale;
	ParentMode->SavedReferenceImageOpacity = Properties->ReferenceImageOpacity;
	ParentMode->SavedReferenceImageOffsetX = Properties->ReferenceImageOffsetX;
	ParentMode->SavedReferenceImageOffsetY = Properties->ReferenceImageOffsetY;
	ParentMode->SavedReferenceImageYaw = Properties->ReferenceImageYaw;
	ParentMode->SavedReferenceImageHeight = Properties->ReferenceImageHeight;

	if (!ParentMode->SavedReferenceImagePath.IsEmpty())
	{
		FWorldCreationFloorPlanBinding& Binding = ParentMode->ReferenceFloorBindings.FindOrAdd(ParentMode->ActiveFloorLevel);
		Binding.ImagePath = ParentMode->SavedReferenceImagePath;
		Binding.bShowImage = Properties->bShowReferenceImage;
		Binding.ScaleCm = Properties->ReferenceImageScale;
		Binding.Opacity = Properties->ReferenceImageOpacity;
		Binding.OffsetX = Properties->ReferenceImageOffsetX;
		Binding.OffsetY = Properties->ReferenceImageOffsetY;
		Binding.Yaw = Properties->ReferenceImageYaw;
		Binding.ZOffset = Properties->ReferenceImageHeight - FMath::RoundToInt(ParentMode->GetActiveWorkPlaneZ());
	}

	ParentMode->SaveSettingsToConfig();
}

void UWorldCreationReferenceTool::RotateBy(float DeltaDegrees)
{
	if (!Properties) return;
	float NewYaw = FMath::Fmod(Properties->ReferenceImageYaw + DeltaDegrees, 360.0f);
	if (NewYaw > 180.0f) NewYaw -= 360.0f;
	if (NewYaw < -180.0f) NewYaw += 360.0f;
	Properties->ReferenceImageYaw = NewYaw;
	UpdateReferenceImage();
	ApplyPersistentSettings();
	Properties->StatusText = FString::Printf(TEXT("参考图旋转角：%.0f°"), NewYaw);
}

void UWorldCreationReferenceTool::BeginTwoPointCalibration()
{
	if (!ReferenceImageActor || !Properties)
	{
		if (Properties) Properties->StatusText = TEXT("请先导入一张参考平面图再进行两点比例尺校准");
		return;
	}
	CalibrationStep = 1;
	bHasCalibrationHover = false;
	Properties->StatusText = FString::Printf(TEXT("校准步骤 1/2：在参考图上点击已知长度线段的起点（目标长度 %d cm）"), Properties->CalibrationTargetCm);
}

void UWorldCreationReferenceTool::CancelCalibration()
{
	CalibrationStep = 0;
	bHasCalibrationHover = false;
	if (Properties)
	{
		Properties->StatusText = TEXT("已取消两点比例尺校准");
	}
}

FInputRayHit UWorldCreationReferenceTool::IsHitByClick(const FInputDeviceRay& ClickPos)
{
	if (CalibrationStep > 0)
	{
		FVector HitPos;
		if (RaycastReferencePlane(ClickPos.WorldRay, HitPos))
		{
			return FInputRayHit(0.0f);
		}
	}
	return USingleClickTool::IsHitByClick(ClickPos);
}

void UWorldCreationReferenceTool::OnClicked(const FInputDeviceRay& ClickPos)
{
	if (CalibrationStep <= 0 || !Properties) return;

	FVector HitPos;
	if (!RaycastReferencePlane(ClickPos.WorldRay, HitPos)) return;

	if (CalibrationStep == 1)
	{
		CalibrationPointA = HitPos;
		CalibrationHoverPos = HitPos;
		bHasCalibrationHover = true;
		CalibrationStep = 2;
		Properties->StatusText = FString::Printf(TEXT("校准步骤 2/2：点击线段终点（将自动按目标 %d cm 反算参考图精确比例）"), Properties->CalibrationTargetCm);
	}
	else if (CalibrationStep == 2)
	{
		const float MeasuredDist = FVector::Dist2D(CalibrationPointA, HitPos);
		CalibrationStep = 0;
		bHasCalibrationHover = false;

		if (MeasuredDist < 1.0f)
		{
			Properties->StatusText = TEXT("两点距离过近，校准已取消");
			return;
		}

		const float TargetCm = static_cast<float>(FMath::Max(Properties->CalibrationTargetCm, 10));
		const float Ratio = TargetCm / MeasuredDist;
		const int32 NewScale = FMath::Clamp(FMath::RoundToInt(static_cast<float>(Properties->ReferenceImageScale) * Ratio), 10, 50000);
		Properties->ReferenceImageScale = NewScale;
		UpdateReferenceImage();
		ApplyPersistentSettings();
		Properties->StatusText = FString::Printf(TEXT("比例尺校准完成！实测 %.1f cm -> 目标 %.0f cm，参考图尺寸已更新为 %d cm"),
			MeasuredDist, TargetCm, NewScale);
	}
}

void UWorldCreationReferenceTool::Render(IToolsContextRenderAPI* RenderAPI)
{
	if (ParentMode)
	{
		ParentMode->RenderWorkPlaneGrid(RenderAPI);
	}
	if (CalibrationStep <= 0 || !RenderAPI) return;

	FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();
	if (!PDI) return;

	const FColor CalibCol(0, 255, 160);
	if (CalibrationStep == 2)
	{
		PDI->DrawPoint(CalibrationPointA, CalibCol, 12.0f, SDPG_Foreground);
		if (bHasCalibrationHover)
		{
			PDI->DrawLine(CalibrationPointA, CalibrationHoverPos, CalibCol, SDPG_Foreground, 3.0f, 0.0f, true);
			PDI->DrawPoint(CalibrationHoverPos, FColor::Yellow, 10.0f, SDPG_Foreground);
		}
	}
	else if (CalibrationStep == 1 && bHasCalibrationHover)
	{
		PDI->DrawPoint(CalibrationHoverPos, CalibCol, 10.0f, SDPG_Foreground);
	}
}

void UWorldCreationReferenceTool::DrawHUD(FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI)
{
	if (!Canvas || CalibrationStep <= 0 || !Properties) return;
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	if (!Font) return;

	if (CalibrationStep == 1)
	{
		Canvas->DrawShadowedString(20.0f, 60.0f,
			*FString::Printf(TEXT("两点比例尺校准 [1/2]：点击起点（目标长度: %d cm，按 Esc 取消）"), Properties->CalibrationTargetCm),
			Font, FLinearColor(0.2f, 1.0f, 0.7f));
	}
	else if (CalibrationStep == 2 && bHasCalibrationHover)
	{
		const float Dist = FVector::Dist2D(CalibrationPointA, CalibrationHoverPos);
		Canvas->DrawShadowedString(20.0f, 60.0f,
			*FString::Printf(TEXT("两点比例尺校准 [2/2]：当前图上测量 %.1f cm -> 校准目标 %d cm（点击完成）"), Dist, Properties->CalibrationTargetCm),
			Font, FLinearColor(0.2f, 1.0f, 0.7f));
	}
}

void UWorldCreationReferenceTool::LoadReferenceImage()
{
	if (!TargetWorld) return;

	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform) return;

	TArray<FString> OutFiles;
	bool bOpened = DesktopPlatform->OpenFileDialog(
		FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr),
		TEXT("选择参考平面图"),
		TEXT(""),
		TEXT(""),
		TEXT("图片文件 (*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.exr)|*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.exr|所有文件 (*.*)|*.*"),
		EFileDialogFlags::None,
		OutFiles
	);

	if (!bOpened || OutFiles.Num() == 0) return;

	LoadReferenceImageFromPath(OutFiles[0]);
}

void UWorldCreationReferenceTool::LoadReferenceImageFromPath(const FString& FilePath)
{
	if (!TargetWorld || FilePath.IsEmpty()) return;

	DestroyReferenceImage();

	FActorSpawnParameters SpawnParams;
	SpawnParams.bAllowDuringConstructionScript = true;
	SpawnParams.ObjectFlags = RF_Transient;
	ReferenceImageActor = TargetWorld->SpawnActor<AWorldCreationFloorPlanActor>(
		AWorldCreationFloorPlanActor::StaticClass(), FTransform::Identity, SpawnParams);

	if (!ReferenceImageActor) return;

	ReferenceImageActor->SetActorLabel(TEXT("FloorPlanRef"));

	if (!ReferenceImageActor->LoadImage(FilePath))
	{
		ReferenceImageActor->Destroy();
		ReferenceImageActor = nullptr;
		return;
	}

	if (ParentMode)
	{
		ParentMode->SavedReferenceImagePath = FilePath;
		Properties->ReferenceImageHeight = FMath::RoundToInt(ParentMode->GetActiveWorkPlaneZ()) + 1;
	}

	Properties->bShowReferenceImage = true;
	UpdateReferenceImage();
	ReferenceImageActor->SetOpacity(static_cast<float>(Properties->ReferenceImageOpacity) / 100.0f);
	ApplyPersistentSettings();
	Properties->StatusText = FString::Printf(TEXT("已绑定参考图到 %s：%s"),
		ParentMode ? *ParentMode->GetActiveFloorDisplayName() : TEXT("1F"),
		*FPaths::GetCleanFilename(FilePath));
}

void UWorldCreationReferenceTool::ClearReferenceImage()
{
	CancelCalibration();
	DestroyReferenceImage();
	Properties->bShowReferenceImage = false;
	if (ParentMode)
	{
		ParentMode->SavedReferenceImagePath.Empty();
		ParentMode->ReferenceFloorBindings.Remove(ParentMode->ActiveFloorLevel);
	}
	ApplyPersistentSettings();
	if (Properties)
	{
		Properties->StatusText = TEXT("已清除当前楼层参考图");
	}
}

void UWorldCreationReferenceTool::UpdateReferenceImage()
{
	if (!ReferenceImageActor || !Properties) return;

	ReferenceImageActor->SetHeight(static_cast<float>(Properties->ReferenceImageHeight));
	ReferenceImageActor->SetImageScale(static_cast<float>(Properties->ReferenceImageScale));
	ReferenceImageActor->SetYaw(Properties->ReferenceImageYaw);
	ReferenceImageActor->SetImagePosition(FVector2D(
		static_cast<float>(Properties->ReferenceImageOffsetX),
		static_cast<float>(Properties->ReferenceImageOffsetY)));
}

void UWorldCreationReferenceTool::DestroyReferenceImage()
{
	if (ReferenceImageActor)
	{
		ReferenceImageActor->Destroy();
		ReferenceImageActor = nullptr;
	}
}

AWorldCreationFloorPlanActor* UWorldCreationReferenceTool::FindExistingActor() const
{
	if (!TargetWorld || !TargetWorld->PersistentLevel) return nullptr;
	for (AActor* Actor : TargetWorld->PersistentLevel->Actors)
	{
		if (AWorldCreationFloorPlanActor* RefActor = Cast<AWorldCreationFloorPlanActor>(Actor))
		{
			if (RefActor->GetTexture())
				return RefActor;
		}
	}
	return nullptr;
}
