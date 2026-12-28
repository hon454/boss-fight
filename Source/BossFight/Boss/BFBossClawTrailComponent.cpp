#include "Boss/BFBossClawTrailComponent.h"

#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossClawTrailRules.h"
#include "Boss/BFBossClawTrailSettings.h"
#include "BossFight.h"
#include "Combat/BFBoneSweepRules.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// The distance limit splits the sheet; the claws turn too little between frames to need a limit of their own.
	constexpr float NoTurnLimit = 360.f;
}

UBFBossClawTrailComponent::UBFBossClawTrailComponent(const FObjectInitializer& ObjectInitializer)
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

void UBFBossClawTrailComponent::CollectPSOPrecacheData(const FPSOPrecacheParams& BaseParams, FMaterialInterfacePSOPrecacheParamsList& OutParams)
{
	FBFTrailRibbon::CollectPSOPrecacheData(GetMaterial(0), BaseParams, OutParams);
}

void UBFBossClawTrailComponent::BeginPlay()
{
	Super::BeginPlay();
	if (Settings)
	{
		// Before the first trail, so its pipeline states are ready when it is drawn.
		SetMaterial(0, Settings->Material);
	}
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	PoseMesh = Character ? Character->GetMesh() : nullptr;
	if (PoseMesh)
	{
		PoseFinalizedHandle = PoseMesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::OnPoseFinalized));
	}
}

void UBFBossClawTrailComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PoseMesh)
	{
		PoseMesh->UnregisterOnBoneTransformsFinalizedDelegate(PoseFinalizedHandle);
		PoseMesh = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UBFBossClawTrailComponent::BeginAttack(const UBFBossAttackDefinition& Attack)
{
	EndAttack();
	if (!Settings || !Attack.Montage || !Settings->Attacks.Contains(&Attack))
	{
		return;
	}
	Montage = Attack.Montage;
	for (const FAnimNotifyEvent& Notify : Montage->Notifies)
	{
		if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<UBFAnimNotifyState_HitWindow>())
		{
			Windows.Add({ FFloatInterval(Notify.GetTriggerTime(), Notify.GetEndTriggerTime()) });
		}
	}
	Windows.Sort([](const FWindow& A, const FWindow& B) { return A.Seconds.Min < B.Seconds.Min; });
	for (int32 Index = 0; Index < Windows.Num(); ++Index)
	{
		Windows[Index].Paw = BFBossClawTrailRules::FindPaw(Settings->Paws, BFBoneSweepRules::SelectWindowShapes(Attack.Shapes, Attack.WindowShapes, Index));
	}
}

void UBFBossClawTrailComponent::EndAttack()
{
	StopRecording();
	Windows.Reset();
	LastMoment.Reset();
	Montage = nullptr;
}

void UBFBossClawTrailComponent::ClearTrail()
{
	EndAttack();
	Ribbons.Reset();
	if (GetNumSections() > 0)
	{
		ClearAllMeshSections();
	}
}

bool UBFBossClawTrailComponent::IsDrawing() const
{
	return Ribbons.ContainsByPredicate([](const FRibbon& Ribbon) { return Ribbon.bRecording; });
}

void UBFBossClawTrailComponent::StopRecording()
{
	for (FRibbon& Ribbon : Ribbons)
	{
		Ribbon.bRecording = false;
	}
}

void UBFBossClawTrailComponent::OnPoseFinalized()
{
	if (!Settings || (Windows.IsEmpty() && Ribbons.IsEmpty()))
	{
		LastWorldSeconds = -1.0;
		return;
	}

	// Age follows the boss's own time, so hit stop freezes the trail with the claws. A pose can be finalized twice in one frame.
	const UWorld* World = GetWorld();
	const double Delta = World->GetTimeSeconds() == LastWorldSeconds ? 0.0 : World->GetDeltaSeconds() * GetOwner()->CustomTimeDilation;
	LastWorldSeconds = World->GetTimeSeconds();
	Clock += Delta;

	if (!Windows.IsEmpty())
	{
		Record(Delta);
	}
	Draw();
}

TOptional<UBFBossClawTrailComponent::FMoment> UBFBossClawTrailComponent::TakeMoment() const
{
	const UAnimInstance* AnimInstance = PoseMesh->GetAnimInstance();
	const FAnimMontageInstance* Instance = AnimInstance ? AnimInstance->GetActiveInstanceForMontage(Montage) : nullptr;
	if (!Instance)
	{
		return TOptional<FMoment>();
	}
	FMoment Moment;
	Moment.Position = Instance->GetPosition();
	Moment.Time = Clock;
	for (const FBFBossClawPaw& Paw : Settings->Paws)
	{
		TArray<FVector>& Tips = Moment.Tips.AddDefaulted_GetRef();
		for (const FBFBossClaw& Claw : Paw.Claws)
		{
			Tips.Add(PoseMesh->GetSocketTransform(Claw.Bone).TransformPosition(Claw.TipOffset));
		}
	}
	return Moment;
}

TArray<FBFSwordTrailSample> UBFBossClawTrailComponent::MakeSamples(const FMoment& Moment, int32 Paw) const
{
	TArray<FBFSwordTrailSample> Samples;
	for (const FBFBossClawTrailEdge& Edge : BFBossClawTrailRules::MakeEdges(Moment.Tips[Paw], Settings->ClawSheetWidth, Settings->SheetMargin))
	{
		Samples.Add({ Edge.Start, Edge.End, Moment.Time });
	}
	return Samples;
}

UBFBossClawTrailComponent::FRibbon* UBFBossClawTrailComponent::FindRecording(int32 Paw)
{
	return Ribbons.FindByPredicate([Paw](const FRibbon& Ribbon) { return Ribbon.bRecording && Ribbon.Paw == Paw; });
}

void UBFBossClawTrailComponent::Record(double DeltaSeconds)
{
	const TOptional<FMoment> Moment = TakeMoment();
	if (!Moment || !LastMoment || LastMoment->Tips.Num() != Moment->Tips.Num())
	{
		StopRecording();
		LastMoment = Moment;
		return;
	}
	// The player moves after the boss's pose is final (UBFBossBodyPushOutComponent), so a hit slows the boss from the next pose on: the first
	// pose seen here in hit stop has moved slowly too.
	const bool bHitStop = GetOwner()->CustomTimeDilation < 1.f;
	for (int32 Paw = 0; Paw < Moment->Tips.Num() && DeltaSeconds > 0.0; ++Paw)
	{
		FRibbon* Ribbon = FindRecording(Paw);
		const TOptional<double> StartTime = FindStartTime(*LastMoment, *Moment, Paw);
		const EBFBossClawTrailChange Change = BFBossClawTrailRules::ChooseChange(Ribbon != nullptr, StartTime.IsSet(), bHitStop);
		if (Change == EBFBossClawTrailChange::Begin)
		{
			Begin(*LastMoment, *Moment, Paw, *StartTime);
		}
		else if (Change == EBFBossClawTrailChange::End)
		{
			Ribbon->bRecording = false;
		}
		else if (Change != EBFBossClawTrailChange::None)
		{
			const TArray<FBFSwordTrailSample> Samples = MakeSamples(*Moment, Paw);
			for (int32 Sheet = 0; Sheet < Ribbon->Sheets.Num(); ++Sheet)
			{
				Change == EBFBossClawTrailChange::Add ? Ribbon->Sheets[Sheet].Add(Samples[Sheet]) : Ribbon->Sheets[Sheet].MoveLast(Samples[Sheet]);
			}
		}
	}
	LastMoment = Moment;
}

TOptional<double> UBFBossClawTrailComponent::FindStartTime(const FMoment& From, const FMoment& To, int32 Paw) const
{
	FBFBossClawTrailStep Step{ From.Position, To.Position, To.Time - From.Time };
	Step.Speed = BFBossClawTrailRules::SlowestSpeed(From.Tips[Paw], To.Tips[Paw], Step.Seconds);
	for (const FWindow& Window : Windows)
	{
		if (const TOptional<double> Drawn = Window.Paw == Paw ? BFBossClawTrailRules::FindDrawnSeconds(Step, Window.Seconds, Settings->LeadSeconds, Settings->MinSpeed) : TOptional<double>())
		{
			return To.Time - *Drawn;
		}
	}
	return TOptional<double>();
}

void UBFBossClawTrailComponent::Begin(const FMoment& From, const FMoment& To, int32 Paw, double StartTime)
{
	FRibbon Ribbon;
	Ribbon.Paw = Paw;
	Ribbon.StartTime = StartTime;
	Ribbon.bRecording = true;
	const TArray<FBFSwordTrailSample> First = MakeSamples(From, Paw);
	const TArray<FBFSwordTrailSample> Second = MakeSamples(To, Paw);
	for (int32 Sheet = 0; Sheet < First.Num(); ++Sheet)
	{
		FBFTrailRibbon& Added = Ribbon.Sheets.Add_GetRef(FBFTrailRibbon(FindFreeSection(Ribbon.Sheets)));
		Added.Add(First[Sheet]);
		Added.Add(Second[Sheet]);
	}
	Ribbons.Add(MoveTemp(Ribbon));
	UE_LOG(LogBossFight, Log, TEXT("BFBossClawTrail begin montage=%s paw=%s position=%.4f frame=%llu time=%.4f"), *GetNameSafe(Montage), *Settings->Paws[Paw].HitBone.ToString(), To.Position,
		GFrameCounter, GetWorld()->GetTimeSeconds());
}

int32 UBFBossClawTrailComponent::FindFreeSection(TConstArrayView<FBFTrailRibbon> Taken) const
{
	int32 Section = 0;
	const auto IsShownIn = [&Section](const FBFTrailRibbon& Sheet) { return Sheet.GetSection() == Section; };
	while (Taken.ContainsByPredicate(IsShownIn) || Ribbons.ContainsByPredicate([&IsShownIn](const FRibbon& Ribbon) { return Ribbon.Sheets.ContainsByPredicate(IsShownIn); }))
	{
		++Section;
	}
	return Section;
}

void UBFBossClawTrailComponent::Draw()
{
	for (int32 Index = Ribbons.Num() - 1; Index >= 0; --Index)
	{
		FRibbon& Ribbon = Ribbons[Index];
		// A young trail fades from the place where it began, so it has no blunt end.
		const float Span = static_cast<float>(FMath::Min<double>(Settings->Lifetime, Clock - Ribbon.StartTime));
		for (FBFTrailRibbon& Sheet : Ribbon.Sheets)
		{
			Sheet.Prune(Clock, Settings->Lifetime, Ribbon.bRecording);
			if (GetMaterial(Sheet.GetSection()) != Settings->Material)
			{
				SetMaterial(Sheet.GetSection(), Settings->Material);
			}
			Sheet.Draw(*this, BFSwordTrailRules::BuildPoints(Sheet.GetSamples(), Clock, Span, NoTurnLimit, Settings->MaxStepDistance), Span, Settings->Color);
		}
		// The sheets of one ribbon have samples of the same moments, so they empty together.
		if (!Ribbon.Sheets.ContainsByPredicate([](const FBFTrailRibbon& Sheet) { return !Sheet.IsEmpty(); }))
		{
			Ribbons.RemoveAt(Index);
		}
	}
}
