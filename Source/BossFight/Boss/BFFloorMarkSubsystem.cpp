#include "Boss/BFFloorMarkSubsystem.h"

#include "Boss/BFBossClawTrailSettings.h"
#include "Boss/BFFloorMarkRules.h"
#include "Boss/BFFloorMarkSettings.h"
#include "BossFight.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "FXSystemComponent.h"
#include "GameFramework/Character.h"
#include "GameplayEffectTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Player/BFFightFlowSubsystem.h"

namespace
{
	constexpr double LevelNormal = 0.9;
	// How far the trace may end from the place it looks for, in cm.
	constexpr double FloorTolerance = 20.0;
	// The cue's location is the bone's of the same moment.
	constexpr double PawTolerance = 5.0;

	const USkeletalMeshComponent* GetBody(const AActor& Target)
	{
		const ACharacter* Character = Cast<ACharacter>(&Target);
		return Character ? Character->GetMesh() : Target.FindComponentByClass<USkeletalMeshComponent>();
	}

	// The body's origin is on the floor, in a jump too: the clips lift the pelvis.
	double GetFloorHeight(const AActor& Target)
	{
		const USkeletalMeshComponent* Body = GetBody(Target);
		return Body ? Body->GetComponentLocation().Z : Target.GetActorLocation().Z;
	}
}

bool UBFFloorMarkSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBFFloorMarkSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBFFloorMarkSubsystem, STATGROUP_Tickables);
}

void UBFFloorMarkSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (UBFFightFlowSubsystem* Flow = InWorld.GetSubsystem<UBFFightFlowSubsystem>())
	{
		Flow->OnRetryStarted.AddWeakLambda(this, [this](int32) { Clear(); });
	}
}

TOptional<FVector> UBFFloorMarkSubsystem::FindFloor(const AActor& Target, const FVector& From, const FVector2D& Place) const
{
	const FVector Floor(Place, GetFloorHeight(Target));
	const FVector Start(From.X, From.Y, FMath::Max(From.Z, Floor.Z + 2.0 * FloorTolerance));
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BFFloorMark), false, &Target);
	// The Arena floor is a movable mesh on WorldDynamic.
	FCollisionObjectQueryParams Objects(FCollisionObjectQueryParams::InitType::AllStaticObjects);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FVector End = Floor + (Floor - Start).GetSafeNormal() * FloorTolerance;
	const bool bFound = GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Objects, Params) && Hit.ImpactNormal.Z >= LevelNormal && FMath::Abs(Hit.ImpactPoint.Z - Floor.Z) <= FloorTolerance;
	return bFound ? TOptional<FVector>(FVector(Place, Hit.ImpactPoint.Z)) : TOptional<FVector>();
}

void UBFFloorMarkSubsystem::HandleCue(const UBFFloorMarkSettings& Settings, const FGameplayTag& Cue, const AActor& Target, const FGameplayCueParameters& Parameters)
{
	const USkeletalMeshComponent* Body = GetBody(Target);
	for (const FBFFloorMarkSpot& Spot : Settings.Spots)
	{
		if (Spot.Cue != Cue)
		{
			continue;
		}
		const FVector Location = Spot.Bone.IsNone() || !Body ? FVector(Parameters.Location) : Body->GetSocketLocation(Spot.Bone);
		if (!BFFloorMarkRules::LeavesSpot(Location.Z - GetFloorHeight(Target), Settings.MaxHeightOfSpot))
		{
			continue;
		}
		if (const TOptional<FVector> Floor = FindFloor(Target, Location, FVector2D(Location)))
		{
			AddMark(Settings, Spot.Shape, *Floor, FMath::FRandRange(-180.f, 180.f));
		}
	}
	BeginSlides(Settings, Cue, Target, Parameters.Location);
}

void UBFFloorMarkSubsystem::BeginStream(const UBFFloorMarkSettings& Settings, const FGameplayTag& Cue, const AActor& Target, const UObject& Source,
	TConstArrayView<TObjectPtr<UFXSystemComponent>> Effects)
{
	const int32 Index = Settings.Streams.IndexOfByPredicate([&Cue](const FBFFloorMarkStream& Row) { return Row.Cue == Cue; });
	if (Index == INDEX_NONE)
	{
		return;
	}
	FStream& Stream = Streams.AddDefaulted_GetRef();
	Stream.Settings = &Settings;
	Stream.Index = Index;
	Stream.Target = &Target;
	Stream.Source = &Source;
	for (UFXSystemComponent* Effect : Effects)
	{
		Stream.Effects.Add(Effect);
	}
}

void UBFFloorMarkSubsystem::EndStream(const UObject& Source)
{
	Streams.RemoveAll([&Source](const FStream& Stream) { return Stream.Source == &Source; });
}

void UBFFloorMarkSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Streams.RemoveAll([](const FStream& Stream) { return !Stream.Settings.IsValid() || !Stream.Target.IsValid() || !Stream.Source.IsValid(); });
	for (FStream& Stream : Streams)
	{
		AdvanceStream(Stream);
	}
	for (int32 Index = Slides.Num() - 1; Index >= 0; --Index)
	{
		if (!AdvanceSlide(Slides[Index]))
		{
			Slides.RemoveAt(Index);
		}
	}
}

void UBFFloorMarkSubsystem::AdvanceStream(FStream& Stream)
{
	const UBFFloorMarkSettings& Settings = *Stream.Settings;
	const AActor& Target = *Stream.Target;
	if (!Settings.Streams.IsValidIndex(Stream.Index))
	{
		return;
	}
	const FBFFloorMarkStream& Row = Settings.Streams[Stream.Index];
	for (const TWeakObjectPtr<UFXSystemComponent>& Weak : Stream.Effects)
	{
		const UFXSystemComponent* Effect = Weak.Get();
		if (!Effect)
		{
			continue;
		}
		const FVector Tip = Effect->GetComponentLocation();
		const FRotator Aim = Effect->GetForwardVector().Rotation();
		const TOptional<FFloatInterval> Touched = BFFloorMarkRules::FindTouchedFloor(Tip.Z - GetFloorHeight(Target), -Aim.Pitch, Row.SpreadDegrees, Row.Reach);
		if (!Touched)
		{
			continue;
		}
		const FVector2D Way(FRotator(0.0, Aim.Yaw, 0.0).Vector());
		for (const float Distance : BFFloorMarkRules::PlaceAlong(*Touched, Row.Shape.HalfLength, Row.Spacing))
		{
			const FVector2D Place = FVector2D(Tip) + Way * Distance;
			if (!BFFloorMarkRules::IsFree(Stream.Places, Place, Row.Spacing))
			{
				continue;
			}
			if (const TOptional<FVector> Floor = FindFloor(Target, Tip, Place))
			{
				Stream.Places.Add(Place);
				AddMark(Settings, Row.Shape, *Floor, Aim.Yaw);
			}
		}
	}
}

FVector UBFFloorMarkSubsystem::FindTips(const FBFFloorMarkSlide& Row, const USkeletalMeshComponent& Mesh, int32 Paw)
{
	const TArray<FBFBossClaw>& Claws = Row.Claws->Paws[Paw].Claws;
	FVector Sum = FVector::ZeroVector;
	for (const FBFBossClaw& Claw : Claws)
	{
		Sum += Mesh.GetSocketTransform(Claw.Bone).TransformPosition(Claw.TipOffset);
	}
	return Claws.IsEmpty() ? Mesh.GetSocketLocation(Row.Claws->Paws[Paw].HitBone) : Sum / Claws.Num();
}

void UBFFloorMarkSubsystem::BeginSlides(const UBFFloorMarkSettings& Settings, const FGameplayTag& Cue, const AActor& Target, const FVector& Landing)
{
	const USkeletalMeshComponent* Body = GetBody(Target);
	for (int32 Index = 0; Body && Index < Settings.Slides.Num(); ++Index)
	{
		const FBFFloorMarkSlide& Row = Settings.Slides[Index];
		if (!Row.Claws || !Row.Cues.HasTagExact(Cue))
		{
			continue;
		}
		for (int32 Paw = 0; Paw < Row.Claws->Paws.Num(); ++Paw)
		{
			const FVector Place = Body->GetSocketLocation(Row.Claws->Paws[Paw].HitBone);
			const bool bWatched = Slides.ContainsByPredicate([Body, Index, Paw](const FSlide& Slide) { return Slide.Mesh == Body && Slide.Index == Index && Slide.Paw == Paw; });
			if (bWatched || FVector::Dist2D(Place, Landing) > PawTolerance)
			{
				continue;
			}
			FSlide& Slide = Slides.AddDefaulted_GetRef();
			Slide.Settings = &Settings;
			Slide.Index = Index;
			Slide.Mesh = Body;
			Slide.Paw = Paw;
			Slide.Start = Slide.Last = Place;
			Slide.StartTips = Slide.LastTips = FindTips(Row, *Body, Paw);
			Slide.LastTime = GetWorld()->GetTimeSeconds();
		}
	}
}

bool UBFFloorMarkSubsystem::AdvanceSlide(FSlide& Slide)
{
	const UBFFloorMarkSettings* Settings = Slide.Settings.Get();
	const USkeletalMeshComponent* Mesh = Slide.Mesh.Get();
	if (!Settings || !Mesh || !Settings->Slides.IsValidIndex(Slide.Index))
	{
		return false;
	}
	const FBFFloorMarkSlide& Row = Settings->Slides[Slide.Index];
	const AActor& Target = *Mesh->GetOwner();
	// The boss's own time: in a hit stop the paw is slow and has not stopped.
	const double Seconds = (GetWorld()->GetTimeSeconds() - Slide.LastTime) * Target.CustomTimeDilation;
	// The cue came earlier in this frame.
	if (Seconds <= 0.0)
	{
		return true;
	}
	const FVector Now = Mesh->GetSocketLocation(Row.Claws->Paws[Slide.Paw].HitBone);
	const double Rise = Now.Z - Slide.Start.Z;
	const bool bEnded = BFFloorMarkRules::HasSlideEnded(Rise, Row.LiftHeight, FVector::Dist2D(Now, Slide.Last), Row.StillSpeed, Seconds);
	if (BFFloorMarkRules::IsPawOnFloor(Rise, Row.LiftHeight))
	{
		Slide.Last = Now;
		Slide.LastTime = GetWorld()->GetTimeSeconds();
		Slide.LastTips = FindTips(Row, *Mesh, Slide.Paw);
	}
	if (!bEnded)
	{
		return true;
	}
	const FVector2D Way(Slide.LastTips - Slide.StartTips);
	if (const TOptional<float> HalfLength = BFFloorMarkRules::FindSlideHalfLength(Way.Size(), Row.MinWay, Row.Shape.HalfLength, Row.MaxHalfLength))
	{
		const FVector2D Middle = 0.5 * (FVector2D(Slide.StartTips) + FVector2D(Slide.LastTips));
		if (const TOptional<FVector> Floor = FindFloor(Target, FVector(Middle, Slide.Last.Z), Middle))
		{
			FBFFloorMarkShape Shape = Row.Shape;
			Shape.HalfLength = *HalfLength;
			AddMark(*Settings, Shape, *Floor, FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)));
		}
	}
	return false;
}

void UBFFloorMarkSubsystem::AddMark(const UBFFloorMarkSettings& Settings, const FBFFloorMarkShape& Shape, const FVector& Floor, float Yaw)
{
	UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(this, Shape.Material, FVector(Settings.HalfHeight, Shape.HalfWidth, Shape.HalfLength), Floor, FRotator(-90.f, Yaw, 0.f));
	if (!Decal)
	{
		return;
	}
	Decal->SetFadeScreenSize(0.f);
	Decal->SetDecalColor(FLinearColor(1.f, 1.f, 1.f, Shape.Opacity));
	Decal->SetFadeIn(0.f, Shape.AppearSeconds);
	Marks.Add(Decal);
	FadingMarks.RemoveAll([](const UDecalComponent* Fading) { return !IsValid(Fading); });
	while (Marks.Num() > Settings.MaxMarks)
	{
		// The component destroys itself when it has faded.
		Marks[0]->SetFadeOut(0.f, Settings.FadeOutSeconds, false);
		FadingMarks.Add(Marks[0]);
		Marks.RemoveAt(0);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFFloorMark add material=%s place=%s yaw=%.1f half_length=%.0f marks=%d fading=%d frame=%llu time=%.4f"), *GetNameSafe(Shape.Material), *Floor.ToCompactString(),
		Yaw, Shape.HalfLength, Marks.Num(), FadingMarks.Num(), GFrameCounter, GetWorld()->GetTimeSeconds());
}

void UBFFloorMarkSubsystem::Clear()
{
	UE_LOG(LogBossFight, Log, TEXT("BFFloorMark clear marks=%d fading=%d time=%.4f"), Marks.Num(), FadingMarks.Num(), GetWorld()->GetTimeSeconds());
	Streams.Reset();
	Slides.Reset();
	for (TArray<TObjectPtr<UDecalComponent>>* List : { &Marks, &FadingMarks })
	{
		for (UDecalComponent* Decal : *List)
		{
			if (IsValid(Decal))
			{
				Decal->DestroyComponent();
			}
		}
		List->Reset();
	}
}
