#include "Combat/BFSwordTrailComponent.h"

#include "BossFight.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectIterator.h"

#if !UE_BUILD_SHIPPING
namespace BFSwordTrailTuning
{
	// Overrides for tuning in play. A negative value keeps the weapon's Trail setting (DA_Player_Sword).
	TAutoConsoleVariable<float> CVarTipExtension(TEXT("BF.Trail.TipExtension"), -1.f,
		TEXT("Overrides how far, in cm, the sword trail reaches past the blade tip. Negative uses the weapon's Trail setting."));
	TAutoConsoleVariable<float> CVarHiltOffset(TEXT("BF.Trail.HiltOffset"), 0.f,
		TEXT("Moves where the sword trail starts along the blade, in cm. Positive starts it further toward the tip, negative toward the hand."));
	TAutoConsoleVariable<float> CVarLifetime(TEXT("BF.Trail.Lifetime"), -1.f,
		TEXT("Overrides how long, in seconds, a part of the sword trail stays. Negative uses the weapon's Trail setting."));
	TAutoConsoleVariable<float> CVarOpacity(TEXT("BF.Trail.Opacity"), -1.f,
		TEXT("Overrides the sword trail strength (the Trail color's alpha, 0-1). Negative uses the weapon's Trail setting."));

	FAutoConsoleCommandWithWorld PrintCommand(TEXT("BF.Trail.Print"),
		TEXT("Prints the sword trail values in use, overrides applied, to copy into DA_Player_Sword."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			for (TObjectIterator<UBFSwordTrailComponent> It; It; ++It)
			{
				if (It->GetWorld() == World)
				{
					It->PrintTunedTrail();
				}
			}
		}));
}
#endif

UBFSwordTrailComponent::UBFSwordTrailComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	CastShadow = false;
	bCastDynamicShadow = false;
}

void UBFSwordTrailComponent::SetWeapon(USkeletalMeshComponent* InWeaponMesh, const FBFWeaponSweepShape& InShape, const FBFWeaponTrail& InTrail)
{
	UnbindPoseMesh();
	ClearTrail();
	WeaponMesh = InWeaponMesh;
	Shape = InShape;
	Trail = InTrail;
	SetMaterial(0, Trail.Material);

	PoseMesh = WeaponMesh ? Cast<USkeletalMeshComponent>(WeaponMesh->GetAttachParent()) : nullptr;
	if (PoseMesh)
	{
		PoseFinalizedHandle = PoseMesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::OnPoseFinalized));
	}
}

FBFWeaponTrail UBFSwordTrailComponent::GetTunedTrail() const
{
	FBFWeaponTrail Tuned = Trail;
#if !UE_BUILD_SHIPPING
	using namespace BFSwordTrailTuning;
	if (CVarTipExtension.GetValueOnGameThread() >= 0.f)
	{
		Tuned.TipExtension = CVarTipExtension.GetValueOnGameThread();
	}
	if (CVarLifetime.GetValueOnGameThread() >= 0.f)
	{
		Tuned.Lifetime = FMath::Max(CVarLifetime.GetValueOnGameThread(), 0.01f);
	}
	if (CVarOpacity.GetValueOnGameThread() >= 0.f)
	{
		Tuned.Color.A = FMath::Clamp(CVarOpacity.GetValueOnGameThread(), 0.f, 1.f);
	}
#endif
	return Tuned;
}

float UBFSwordTrailComponent::GetHiltOffset()
{
#if !UE_BUILD_SHIPPING
	return BFSwordTrailTuning::CVarHiltOffset.GetValueOnGameThread();
#else
	return 0.f;
#endif
}

void UBFSwordTrailComponent::PrintTunedTrail() const
{
	const FBFWeaponTrail Tuned = GetTunedTrail();
	UE_LOG(LogBossFight, Display, TEXT("%s: TipExtension %.1f cm, HiltOffset %.1f cm (sheet from %.1f cm), Lifetime %.3f s, Opacity %.2f"),
		*GetPathName(), Tuned.TipExtension, GetHiltOffset(), Shape.Start.Size() + GetHiltOffset(), Tuned.Lifetime, Tuned.Color.A);
}

void UBFSwordTrailComponent::StartTrail()
{
	++ActiveCount;
}

void UBFSwordTrailComponent::StopTrail()
{
	ActiveCount = FMath::Max(ActiveCount - 1, 0);
}

void UBFSwordTrailComponent::ClearTrail()
{
	ActiveCount = 0;
	Samples.Reset();
	if (bHasSection)
	{
		ClearAllMeshSections();
		bHasSection = false;
	}
}

void UBFSwordTrailComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindPoseMesh();
	Super::EndPlay(EndPlayReason);
}

void UBFSwordTrailComponent::UnbindPoseMesh()
{
	if (PoseMesh && PoseFinalizedHandle.IsValid())
	{
		PoseMesh->UnregisterOnBoneTransformsFinalizedDelegate(PoseFinalizedHandle);
	}
	PoseFinalizedHandle.Reset();
	PoseMesh = nullptr;
}

void UBFSwordTrailComponent::OnPoseFinalized()
{
	if (!IsRecording() && Samples.IsEmpty())
	{
		return;
	}

	// Age follows the owner's own time, so hit stop freezes the sheet with the swing.
	const UWorld* World = GetWorld();
	const AActor* Owner = GetOwner();
	Clock += (World ? World->GetDeltaSeconds() : 0.f) * (Owner ? Owner->CustomTimeDilation : 1.f);
	const FBFWeaponTrail Tuned = GetTunedTrail();

	if (IsRecording() && PoseMesh && WeaponMesh)
	{
		const FTransform Weapon = WeaponMesh->GetRelativeTransform() * PoseMesh->GetSocketTransform(WeaponMesh->GetAttachSocketName());
		const FVector Blade = (Shape.End - Shape.Start).GetSafeNormal();
		const FBFSwordTrailSample Sample{Weapon.TransformPosition(Shape.Start + Blade * GetHiltOffset()), Weapon.TransformPosition(Shape.End + Blade * Tuned.TipExtension), Clock};
		// The pose can be finalized twice in one frame; keep one sample per moment.
		if (!Samples.IsEmpty() && Samples.Last().Time >= Clock)
		{
			Samples.Last() = Sample;
		}
		else
		{
			Samples.Add(Sample);
		}
	}

	// Keep one sample past the lifetime for the cut and one more as the curve's neighbour.
	while (Samples.Num() >= 3 && Clock - Samples[2].Time > Tuned.Lifetime)
	{
		Samples.RemoveAt(0, EAllowShrinking::No);
	}
	if (!IsRecording() && !Samples.IsEmpty() && Clock - Samples.Last().Time > Tuned.Lifetime)
	{
		Samples.Reset();
	}
	RebuildMesh(Tuned);
}

void UBFSwordTrailComponent::RebuildMesh(const FBFWeaponTrail& Tuned)
{
	const TArray<FBFSwordTrailPoint> Points = BFSwordTrailRules::BuildPoints(Samples, Clock, Tuned.Lifetime, Tuned.MaxStepDegrees);
	if (Points.Num() < 2)
	{
		if (bHasSection)
		{
			ClearAllMeshSections();
			bHasSection = false;
		}
		return;
	}

	TArray<FVector> Vertices;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<int32> Triangles;
	Vertices.Reserve(Points.Num() * 2);
	UVs.Reserve(Points.Num() * 2);
	Colors.Init(Tuned.Color, Points.Num() * 2);
	Triangles.Reserve((Points.Num() - 1) * 6);
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const float U = FMath::Clamp(Points[Index].Age / Tuned.Lifetime, 0.f, 1.f);
		Vertices.Add(Points[Index].Hilt);
		Vertices.Add(Points[Index].Tip);
		UVs.Add(FVector2D(U, 0.f));
		UVs.Add(FVector2D(U, 1.f));
		if (Index > 0)
		{
			const int32 Hilt = Index * 2;
			Triangles.Append({Hilt - 2, Hilt - 1, Hilt, Hilt - 1, Hilt + 1, Hilt});
		}
	}
	CreateMeshSection_LinearColor(0, Vertices, Triangles, {}, UVs, Colors, {}, false);
	bHasSection = true;
}
