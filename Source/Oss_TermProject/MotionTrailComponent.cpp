// Swept ribbon trail, see MotionTrailComponent.h

#include "MotionTrailComponent.h"
#include "HitEffect.h"
#include "ProceduralMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

UMotionTrailComponent::UMotionTrailComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;	// after the animation: follows this frame's pose

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TrailMat(TEXT("/Game/Effects/Hit/M_WeaponTrail.M_WeaponTrail"));
	if (TrailMat.Succeeded())
	{
		Material = TrailMat.Object;
	}
}

void UMotionTrailComponent::BeginPlay()
{
	Super::BeginPlay();

	// world-space ribbon (absolute identity transform: vertices are world positions)
	Mesh = NewObject<UProceduralMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UProceduralMeshComponent::StaticClass(), *(GetName() + TEXT("_Mesh"))));
	Mesh->SetUsingAbsoluteLocation(true);
	Mesh->SetUsingAbsoluteRotation(true);
	Mesh->SetUsingAbsoluteScale(true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->RegisterComponent();
	Mesh->SetWorldTransform(FTransform::Identity);
	if (Material)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Material, this);
		MID->SetScalarParameterValue(TEXT("Brightness"), AHitEffect::GetUnlitBrightness(this));
		Mesh->SetMaterial(0, MID);
	}
}

void UMotionTrailComponent::Begin(USceneComponent* InSource, FName InSocket, const FVector& InBase, const FVector& InTip, const FLinearColor& InColor,
	float InAlpha, float InLife, int32 InStrands)
{
	Source = InSource;
	Socket = InSocket;
	LocalBase = InBase;
	LocalTip = InTip;
	Color = InColor;
	Alpha = InAlpha;
	Life = FMath::Max(InLife, 0.02f);
	Strands = FMath::Max(InStrands, 0);
	Points.Reset();
	bSampling = InSource != nullptr;
}

void UMotionTrailComponent::End()
{
	bSampling = false;
}

void UMotionTrailComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Mesh)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();

	if (bSampling && Source.IsValid())
	{
		const FTransform Xf = Socket.IsNone() ? Source->GetComponentTransform() : Source->GetSocketTransform(Socket);
		const FVector Base = Xf.TransformPosition(LocalBase);
		const FVector Tip = Xf.TransformPosition(LocalTip);
		if (Points.Num() == 0 || FVector::DistSquared(Points.Last().Tip, Tip) > 1.f)
		{
			Points.Add({ Base, Tip, Now });
		}
	}

	int32 Expired = 0;
	while (Expired < Points.Num() && Now - Points[Expired].Time > Life)
	{
		++Expired;
	}
	if (Expired > 0)
	{
		Points.RemoveAt(0, Expired);
	}
	Rebuild();
}

void UMotionTrailComponent::Rebuild()
{
	const int32 N = Points.Num();
	if (N < 2)
	{
		if (Mesh->GetNumSections() > 0)
		{
			Mesh->ClearAllMeshSections();
		}
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();

	// rows across the segment: a sheet fading toward the base, or thin strands (0 - 1 - 0 alpha across each)
	TArray<float> Rows, RowAlpha;
	if (Strands > 0)
	{
		const float Pitch = 1.f / Strands;
		for (int32 S = 0; S < Strands; ++S)
		{
			const float C = (S + 0.5f) * Pitch;
			const float W = Pitch * 0.22f;
			Rows.Append({ C - W, C, C + W });
			RowAlpha.Append({ 0.f, 1.f, 0.f });
		}
	}
	else
	{
		Rows = { 0.f, 0.35f, 0.7f, 1.f };
		for (float V : Rows)
		{
			RowAlpha.Add(FMath::Pow(V, 1.3f));
		}
	}
	const int32 R = Rows.Num();
	constexpr int32 Sub = 4;
	const int32 Cols = (N - 1) * Sub + 1;

	auto CR = [](const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, float T)
	{
		const float T2 = T * T, T3 = T2 * T;
		return 0.5f * ((2.f * P1) + (P2 - P0) * T + (2.f * P0 - 5.f * P1 + 4.f * P2 - P3) * T2 + (3.f * P1 - P0 - 3.f * P2 + P3) * T3);
	};

	TArray<FVector> Verts;
	TArray<FLinearColor> Colors;
	TArray<FVector2D> UVs;
	TArray<int32> Tris;
	Verts.Reserve(Cols * R);
	Colors.Reserve(Cols * R);
	UVs.Reserve(Cols * R);

	for (int32 C = 0; C < Cols; ++C)
	{
		const int32 I = FMath::Min(C / Sub, N - 2);
		const float F = (C - I * Sub) / float(Sub);
		const FPoint& P0 = Points[FMath::Max(I - 1, 0)];
		const FPoint& P1 = Points[I];
		const FPoint& P2 = Points[I + 1];
		const FPoint& P3 = Points[FMath::Min(I + 2, N - 1)];
		const FVector Base = CR(P0.Base, P1.Base, P2.Base, P3.Base, F);
		const FVector Tip = CR(P0.Tip, P1.Tip, P2.Tip, P3.Tip, F);
		const float Age = FMath::Clamp((Now - FMath::Lerp(P1.Time, P2.Time, F)) / Life, 0.f, 1.f);
		const float Fade = FMath::Pow(1.f - Age, 1.5f);

		for (int32 Row = 0; Row < R; ++Row)
		{
			Verts.Add(FMath::Lerp(Base, Tip, Rows[Row]));
			FLinearColor Col = Color;
			Col.A = Alpha * Fade * RowAlpha[Row];
			Colors.Add(Col);
			UVs.Add(FVector2D(Age, Rows[Row]));
		}
	}
	for (int32 C = 0; C + 1 < Cols; ++C)
	{
		for (int32 Row = 0; Row + 1 < R; ++Row)
		{
			// strands: no quad between two strands
			if (Strands > 0 && (Row % 3) == 2)
			{
				continue;
			}
			const int32 A = C * R + Row, B = (C + 1) * R + Row;
			Tris.Append({ A, B, B + 1, A, B + 1, A + 1 });
		}
	}
	Mesh->CreateMeshSection_LinearColor(0, Verts, Tris, TArray<FVector>(), UVs, Colors, TArray<FProcMeshTangent>(), false);
}
