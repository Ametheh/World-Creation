// Copyright Epic Games, Inc. All Rights Reserved.

#include "WorldCreationRoofActor.h"
#include "WorldCreationMeshBuilder.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "MaterialDomain.h"
#include "Algo/Reverse.h"

namespace RoofGeoUtil
{
	static float Cross2D(const FVector2D& A, const FVector2D& B)
	{
		return A.X * B.Y - A.Y * B.X;
	}

	static float SignedArea2D(const TArray<FVector2D>& Poly)
	{
		const int32 N = Poly.Num();
		if (N < 3) return 0.0f;
		float Area2 = 0.0f;
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D& A = Poly[i];
			const FVector2D& B = Poly[(i + 1) % N];
			Area2 += (A.X * B.Y - B.X * A.Y);
		}
		return Area2 * 0.5f;
	}

	static bool PointInPolygon2D(const TArray<FVector2D>& Poly, const FVector2D& Pt)
	{
		const int32 N = Poly.Num();
		if (N < 3) return false;
		bool bInside = false;
		for (int32 i = 0, j = N - 1; i < N; j = i++)
		{
			const FVector2D& Pi = Poly[i];
			const FVector2D& Pj = Poly[j];
			const bool bIntersect = ((Pi.Y > Pt.Y) != (Pj.Y > Pt.Y)) &&
				(Pt.X < (Pj.X - Pi.X) * (Pt.Y - Pi.Y) / (Pj.Y - Pi.Y + KINDA_SMALL_NUMBER) + Pi.X);
			if (bIntersect)
			{
				bInside = !bInside;
			}
		}
		return bInside;
	}

	static float DistanceToPolygonEdges2D(const TArray<FVector2D>& Poly, const FVector2D& Pt)
	{
		const int32 N = Poly.Num();
		float BestDistSq = BIG_NUMBER;
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D& A = Poly[i];
			const FVector2D& B = Poly[(i + 1) % N];
			const FVector2D AB = B - A;
			const float LenSq = AB.SizeSquared();
			const float T = (LenSq > SMALL_NUMBER) ? FMath::Clamp(FVector2D::DotProduct(Pt - A, AB) / LenSq, 0.0f, 1.0f) : 0.0f;
			const FVector2D Closest = A + AB * T;
			BestDistSq = FMath::Min(BestDistSq, FVector2D::DistSquared(Pt, Closest));
		}
		return FMath::Sqrt(BestDistSq);
	}

	/** 偏移简单 CCW 多边形（Offset > 0 向外扩，Offset < 0 向内缩） */
	static TArray<FVector2D> OffsetPolygonCCW(const TArray<FVector2D>& PolyCCW, float Offset)
	{
		const int32 N = PolyCCW.Num();
		if (N < 3 || FMath::IsNearlyZero(Offset, 0.05f))
		{
			return PolyCCW;
		}

		TArray<FVector2D> Result;
		Result.Reserve(N);

		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D& Prev = PolyCCW[(i - 1 + N) % N];
			const FVector2D& Curr = PolyCCW[i];
			const FVector2D& Next = PolyCCW[(i + 1) % N];

			const FVector2D E1 = (Curr - Prev).GetSafeNormal();
			const FVector2D E2 = (Next - Curr).GetSafeNormal();
			// CCW 多边形外法线 = (E.Y, -E.X)
			const FVector2D N1(E1.Y, -E1.X);
			const FVector2D N2(E2.Y, -E2.X);

			FVector2D Bisector = N1 + N2;
			const float BisLen = Bisector.Size();
			if (BisLen < 0.001f)
			{
				Result.Add(Curr + N1 * Offset);
				continue;
			}
			Bisector /= BisLen;

			const float CosHalf = FMath::Max(FVector2D::DotProduct(Bisector, N1), 0.25f);
			const float MiterDist = FMath::Clamp(Offset / CosHalf, -FMath::Abs(Offset) * 3.0f, FMath::Abs(Offset) * 3.0f);
			Result.Add(Curr + Bisector * MiterDist);
		}
		return Result;
	}

	/** 按水平线 y >= CutY (bKeepAbove=true) 或 y <= CutY (bKeepAbove=false) 裁剪 2D 多边形 */
	static TArray<FVector2D> ClipPolygonByHorizontalLine(const TArray<FVector2D>& Poly, float CutY, bool bKeepAbove)
	{
		TArray<FVector2D> Out;
		const int32 N = Poly.Num();
		if (N < 3) return Out;

		auto IsInside = [CutY, bKeepAbove](const FVector2D& P) -> bool
		{
			return bKeepAbove ? (P.Y >= CutY - 0.01f) : (P.Y <= CutY + 0.01f);
		};

		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D& A = Poly[i];
			const FVector2D& B = Poly[(i + 1) % N];
			const bool bA = IsInside(A);
			const bool bB = IsInside(B);

			if (bA && bB)
			{
				Out.Add(B);
			}
			else if (bA && !bB)
			{
				const float Dy = B.Y - A.Y;
				if (FMath::Abs(Dy) > KINDA_SMALL_NUMBER)
				{
					const float T = FMath::Clamp((CutY - A.Y) / Dy, 0.0f, 1.0f);
					Out.Add(FMath::Lerp(A, B, T));
				}
			}
			else if (!bA && bB)
			{
				const float Dy = B.Y - A.Y;
				if (FMath::Abs(Dy) > KINDA_SMALL_NUMBER)
				{
					const float T = FMath::Clamp((CutY - A.Y) / Dy, 0.0f, 1.0f);
					Out.Add(FMath::Lerp(A, B, T));
				}
				Out.Add(B);
			}
		}

		// 去重相邻极近点
		TArray<FVector2D> Clean;
		for (const FVector2D& P : Out)
		{
			if (Clean.Num() == 0 || FVector2D::DistSquared(Clean.Last(), P) > 0.25f)
			{
				Clean.Add(P);
			}
		}
		if (Clean.Num() >= 2 && FVector2D::DistSquared(Clean[0], Clean.Last()) <= 0.25f)
		{
			Clean.Pop();
		}
		return Clean;
	}

	static bool PointInTriangle2D(const FVector2D& P, const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		const float C1 = Cross2D(B - A, P - A);
		const float C2 = Cross2D(C - B, P - B);
		const float C3 = Cross2D(A - C, P - C);
		return C1 >= -0.001f && C2 >= -0.001f && C3 >= -0.001f;
	}

	/** 标准 CCW 简单多边形 Ear Clipping 三角化 */
	static void EarClipTriangulateCCW(const TArray<FVector2D>& PolyCCW, TArray<int32>& OutTriangles)
	{
		OutTriangles.Reset();
		const int32 N = PolyCCW.Num();
		if (N < 3) return;

		TArray<int32> Indices;
		Indices.Reserve(N);
		for (int32 i = 0; i < N; ++i)
		{
			Indices.Add(i);
		}

		int32 Guard = N * N + 16;
		while (Indices.Num() > 3 && Guard-- > 0)
		{
			bool bClipped = false;
			const int32 M = Indices.Num();
			for (int32 i = 0; i < M; ++i)
			{
				const int32 PrevIdx = Indices[(i - 1 + M) % M];
				const int32 CurrIdx = Indices[i];
				const int32 NextIdx = Indices[(i + 1) % M];

				const FVector2D& A = PolyCCW[PrevIdx];
				const FVector2D& B = PolyCCW[CurrIdx];
				const FVector2D& C = PolyCCW[NextIdx];

				if (Cross2D(B - A, C - A) <= 0.001f)
				{
					continue;
				}

				bool bContainsOther = false;
				for (int32 k = 0; k < M; ++k)
				{
					const int32 TestIdx = Indices[k];
					if (TestIdx == PrevIdx || TestIdx == CurrIdx || TestIdx == NextIdx) continue;
					if (PointInTriangle2D(PolyCCW[TestIdx], A, B, C))
					{
						bContainsOther = true;
						break;
					}
				}
				if (!bContainsOther)
				{
					OutTriangles.Add(PrevIdx);
					OutTriangles.Add(CurrIdx);
					OutTriangles.Add(NextIdx);
					Indices.RemoveAt(i);
					bClipped = true;
					break;
				}
			}

			if (!bClipped)
			{
				break;
			}
		}

		if (Indices.Num() == 3)
		{
			OutTriangles.Add(Indices[0]);
			OutTriangles.Add(Indices[1]);
			OutTriangles.Add(Indices[2]);
		}
	}

	/** 沿任意 2D 多边形生成一个倾斜/水平屋面厚板（支持顶部斜坡高度回调），输出顶面、底面、檐口与三角棱柱凸包 */
	static void EmitSlopedSlabPolygon(
		const TArray<FVector2D>& PolyCCW,
		const TFunctionRef<FVector(const FVector2D&)>& ToActorLocalXY,
		const TFunctionRef<float(const FVector2D&)>& EvalBottomZ,
		float VerticalThickness,
		float UVScale,
		FWorldCreationMeshBuilder& RoofBuilder,
		FWorldCreationMeshBuilder& FasciaBuilder,
		TArray<TArray<FVector>>& OutHulls)
	{
		if (PolyCCW.Num() < 3) return;
		if (SignedArea2D(PolyCCW) < 1.0f) return;

		TArray<int32> Tris;
		EarClipTriangulateCCW(PolyCCW, Tris);
		if (Tris.Num() < 3) return;

		const int32 N = PolyCCW.Num();
		TArray<FVector> BotVerts;
		TArray<FVector> TopVerts;
		BotVerts.SetNum(N);
		TopVerts.SetNum(N);

		for (int32 i = 0; i < N; ++i)
		{
			const FVector XY = ToActorLocalXY(PolyCCW[i]);
			const float BZ = EvalBottomZ(PolyCCW[i]);
			BotVerts[i] = FVector(XY.X, XY.Y, BZ);
			TopVerts[i] = FVector(XY.X, XY.Y, BZ + VerticalThickness);
		}

		for (int32 t = 0; t + 2 < Tris.Num(); t += 3)
		{
			const int32 I0 = Tris[t];
			const int32 I1 = Tris[t + 1];
			const int32 I2 = Tris[t + 2];

			const FVector& T0 = TopVerts[I0];
			const FVector& T1 = TopVerts[I1];
			const FVector& T2 = TopVerts[I2];
			FVector TopNormal = FVector::CrossProduct(T1 - T0, T2 - T0).GetSafeNormal();
			if (TopNormal.Z < 0.0f) TopNormal = -TopNormal;
			if (TopNormal.IsNearlyZero()) TopNormal = FVector::UpVector;

			RoofBuilder.AddTriangle(
				T0, T1, T2, TopNormal,
				FWorldCreationMeshBuilder::ComputePlanarUV(T0, TopNormal, UVScale),
				FWorldCreationMeshBuilder::ComputePlanarUV(T1, TopNormal, UVScale),
				FWorldCreationMeshBuilder::ComputePlanarUV(T2, TopNormal, UVScale));

			const FVector& B0 = BotVerts[I0];
			const FVector& B1 = BotVerts[I1];
			const FVector& B2 = BotVerts[I2];
			const FVector BotNormal = -TopNormal;
			FasciaBuilder.AddTriangle(
				B0, B2, B1, BotNormal,
				FWorldCreationMeshBuilder::ComputePlanarUV(B0, BotNormal, UVScale),
				FWorldCreationMeshBuilder::ComputePlanarUV(B2, BotNormal, UVScale),
				FWorldCreationMeshBuilder::ComputePlanarUV(B1, BotNormal, UVScale));

			TArray<FVector> PrismHull = { B0, B1, B2, T0, T1, T2 };
			OutHulls.Add(MoveTemp(PrismHull));
		}

		// 外周檐口立边
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Next = (i + 1) % N;
			const FVector& B0 = BotVerts[i];
			const FVector& B1 = BotVerts[Next];
			const FVector& T1 = TopVerts[Next];
			const FVector& T0 = TopVerts[i];

			const FVector Edge = (B1 - B0).GetSafeNormal2D();
			const FVector OutNorm(Edge.Y, -Edge.X, 0.0f);
			FasciaBuilder.AddQuadAutoUV(B0, B1, T1, T0, OutNorm.IsNearlyZero() ? FVector::ForwardVector : OutNorm, UVScale);
		}
	}
}

AWorldCreationRoofActor::AWorldCreationRoofActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RoofMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RoofMesh"));
	RootComponent = RoofMesh;
	RoofMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	RoofMesh->SetCollisionObjectType(ECC_WorldStatic);
	RoofMesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	RoofMesh->bUseComplexAsSimpleCollision = false;
}

void AWorldCreationRoofActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LastSyncedTransform = GetActorTransform();
	bHasSyncedTransform = true;
	RebuildMesh();
}

void AWorldCreationRoofActor::PostLoad()
{
	Super::PostLoad();
	LastSyncedTransform = GetActorTransform();
	bHasSyncedTransform = true;
	RebuildMesh();
}

void AWorldCreationRoofActor::SetCreateCollision(bool bCreate)
{
	bCreatePhysicsCollision = bCreate;
	if (RoofMesh)
	{
		RoofMesh->SetCollisionEnabled(bCreate ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
}

void AWorldCreationRoofActor::SetRoofParameters(const FRoofParameters& InParams)
{
	RoofParams = InParams;
	RoofParams.PitchAngle = FMath::Clamp(RoofParams.PitchAngle, 5.0f, 65.0f);
	RoofParams.RidgeHeight = FMath::Max(RoofParams.RidgeHeight, 10.0f);
	RoofParams.RidgeOffset = FMath::Clamp(RoofParams.RidgeOffset, -0.4f, 0.4f);
	RoofParams.Overhang = FMath::Clamp(RoofParams.Overhang, 0.0f, 200.0f);
	RoofParams.RoofThickness = FMath::Clamp(RoofParams.RoofThickness, 5.0f, 100.0f);
	RoofParams.ParapetHeight = FMath::Clamp(RoofParams.ParapetHeight, 10.0f, 300.0f);
	RoofParams.ParapetThickness = FMath::Clamp(RoofParams.ParapetThickness, 5.0f, 100.0f);
	RebuildMesh();
}

void AWorldCreationRoofActor::SetBaseVertices(const TArray<FVector>& InVertices)
{
	BaseVertices = InVertices;
	LastSyncedTransform = GetActorTransform();
	bHasSyncedTransform = true;
	RebuildMesh();
}

void AWorldCreationRoofActor::SetRoofGeometry(const FRoofParameters& InParams, const TArray<FVector>& InVertices)
{
	{
		const FWorldCreationRebuildSuppressor SuppressRebuild;
		SetRoofParameters(InParams);
		SetBaseVertices(InVertices);
	}
	RebuildMesh();
}

FVector AWorldCreationRoofActor::GetRoofCenter() const
{
	if (BaseVertices.Num() == 0)
	{
		return FVector(0.0f, 0.0f, RoofParams.BaseZ);
	}
	FVector Sum = FVector::ZeroVector;
	for (const FVector& V : BaseVertices)
	{
		Sum += V;
	}
	Sum /= static_cast<float>(BaseVertices.Num());
	Sum.Z = RoofParams.BaseZ;
	return Sum;
}

void AWorldCreationRoofActor::SyncParametersFromActorTransform()
{
	const FTransform CurrentTransform = GetActorTransform();
	if (!bHasSyncedTransform)
	{
		LastSyncedTransform = CurrentTransform;
		bHasSyncedTransform = true;
		return;
	}
	if (CurrentTransform.Equals(LastSyncedTransform, 0.01f))
	{
		return;
	}

	const float DeltaYaw = FRotator::NormalizeAxis(
		CurrentTransform.GetRotation().Rotator().Yaw - LastSyncedTransform.GetRotation().Rotator().Yaw);

	for (FVector& V : BaseVertices)
	{
		const FVector LocalInOld = LastSyncedTransform.InverseTransformPosition(V);
		V = CurrentTransform.TransformPosition(LocalInOld);
	}

	RoofParams.BaseZ += (CurrentTransform.GetLocation().Z - LastSyncedTransform.GetLocation().Z);
	RoofParams.OrientationYaw = FRotator::NormalizeAxis(RoofParams.OrientationYaw + DeltaYaw);
	LastSyncedTransform = CurrentTransform;
	RebuildMesh();
}

AWorldCreationRoofActor::FRoofLocalFrame AWorldCreationRoofActor::ComputeLocalFrame() const
{
	FRoofLocalFrame Frame;
	if (BaseVertices.Num() < 3)
	{
		return Frame;
	}

	const float YawRad = FMath::DegreesToRadians(RoofParams.OrientationYaw);
	Frame.AxisX = FVector2D(FMath::Cos(YawRad), FMath::Sin(YawRad));
	Frame.AxisY = FVector2D(-Frame.AxisX.Y, Frame.AxisX.X);

	// 将世界点投影到旋转后的轴上求中心与外接盒
	float MinU = BIG_NUMBER, MaxU = -BIG_NUMBER;
	float MinV = BIG_NUMBER, MaxV = -BIG_NUMBER;
	TArray<FVector2D> RawUV;
	RawUV.Reserve(BaseVertices.Num());

	for (const FVector& W : BaseVertices)
	{
		const FVector2D W2(W.X, W.Y);
		const float U = FVector2D::DotProduct(W2, Frame.AxisX);
		const float V = FVector2D::DotProduct(W2, Frame.AxisY);
		RawUV.Add(FVector2D(U, V));
		MinU = FMath::Min(MinU, U);
		MaxU = FMath::Max(MaxU, U);
		MinV = FMath::Min(MinV, V);
		MaxV = FMath::Max(MaxV, V);
	}

	const float MidU = (MinU + MaxU) * 0.5f;
	const float MidV = (MinV + MaxV) * 0.5f;
	Frame.CenterXY = Frame.AxisX * MidU + Frame.AxisY * MidV;
	Frame.HalfX = FMath::Max((MaxU - MinU) * 0.5f, 1.0f);
	Frame.HalfY = FMath::Max((MaxV - MinV) * 0.5f, 1.0f);

	Frame.BaseLocalCCW.Reserve(RawUV.Num());
	for (const FVector2D& UV : RawUV)
	{
		Frame.BaseLocalCCW.Add(FVector2D(UV.X - MidU, UV.Y - MidV));
	}

	if (RoofGeoUtil::SignedArea2D(Frame.BaseLocalCCW) < 0.0f)
	{
		Algo::Reverse(Frame.BaseLocalCCW);
	}

	Frame.bValid = (FMath::Abs(RoofGeoUtil::SignedArea2D(Frame.BaseLocalCCW)) > 10.0f);
	return Frame;
}

float AWorldCreationRoofActor::GetEffectiveRidgeHeight() const
{
	if (RoofParams.RoofType == EWorldCreationRoofType::FlatParapet)
	{
		return 0.0f;
	}
	if (RoofParams.bUseExplicitRidgeHeight)
	{
		return FMath::Max(RoofParams.RidgeHeight, 10.0f);
	}

	const FRoofLocalFrame Frame = ComputeLocalFrame();
	if (!Frame.bValid)
	{
		return FMath::Max(RoofParams.RidgeHeight, 10.0f);
	}

	const float TanPitch = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(RoofParams.PitchAngle, 5.0f, 65.0f)));
	switch (RoofParams.RoofType)
	{
	case EWorldCreationRoofType::Shed:
		return (Frame.HalfY * 2.0f) * TanPitch;
	case EWorldCreationRoofType::Gable:
	{
		const float RidgeY = FMath::Clamp(RoofParams.RidgeOffset, -0.4f, 0.4f) * (Frame.HalfY * 2.0f);
		const float MaxSlopeSpan = FMath::Max(Frame.HalfY - RidgeY, Frame.HalfY + RidgeY);
		return MaxSlopeSpan * TanPitch;
	}
	case EWorldCreationRoofType::Hip:
	{
		const float MinHalf = FMath::Min(Frame.HalfX, Frame.HalfY);
		return MinHalf * TanPitch;
	}
	default:
		return 0.0f;
	}
}

float AWorldCreationRoofActor::EvaluateLocalUndersideOffsetZ(const FRoofLocalFrame& Frame, const FVector2D& LocalPt) const
{
	if (RoofParams.RoofType == EWorldCreationRoofType::FlatParapet)
	{
		return 0.0f;
	}

	const float RidgeH = GetEffectiveRidgeHeight();
	switch (RoofParams.RoofType)
	{
	case EWorldCreationRoofType::Shed:
	{
		const float SpanY = FMath::Max(Frame.HalfY * 2.0f, 1.0f);
		const float T = (LocalPt.Y + Frame.HalfY) / SpanY;
		return T * RidgeH;
	}
	case EWorldCreationRoofType::Gable:
	{
		const float RidgeY = FMath::Clamp(RoofParams.RidgeOffset, -0.4f, 0.4f) * (Frame.HalfY * 2.0f);
		if (LocalPt.Y >= RidgeY)
		{
			const float SpanPos = FMath::Max(Frame.HalfY - RidgeY, 1.0f);
			const float T = (Frame.HalfY - LocalPt.Y) / SpanPos;
			return T * RidgeH;
		}
		else
		{
			const float SpanNeg = FMath::Max(RidgeY + Frame.HalfY, 1.0f);
			const float T = (LocalPt.Y + Frame.HalfY) / SpanNeg;
			return T * RidgeH;
		}
	}
	case EWorldCreationRoofType::Hip:
	{
		const float MinHalf = FMath::Max(FMath::Min(Frame.HalfX, Frame.HalfY), 1.0f);
		const float DistToEdge = FMath::Min(Frame.HalfX - FMath::Abs(LocalPt.X), Frame.HalfY - FMath::Abs(LocalPt.Y));
		return (DistToEdge / MinHalf) * RidgeH;
	}
	default:
		return 0.0f;
	}
}

bool AWorldCreationRoofActor::SampleUndersideHeightAtWorldXY(const FVector2D& WorldXY, float& OutUndersideZ, float ToleranceCm) const
{
	const FRoofLocalFrame Frame = ComputeLocalFrame();
	if (!Frame.bValid)
	{
		return false;
	}

	const FVector2D Rel = WorldXY - Frame.CenterXY;
	const FVector2D LocalPt(FVector2D::DotProduct(Rel, Frame.AxisX), FVector2D::DotProduct(Rel, Frame.AxisY));

	const bool bInsideBase = RoofGeoUtil::PointInPolygon2D(Frame.BaseLocalCCW, LocalPt);
	if (!bInsideBase)
	{
		const float DistEdge = RoofGeoUtil::DistanceToPolygonEdges2D(Frame.BaseLocalCCW, LocalPt);
		if (DistEdge > RoofParams.Overhang + ToleranceCm)
		{
			return false;
		}
	}

	OutUndersideZ = RoofParams.BaseZ + EvaluateLocalUndersideOffsetZ(Frame, LocalPt);
	return true;
}

bool AWorldCreationRoofActor::GetRidgeSegmentWorld(FVector& OutStart, FVector& OutEnd) const
{
	if (RoofParams.RoofType != EWorldCreationRoofType::Gable && RoofParams.RoofType != EWorldCreationRoofType::Hip)
	{
		return false;
	}

	const FRoofLocalFrame Frame = ComputeLocalFrame();
	if (!Frame.bValid)
	{
		return false;
	}

	const float RidgeZ = RoofParams.BaseZ + GetEffectiveRidgeHeight();
	if (RoofParams.RoofType == EWorldCreationRoofType::Gable)
	{
		const float RidgeY = FMath::Clamp(RoofParams.RidgeOffset, -0.4f, 0.4f) * (Frame.HalfY * 2.0f);
		const float ExtX = Frame.HalfX + RoofParams.Overhang;
		const FVector2D W0 = Frame.CenterXY + Frame.AxisX * (-ExtX) + Frame.AxisY * RidgeY;
		const FVector2D W1 = Frame.CenterXY + Frame.AxisX * ( ExtX) + Frame.AxisY * RidgeY;
		OutStart = FVector(W0.X, W0.Y, RidgeZ);
		OutEnd = FVector(W1.X, W1.Y, RidgeZ);
		return true;
	}

	// Hip 屋脊段
	if (Frame.HalfX >= Frame.HalfY)
	{
		const float RidgeHalf = FMath::Max(Frame.HalfX - Frame.HalfY, 0.0f);
		const FVector2D W0 = Frame.CenterXY + Frame.AxisX * (-RidgeHalf);
		const FVector2D W1 = Frame.CenterXY + Frame.AxisX * ( RidgeHalf);
		OutStart = FVector(W0.X, W0.Y, RidgeZ);
		OutEnd = FVector(W1.X, W1.Y, RidgeZ);
	}
	else
	{
		const float RidgeHalf = FMath::Max(Frame.HalfY - Frame.HalfX, 0.0f);
		const FVector2D W0 = Frame.CenterXY + Frame.AxisY * (-RidgeHalf);
		const FVector2D W1 = Frame.CenterXY + Frame.AxisY * ( RidgeHalf);
		OutStart = FVector(W0.X, W0.Y, RidgeZ);
		OutEnd = FVector(W1.X, W1.Y, RidgeZ);
	}
	return true;
}

void AWorldCreationRoofActor::RebuildMesh()
{
	if (!RoofMesh || FWorldCreationMeshBuilder::IsRebuildSuppressed())
	{
		return;
	}

	const FRoofLocalFrame Frame = ComputeLocalFrame();
	if (!Frame.bValid)
	{
		RoofMesh->ClearAllMeshSections();
		RoofMesh->ClearCollisionConvexMeshes();
		return;
	}

	const FTransform InvActorTransform = GetActorTransform().Inverse();
	const float UVScale = FWorldCreationMeshBuilder::DefaultUVScale;
	const float Thick = FMath::Max(RoofParams.RoofThickness, 5.0f);

	auto LocalFrameToActorLocal = [&](const FVector2D& LP) -> FVector
	{
		const FVector2D WXY = Frame.CenterXY + Frame.AxisX * LP.X + Frame.AxisY * LP.Y;
		return InvActorTransform.TransformPosition(FVector(WXY.X, WXY.Y, RoofParams.BaseZ));
	};

	// 计算屋顶在 Actor 局部坐标的基准 Z（相对 InvActorTransform）
	const float BaseLocalZ = InvActorTransform.TransformPosition(FVector(Frame.CenterXY.X, Frame.CenterXY.Y, RoofParams.BaseZ)).Z;

	auto EvalLocalBottomZ = [&](const FVector2D& LP) -> float
	{
		return BaseLocalZ + EvaluateLocalUndersideOffsetZ(Frame, LP);
	};

	const float CosPitch = FMath::Max(FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(RoofParams.PitchAngle, 5.0f, 65.0f))), 0.35f);
	const float SlopedVertThick = Thick / CosPitch;

	FWorldCreationMeshBuilder RoofBuilder;
	FWorldCreationMeshBuilder FasciaBuilder;
	TArray<TArray<FVector>> ConvexHulls;

	if (RoofParams.RoofType == EWorldCreationRoofType::FlatParapet)
	{
		// 1. 平屋面板（可带轻微外挑檐）
		const TArray<FVector2D> SlabPoly = RoofGeoUtil::OffsetPolygonCCW(Frame.BaseLocalCCW, RoofParams.Overhang);
		RoofGeoUtil::EmitSlopedSlabPolygon(
			SlabPoly,
			LocalFrameToActorLocal,
			[BaseLocalZ](const FVector2D&) { return BaseLocalZ; },
			Thick,
			UVScale,
			RoofBuilder,
			FasciaBuilder,
			ConvexHulls);

		// 2. 四周女儿墙（沿基准外轮廓向内偏移 ParapetThickness）
		const float ParapetH = FMath::Max(RoofParams.ParapetHeight, 10.0f);
		const float ParapetT = FMath::Clamp(RoofParams.ParapetThickness, 5.0f, FMath::Min(Frame.HalfX, Frame.HalfY) * 0.8f);
		const TArray<FVector2D>& OuterLoop = Frame.BaseLocalCCW;
		const TArray<FVector2D> InnerLoop = RoofGeoUtil::OffsetPolygonCCW(OuterLoop, -ParapetT);

		const float PBotZ = BaseLocalZ + Thick;
		const float PTopZ = PBotZ + ParapetH;

		const int32 N = OuterLoop.Num();
		if (InnerLoop.Num() == N)
		{
			for (int32 i = 0; i < N; ++i)
			{
				const int32 Next = (i + 1) % N;
				const FVector O0 = LocalFrameToActorLocal(OuterLoop[i]);
				const FVector O1 = LocalFrameToActorLocal(OuterLoop[Next]);
				const FVector I1 = LocalFrameToActorLocal(InnerLoop[Next]);
				const FVector I0 = LocalFrameToActorLocal(InnerLoop[i]);

				const FVector BO0(O0.X, O0.Y, PBotZ), BO1(O1.X, O1.Y, PBotZ);
				const FVector BI1(I1.X, I1.Y, PBotZ), BI0(I0.X, I0.Y, PBotZ);
				const FVector TO0(O0.X, O0.Y, PTopZ), TO1(O1.X, O1.Y, PTopZ);
				const FVector TI1(I1.X, I1.Y, PTopZ), TI0(I0.X, I0.Y, PTopZ);

				const FVector EdgeOut = (BO1 - BO0).GetSafeNormal2D();
				const FVector OutNormal(EdgeOut.Y, -EdgeOut.X, 0.0f);
				const FVector InNormal = -OutNormal;

				// 女儿墙外立面、内立面、压顶面
				FasciaBuilder.AddQuadAutoUV(BO0, BO1, TO1, TO0, OutNormal, UVScale);
				FasciaBuilder.AddQuadAutoUV(BI1, BI0, TI0, TI1, InNormal, UVScale);
				RoofBuilder.AddQuadAutoUV(TO0, TO1, TI1, TI0, FVector::UpVector, UVScale);

				TArray<FVector> ParapetHull = { BO0, BO1, BI1, BI0, TO0, TO1, TI1, TI0 };
				ConvexHulls.Add(MoveTemp(ParapetHull));
			}
		}
	}
	else if (RoofParams.RoofType == EWorldCreationRoofType::Shed)
	{
		const TArray<FVector2D> ExtendedPoly = RoofGeoUtil::OffsetPolygonCCW(Frame.BaseLocalCCW, RoofParams.Overhang);
		RoofGeoUtil::EmitSlopedSlabPolygon(
			ExtendedPoly,
			LocalFrameToActorLocal,
			EvalLocalBottomZ,
			SlopedVertThick,
			UVScale,
			RoofBuilder,
			FasciaBuilder,
			ConvexHulls);
	}
	else if (RoofParams.RoofType == EWorldCreationRoofType::Gable)
	{
		const TArray<FVector2D> ExtendedPoly = RoofGeoUtil::OffsetPolygonCCW(Frame.BaseLocalCCW, RoofParams.Overhang);
		const float RidgeY = FMath::Clamp(RoofParams.RidgeOffset, -0.4f, 0.4f) * (Frame.HalfY * 2.0f);

		const TArray<FVector2D> PosSlope = RoofGeoUtil::ClipPolygonByHorizontalLine(ExtendedPoly, RidgeY, true);
		const TArray<FVector2D> NegSlope = RoofGeoUtil::ClipPolygonByHorizontalLine(ExtendedPoly, RidgeY, false);

		RoofGeoUtil::EmitSlopedSlabPolygon(
			PosSlope, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
		RoofGeoUtil::EmitSlopedSlabPolygon(
			NegSlope, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
	}
	else if (RoofParams.RoofType == EWorldCreationRoofType::Hip)
	{
		const float OH = RoofParams.Overhang;
		const float HX = Frame.HalfX + OH;
		const float HY = Frame.HalfY + OH;

		// 矩形/近似矩形优先构建标准四坡（4 个梯形/三角形独立坡面）
		if (Frame.BaseLocalCCW.Num() == 4)
		{
			const FVector2D C0(-HX, -HY);
			const FVector2D C1( HX, -HY);
			const FVector2D C2( HX,  HY);
			const FVector2D C3(-HX,  HY);

			if (HX >= HY + 1.0f)
			{
				const float RX = HX - HY;
				const FVector2D R0(-RX, 0.0f);
				const FVector2D R1( RX, 0.0f);

				const TArray<FVector2D> SouthFace = { C0, C1, R1, R0 };
				const TArray<FVector2D> EastFace  = { C1, C2, R1 };
				const TArray<FVector2D> NorthFace = { C2, C3, R0, R1 };
				const TArray<FVector2D> WestFace  = { C3, C0, R0 };

				RoofGeoUtil::EmitSlopedSlabPolygon(SouthFace, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
				RoofGeoUtil::EmitSlopedSlabPolygon(EastFace,  LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
				RoofGeoUtil::EmitSlopedSlabPolygon(NorthFace, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
				RoofGeoUtil::EmitSlopedSlabPolygon(WestFace,  LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
			}
			else if (HY >= HX + 1.0f)
			{
				const float RY = HY - HX;
				const FVector2D R0(0.0f, -RY);
				const FVector2D R1(0.0f,  RY);

				const TArray<FVector2D> SouthFace = { C0, C1, R0 };
				const TArray<FVector2D> EastFace  = { C1, C2, R1, R0 };
				const TArray<FVector2D> NorthFace = { C2, C3, R1 };
				const TArray<FVector2D> WestFace  = { C3, C0, R0, R1 };

				RoofGeoUtil::EmitSlopedSlabPolygon(SouthFace, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
				RoofGeoUtil::EmitSlopedSlabPolygon(EastFace,  LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
				RoofGeoUtil::EmitSlopedSlabPolygon(NorthFace, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
				RoofGeoUtil::EmitSlopedSlabPolygon(WestFace,  LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
			}
			else
			{
				// 方形攒尖四坡顶
				const FVector2D Apex(0.0f, 0.0f);
				const TArray<FVector2D> F0 = { C0, C1, Apex };
				const TArray<FVector2D> F1 = { C1, C2, Apex };
				const TArray<FVector2D> F2 = { C2, C3, Apex };
				const TArray<FVector2D> F3 = { C3, C0, Apex };

				RoofGeoUtil::EmitSlopedSlabPolygon(F0, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
				RoofGeoUtil::EmitSlopedSlabPolygon(F1, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
				RoofGeoUtil::EmitSlopedSlabPolygon(F2, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
				RoofGeoUtil::EmitSlopedSlabPolygon(F3, LocalFrameToActorLocal, EvalLocalBottomZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
			}
		}
		else
		{
			// 任意多边形攒尖多坡顶
			const TArray<FVector2D> ExtendedPoly = RoofGeoUtil::OffsetPolygonCCW(Frame.BaseLocalCCW, OH);
			const int32 N = ExtendedPoly.Num();
			FVector2D Centroid = FVector2D::ZeroVector;
			for (const FVector2D& P : ExtendedPoly) Centroid += P;
			Centroid /= static_cast<float>(FMath::Max(N, 1));
			const float RidgeH = GetEffectiveRidgeHeight();

			for (int32 i = 0; i < N; ++i)
			{
				const FVector2D& A = ExtendedPoly[i];
				const FVector2D& B = ExtendedPoly[(i + 1) % N];
				TArray<FVector2D> TriFace = { A, B, Centroid };
				if (RoofGeoUtil::SignedArea2D(TriFace) < 1.0f) continue;

				auto EvalApexZ = [BaseLocalZ, RidgeH, Centroid](const FVector2D& P) -> float
				{
					return FVector2D::DistSquared(P, Centroid) < 1.0f ? (BaseLocalZ + RidgeH) : BaseLocalZ;
				};
				RoofGeoUtil::EmitSlopedSlabPolygon(TriFace, LocalFrameToActorLocal, EvalApexZ, SlopedVertThick, UVScale, RoofBuilder, FasciaBuilder, ConvexHulls);
			}
		}
	}

	// 上传网格 Section（覆盖式写入，避免先 ClearAllMeshSections 触发额外一次物理更新）
	const int32 OldSectionCount = RoofMesh->GetNumSections();
	const int32 NewSectionCount = (!RoofBuilder.IsEmpty() ? 1 : 0) + (!FasciaBuilder.IsEmpty() ? 1 : 0);
	if (NewSectionCount == 0 || OldSectionCount > NewSectionCount)
	{
		// Dropping sections needs a full clear so PMC's section array shrinks; otherwise overwrite in place.
		RoofMesh->ClearAllMeshSections();
	}
	UMaterialInterface* DefaultMat = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	UMaterialInterface* MainMat = RoofParams.RoofMaterial.Get() ? RoofParams.RoofMaterial.Get() : DefaultMat;
	UMaterialInterface* TrimMat = RoofParams.FasciaMaterial.Get() ? RoofParams.FasciaMaterial.Get() : MainMat;

	int32 NextSection = 0;
	if (!RoofBuilder.IsEmpty())
	{
		RoofBuilder.ApplyToComponent(RoofMesh, false, NextSection, false);
		RoofMesh->SetMaterial(NextSection, MainMat);
		++NextSection;
	}
	if (!FasciaBuilder.IsEmpty())
	{
		FasciaBuilder.ApplyToComponent(RoofMesh, false, NextSection, false);
		RoofMesh->SetMaterial(NextSection, TrimMat);
		++NextSection;
	}
	// 简单凸包碰撞批量提交（单次物理重建）
	FWorldCreationMeshBuilder::ApplyConvexCollision(RoofMesh, ConvexHulls, bCreatePhysicsCollision);
}

#if WITH_EDITOR
void AWorldCreationRoofActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	RebuildMesh();
}

void AWorldCreationRoofActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);
	SyncParametersFromActorTransform();
}

void AWorldCreationRoofActor::PostEditUndo()
{
	Super::PostEditUndo();
	LastSyncedTransform = GetActorTransform();
	bHasSyncedTransform = true;
	RebuildMesh();
}
#endif
