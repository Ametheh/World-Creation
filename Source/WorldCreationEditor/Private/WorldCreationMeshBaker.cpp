// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationMeshBaker.h"
#include "WorldCreationEditorMode.h"
#include "WorldCreationWallActor.h"
#include "WorldCreationFloorActor.h"
#include "WorldCreationStairActor.h"
#include "WorldCreationRampActor.h"
#include "WorldCreationBlockActor.h"
#include "WorldCreationRailingActor.h"
#include "WorldCreationRoofActor.h"

#include "ProceduralMeshComponent.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/ConvexElem.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Dialogs/DlgPickAssetPath.h"
#include "EditorDirectories.h"
#include "Misc/PackageName.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "WorldCreationMeshBaker"

UProceduralMeshComponent* FWorldCreationMeshBaker::GetBuildActorProceduralMesh(const AActor* Actor)
{
	if (!Actor || !IsValid(Actor))
	{
		return nullptr;
	}

	if (const AWorldCreationWallActor* Wall = Cast<AWorldCreationWallActor>(Actor))
	{
		return Wall->GetProceduralMeshComponent();
	}
	if (const AWorldCreationFloorActor* Floor = Cast<AWorldCreationFloorActor>(Actor))
	{
		return Floor->GetProceduralMeshComponent();
	}
	if (const AWorldCreationStairActor* Stair = Cast<AWorldCreationStairActor>(Actor))
	{
		return Stair->GetProceduralMeshComponent();
	}
	if (const AWorldCreationRampActor* Ramp = Cast<AWorldCreationRampActor>(Actor))
	{
		return Ramp->GetProceduralMeshComponent();
	}
	if (const AWorldCreationBlockActor* Block = Cast<AWorldCreationBlockActor>(Actor))
	{
		return Block->GetProceduralMeshComponent();
	}
	if (const AWorldCreationRailingActor* Railing = Cast<AWorldCreationRailingActor>(Actor))
	{
		return Railing->GetProceduralMeshComponent();
	}
	if (const AWorldCreationRoofActor* Roof = Cast<AWorldCreationRoofActor>(Actor))
	{
		return Roof->GetProceduralMeshComponent();
	}
	return nullptr;
}

FString FWorldCreationMeshBaker::GetActorTypeTag(const AActor* Actor)
{
	if (!Actor) return TEXT("Misc");
	if (Actor->IsA<AWorldCreationWallActor>()) return TEXT("Walls");
	if (Actor->IsA<AWorldCreationFloorActor>()) return TEXT("Floors");
	if (Actor->IsA<AWorldCreationStairActor>()) return TEXT("Stairs");
	if (Actor->IsA<AWorldCreationRampActor>()) return TEXT("Ramps");
	if (Actor->IsA<AWorldCreationBlockActor>()) return TEXT("Blocks");
	if (Actor->IsA<AWorldCreationRailingActor>()) return TEXT("Railings");
	if (Actor->IsA<AWorldCreationRoofActor>()) return TEXT("Roofs");
	return TEXT("Misc");
}

TArray<AActor*> FWorldCreationMeshBaker::GatherAllWorldCreationActors(UWorld* World)
{
	TArray<AActor*> Result;
	if (!World)
	{
		return Result;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !IsValid(Actor) || Actor->HasAnyFlags(RF_Transient))
		{
			continue;
		}
		if (GetBuildActorProceduralMesh(Actor) != nullptr)
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

UStaticMesh* FWorldCreationMeshBaker::BakeActorsToStaticMesh(
	UWorld* World,
	const TArray<AActor*>& Actors,
	const FWorldCreationBakeOptions& Options,
	FString* OutErrorMessage)
{
	auto SetError = [OutErrorMessage](const FString& Msg) -> UStaticMesh*
	{
		if (OutErrorMessage)
		{
			*OutErrorMessage = Msg;
		}
		return nullptr;
	};

	if (!World)
	{
		return SetError(TEXT("目标世界无效"));
	}

	// 过滤出有效带网格的建筑 Actor
	TArray<TPair<AActor*, UProceduralMeshComponent*>> ValidTargets;
	for (AActor* Actor : Actors)
	{
		if (UProceduralMeshComponent* ProcMesh = GetBuildActorProceduralMesh(Actor))
		{
			if (ProcMesh->GetNumSections() > 0)
			{
				ValidTargets.Emplace(Actor, ProcMesh);
			}
		}
	}

	if (ValidTargets.Num() == 0)
	{
		return SetError(TEXT("没有可烘焙的有效白盒构件"));
	}

	// 确定目标资产路径
	FString UserPackageName;
	FName MeshName = NAME_None;

	if (Options.bPromptForAssetPath)
	{
		FString DefaultPath;
		const FString DefaultDirectory = FEditorDirectories::Get().GetLastDirectory(ELastDirectory::NEW_ASSET);
		FPackageName::TryConvertFilenameToLongPackageName(DefaultDirectory, DefaultPath);
		if (DefaultPath.IsEmpty())
		{
			DefaultPath = TEXT("/Game/WhiteboxMeshes");
		}

		FString PackageName = DefaultPath / (Options.DefaultAssetName.IsEmpty() ? TEXT("SM_Whitebox") : Options.DefaultAssetName);
		FString UniqueAssetName;
		FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
		AssetToolsModule.Get().CreateUniqueAssetName(PackageName, TEXT(""), PackageName, UniqueAssetName);

		TSharedPtr<SDlgPickAssetPath> PickAssetPathWidget =
			SNew(SDlgPickAssetPath)
			.Title(LOCTEXT("BakeWhiteboxPickPath", "选择烘焙 StaticMesh 资产保存路径"))
			.DefaultAssetPath(FText::FromString(PackageName));

		if (PickAssetPathWidget->ShowModal() != EAppReturnType::Ok)
		{
			return SetError(TEXT("已取消烘焙"));
		}

		UserPackageName = PickAssetPathWidget->GetFullAssetPath().ToString();
		MeshName = FName(*FPackageName::GetLongPackageAssetName(UserPackageName));
		if (MeshName == NAME_None)
		{
			UserPackageName = PackageName;
			MeshName = FName(*UniqueAssetName);
		}
	}
	else
	{
		if (Options.ExplicitPackagePath.IsEmpty())
		{
			return SetError(TEXT("未指定烘焙目标包路径"));
		}
		UserPackageName = Options.ExplicitPackagePath;
		MeshName = FName(*FPackageName::GetLongPackageAssetName(UserPackageName));
	}

	// 计算烘焙基准原点：单构件沿用原 Transform，多构件合并则取中心点（旋转归零）
	FTransform PivotTransform = FTransform::Identity;
	if (ValidTargets.Num() == 1)
	{
		PivotTransform = ValidTargets[0].Key->GetActorTransform();
	}
	else
	{
		FVector AvgPos = FVector::ZeroVector;
		for (const auto& Pair : ValidTargets)
		{
			AvgPos += Pair.Key->GetActorLocation();
		}
		AvgPos /= static_cast<float>(ValidTargets.Num());
		PivotTransform = FTransform(AvgPos);
	}
	const FTransform InvPivotTransform = PivotTransform.Inverse();

	// 构建 FMeshDescription
	FMeshDescription MeshDesc;
	FStaticMeshAttributes Attributes(MeshDesc);
	Attributes.Register();

	TVertexAttributesRef<FVector3f> VertexPositions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> VertexInstanceNormals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> VertexInstanceTangents = Attributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> VertexInstanceBinormalSigns = Attributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector4f> VertexInstanceColors = Attributes.GetVertexInstanceColors();
	TVertexInstanceAttributesRef<FVector2f> VertexInstanceUVs = Attributes.GetVertexInstanceUVs();
	TPolygonGroupAttributesRef<FName> PolygonGroupMaterialSlotNames = Attributes.GetPolygonGroupMaterialSlotNames();

	VertexInstanceUVs.SetNumChannels(1);

	TMap<UMaterialInterface*, FPolygonGroupID> MaterialToGroup;
	TArray<UMaterialInterface*> OrderedMaterials;

	auto GetOrCreatePolygonGroup = [&](UMaterialInterface* Mat) -> FPolygonGroupID
	{
		if (!Mat)
		{
			Mat = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
		}
		if (const FPolygonGroupID* Existing = MaterialToGroup.Find(Mat))
		{
			return *Existing;
		}
		const int32 SlotIndex = OrderedMaterials.Add(Mat);
		const FPolygonGroupID GroupID = MeshDesc.CreatePolygonGroup();
		PolygonGroupMaterialSlotNames[GroupID] = FName(*FString::Printf(TEXT("MaterialSlot_%d"), SlotIndex));
		MaterialToGroup.Add(Mat, GroupID);
		return GroupID;
	};

	TArray<FKConvexElem> MergedConvexElems;

	for (const auto& Pair : ValidTargets)
	{
		UProceduralMeshComponent* ProcMesh = Pair.Value;
		const FTransform CompToPivot = ProcMesh->GetComponentTransform() * InvPivotTransform;

		const int32 NumSections = ProcMesh->GetNumSections();
		for (int32 SecIdx = 0; SecIdx < NumSections; ++SecIdx)
		{
			FProcMeshSection* Section = ProcMesh->GetProcMeshSection(SecIdx);
			if (!Section || Section->ProcVertexBuffer.Num() == 0 || Section->ProcIndexBuffer.Num() < 3)
			{
				continue;
			}

			const FPolygonGroupID GroupID = GetOrCreatePolygonGroup(ProcMesh->GetMaterial(SecIdx));

			const int32 NumVerts = Section->ProcVertexBuffer.Num();
			TArray<FVertexID> VertexIDs;
			VertexIDs.SetNum(NumVerts);
			for (int32 VIdx = 0; VIdx < NumVerts; ++VIdx)
			{
				const FVector LocalPos = CompToPivot.TransformPosition(Section->ProcVertexBuffer[VIdx].Position);
				VertexIDs[VIdx] = MeshDesc.CreateVertex();
				VertexPositions[VertexIDs[VIdx]] = FVector3f(LocalPos);
			}

			const int32 NumTris = Section->ProcIndexBuffer.Num() / 3;
			for (int32 TriIdx = 0; TriIdx < NumTris; ++TriIdx)
			{
				const uint32 I0 = Section->ProcIndexBuffer[TriIdx * 3 + 0];
				const uint32 I1 = Section->ProcIndexBuffer[TriIdx * 3 + 1];
				const uint32 I2 = Section->ProcIndexBuffer[TriIdx * 3 + 2];
				if (I0 >= static_cast<uint32>(NumVerts) || I1 >= static_cast<uint32>(NumVerts) || I2 >= static_cast<uint32>(NumVerts))
				{
					continue;
				}
				if (I0 == I1 || I1 == I2 || I2 == I0)
				{
					continue;
				}

				const uint32 Indices[3] = { I0, I1, I2 };
				TArray<FVertexInstanceID> TriInstances;
				TriInstances.Reserve(3);

				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					const FProcMeshVertex& SrcVert = Section->ProcVertexBuffer[Indices[Corner]];
					const FVertexInstanceID InstID = MeshDesc.CreateVertexInstance(VertexIDs[Indices[Corner]]);

					const FVector TransformedNormal = CompToPivot.TransformVectorNoScale(SrcVert.Normal).GetSafeNormal();
					const FVector TransformedTangent = CompToPivot.TransformVectorNoScale(SrcVert.Tangent.TangentX).GetSafeNormal();

					VertexInstanceNormals[InstID] = FVector3f(TransformedNormal);
					VertexInstanceTangents[InstID] = FVector3f(TransformedTangent);
					VertexInstanceBinormalSigns[InstID] = SrcVert.Tangent.bFlipTangentY ? -1.0f : 1.0f;
					VertexInstanceColors[InstID] = FVector4f(FLinearColor(SrcVert.Color));
					VertexInstanceUVs.Set(InstID, 0, FVector2f(SrcVert.UV0));

					TriInstances.Add(InstID);
				}

				MeshDesc.CreatePolygon(GroupID, TriInstances);
			}
		}

		// 收集并变换简单凸包碰撞体
		if (ProcMesh->ProcMeshBodySetup)
		{
			for (const FKConvexElem& SrcConvex : ProcMesh->ProcMeshBodySetup->AggGeom.ConvexElems)
			{
				if (SrcConvex.VertexData.Num() < 4)
				{
					continue;
				}
				FKConvexElem TransformedElem;
				TransformedElem.VertexData.Reserve(SrcConvex.VertexData.Num());
				for (const FVector& Pt : SrcConvex.VertexData)
				{
					TransformedElem.VertexData.Add(CompToPivot.TransformPosition(Pt));
				}
				TransformedElem.UpdateElemBox();
				MergedConvexElems.Add(MoveTemp(TransformedElem));
			}
		}
	}

	if (MeshDesc.Polygons().Num() == 0)
	{
		return SetError(TEXT("生成的网格不包含有效多边形"));
	}

	// 创建 StaticMesh 资产包
	UPackage* Package = CreatePackage(*UserPackageName);
	if (!Package)
	{
		return SetError(TEXT("无法创建资产包"));
	}

	UStaticMesh* StaticMesh = NewObject<UStaticMesh>(Package, MeshName, RF_Public | RF_Standalone);
	StaticMesh->InitResources();
	StaticMesh->SetLightingGuid();

	FStaticMeshSourceModel& SrcModel = StaticMesh->AddSourceModel();
	SrcModel.BuildSettings.bRecomputeNormals = false;
	SrcModel.BuildSettings.bRecomputeTangents = false;
	SrcModel.BuildSettings.bRemoveDegenerates = true;
	SrcModel.BuildSettings.bUseHighPrecisionTangentBasis = false;
	SrcModel.BuildSettings.bUseFullPrecisionUVs = false;
	SrcModel.BuildSettings.bGenerateLightmapUVs = true;
	SrcModel.BuildSettings.SrcLightmapIndex = 0;
	SrcModel.BuildSettings.DstLightmapIndex = 1;

	StaticMesh->CreateMeshDescription(0, MoveTemp(MeshDesc));
	StaticMesh->CommitMeshDescription(0);

	// 写入材质槽
	for (int32 SlotIdx = 0; SlotIdx < OrderedMaterials.Num(); ++SlotIdx)
	{
		const FName SlotName(*FString::Printf(TEXT("MaterialSlot_%d"), SlotIdx));
		StaticMesh->GetStaticMaterials().Add(FStaticMaterial(OrderedMaterials[SlotIdx], SlotName, SlotName));
	}

	// 写入碰撞配置
	StaticMesh->CreateBodySetup();
	if (UBodySetup* NewBodySetup = StaticMesh->GetBodySetup())
	{
		NewBodySetup->BodySetupGuid = FGuid::NewGuid();
		NewBodySetup->bGenerateMirroredCollision = false;
		NewBodySetup->bDoubleSidedGeometry = false;

		if (Options.CollisionMode == EWorldCreationBakeCollisionMode::SimpleConvex)
		{
			NewBodySetup->AggGeom.ConvexElems = MoveTemp(MergedConvexElems);
			NewBodySetup->CollisionTraceFlag = CTF_UseDefault;
		}
		else if (Options.CollisionMode == EWorldCreationBakeCollisionMode::ComplexAsSimple)
		{
			NewBodySetup->AggGeom.EmptyElements();
			NewBodySetup->CollisionTraceFlag = CTF_UseComplexAsSimple;
		}
		else
		{
			NewBodySetup->AggGeom.EmptyElements();
			NewBodySetup->CollisionTraceFlag = CTF_UseDefault;
		}
		NewBodySetup->CreatePhysicsMeshes();
	}

	// 可选启用 Nanite
	StaticMesh->NaniteSettings.bEnabled = Options.bEnableNanite;

	StaticMesh->SetImportVersion(EImportStaticMeshVersion::LastVersion);
	StaticMesh->Build(false);
	StaticMesh->PostEditChange();

	Package->MarkPackageDirty();
	FAssetRegistryModule::AssetCreated(StaticMesh);

	// 可选：就地替换为 StaticMeshActor（纳入原生事务，支持 Ctrl+Z 还原原白盒）
	if (Options.bReplaceOriginalActors)
	{
		FScopedTransaction Transaction(LOCTEXT("ReplaceWhiteboxWithStaticMesh", "替换白盒为 StaticMeshActor"));

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.ObjectFlags = RF_Transactional;

		if (AStaticMeshActor* BakedActor = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), PivotTransform, SpawnParams))
		{
			BakedActor->Modify();
			BakedActor->GetStaticMeshComponent()->SetStaticMesh(StaticMesh);
			if (Options.CollisionMode == EWorldCreationBakeCollisionMode::NoCollision)
			{
				BakedActor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			BakedActor->SetActorLabel(MeshName.ToString());
		}

		for (const auto& Pair : ValidTargets)
		{
			AActor* OrigActor = Pair.Key;
			if (OrigActor && IsValid(OrigActor))
			{
				OrigActor->Modify();
				World->EditorDestroyActor(OrigActor, true);
			}
		}
	}

	return StaticMesh;
}

TArray<UStaticMesh*> FWorldCreationMeshBaker::BakeActorsGrouped(
	UWorld* World,
	const TArray<AActor*>& Actors,
	const FWorldCreationBakeOptions& Options,
	FString* OutStatusMessage)
{
	TArray<UStaticMesh*> Results;
	if (!World)
	{
		if (OutStatusMessage) *OutStatusMessage = TEXT("目标世界无效");
		return Results;
	}

	if (Options.Grouping == EWorldCreationBakeGrouping::SingleMerged)
	{
		FString Err;
		if (UStaticMesh* Mesh = BakeActorsToStaticMesh(World, Actors, Options, &Err))
		{
			Results.Add(Mesh);
			if (OutStatusMessage) *OutStatusMessage = FString::Printf(TEXT("已烘焙单个 StaticMesh：%s"), *Mesh->GetName());
		}
		else if (OutStatusMessage)
		{
			*OutStatusMessage = Err;
		}
		return Results;
	}

	// 过滤有效构件并按键分组
	TMap<FString, TArray<AActor*>> Groups;
	for (AActor* Actor : Actors)
	{
		UProceduralMeshComponent* PM = GetBuildActorProceduralMesh(Actor);
		if (!PM || PM->GetNumSections() == 0) continue;

		bool bIsBuild = false;
		const int32 FloorLvl = UWorldCreationEditorMode::GetActorFloorLevel(Actor, bIsBuild);
		const FString FloorTag = UWorldCreationEditorMode::GetFloorDisplayName(FloorLvl);
		const FString TypeTag = GetActorTypeTag(Actor);

		FString GroupKey;
		switch (Options.Grouping)
		{
		case EWorldCreationBakeGrouping::ByFloor:
			GroupKey = FloorTag;
			break;
		case EWorldCreationBakeGrouping::ByActorType:
			GroupKey = TypeTag;
			break;
		case EWorldCreationBakeGrouping::ByFloorAndType:
		default:
			GroupKey = FString::Printf(TEXT("%s_%s"), *FloorTag, *TypeTag);
			break;
		}
		Groups.FindOrAdd(GroupKey).Add(Actor);
	}

	if (Groups.Num() == 0)
	{
		if (OutStatusMessage) *OutStatusMessage = TEXT("没有可分组烘焙的有效白盒构件");
		return Results;
	}

	// 确定基础资产前缀路径（仅弹窗一次）
	FString BasePackagePath;
	if (Options.bPromptForAssetPath)
	{
		FString DefaultPath;
		const FString DefaultDirectory = FEditorDirectories::Get().GetLastDirectory(ELastDirectory::NEW_ASSET);
		FPackageName::TryConvertFilenameToLongPackageName(DefaultDirectory, DefaultPath);
		if (DefaultPath.IsEmpty())
		{
			DefaultPath = TEXT("/Game/WhiteboxMeshes");
		}
		const FString Suggested = DefaultPath / (Options.DefaultAssetName.IsEmpty() ? TEXT("SM_Whitebox") : Options.DefaultAssetName);

		TSharedPtr<SDlgPickAssetPath> PickAssetPathWidget =
			SNew(SDlgPickAssetPath)
			.Title(LOCTEXT("BakeGroupedPickPath", "选择分组烘焙资产路径与名称前缀"))
			.DefaultAssetPath(FText::FromString(Suggested));

		if (PickAssetPathWidget->ShowModal() != EAppReturnType::Ok)
		{
			if (OutStatusMessage) *OutStatusMessage = TEXT("已取消分组烘焙");
			return Results;
		}
		BasePackagePath = PickAssetPathWidget->GetFullAssetPath().ToString();
	}
	else
	{
		BasePackagePath = Options.ExplicitPackagePath.IsEmpty()
			? (TEXT("/Game/WhiteboxMeshes/") + (Options.DefaultAssetName.IsEmpty() ? TEXT("SM_Whitebox") : Options.DefaultAssetName))
			: Options.ExplicitPackagePath;
	}

	TUniquePtr<FScopedTransaction> ReplaceTx;
	if (Options.bReplaceOriginalActors)
	{
		ReplaceTx = MakeUnique<FScopedTransaction>(LOCTEXT("BakeGroupedReplaceTx", "分组烘焙并替换白盒为 StaticMesh"));
	}

	FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
	TArray<FString> SortedKeys;
	Groups.GetKeys(SortedKeys);
	SortedKeys.Sort();

	for (const FString& Key : SortedKeys)
	{
		FString CandidatePkg = FString::Printf(TEXT("%s_%s"), *BasePackagePath, *Key);
		FString UniqueAssetName;
		AssetToolsModule.Get().CreateUniqueAssetName(CandidatePkg, TEXT(""), CandidatePkg, UniqueAssetName);

		FWorldCreationBakeOptions SubOpt = Options;
		SubOpt.Grouping = EWorldCreationBakeGrouping::SingleMerged;
		SubOpt.bPromptForAssetPath = false;
		SubOpt.ExplicitPackagePath = CandidatePkg;

		FString SubErr;
		if (UStaticMesh* Mesh = BakeActorsToStaticMesh(World, Groups[Key], SubOpt, &SubErr))
		{
			Results.Add(Mesh);
		}
	}

	if (OutStatusMessage)
	{
		*OutStatusMessage = FString::Printf(TEXT("分组烘焙完成：共生成 %d 个 StaticMesh 资产%s"),
			Results.Num(), Options.bEnableNanite ? TEXT("（已启用 Nanite）") : TEXT(""));
	}
	return Results;
}

#undef LOCTEXT_NAMESPACE
