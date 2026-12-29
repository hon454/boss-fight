#include "Boss/BFBossWindComponent.h"

#include "Boss/BFBossWindRules.h"
#include "Boss/BFBossWindSettings.h"
#include "BossFight.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

namespace
{
	const FName PlaceNames[] = { TEXT("Gust0Place"), TEXT("Gust1Place"), TEXT("Gust2Place"), TEXT("Gust3Place") };
	const FName BlowNames[] = { TEXT("Gust0Blow"), TEXT("Gust1Blow"), TEXT("Gust2Blow"), TEXT("Gust3Blow") };
	const FName WaveName(TEXT("Wave"));
	static_assert(UE_ARRAY_COUNT(PlaceNames) == BFBossWindRules::MaxGusts && UE_ARRAY_COUNT(BlowNames) == BFBossWindRules::MaxGusts);
}

UBFBossWindComponent::UBFBossWindComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the notifies of this frame.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UBFBossWindComponent::BeginPlay()
{
	Super::BeginPlay();
	WriteGusts();
}

void UBFBossWindComponent::Blow(EBFBossWind Kind, const FVector& Source, double FloorZ)
{
	if (!Settings)
	{
		return;
	}
	const FBFBossWindGust Gust = BFBossWindRules::MakeGust(Settings->GetShape(Kind), Settings->Height, Source, FloorZ, GetOwner()->GetActorForwardVector());
	if (Gust.Speed > 0.f)
	{
		BFBossWindRules::Add(Gusts, Gust);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFBossWind blow kind=%s origin=%s height=%.0f speed=%.0f reach=%.0f gusts=%d time=%.4f"), *UEnum::GetValueAsString(Kind), *Gust.Origin.ToCompactString(),
		Source.Z - FloorZ, Gust.Speed, Gust.Reach, Gusts.Num(), GetWorld()->GetTimeSeconds());
}

void UBFBossWindComponent::ResetForRetry()
{
	Gusts.Reset();
	WriteGusts();
}

void UBFBossWindComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Settings)
	{
		BFBossWindRules::Advance(Gusts, Settings->Wave, DeltaTime);
		WriteGusts();
	}
}

void UBFBossWindComponent::WriteGusts() const
{
	UMaterialParameterCollectionInstance* Values = Settings && Settings->Collection ? GetWorld()->GetParameterCollectionInstance(Settings->Collection) : nullptr;
	if (!Values)
	{
		return;
	}
	const FBFBossWindWave& Wave = Settings->Wave;
	bool bWritten = Values->SetVectorParameterValue(WaveName, FLinearColor(Wave.FrontSpeed, Wave.RiseSeconds, Wave.FallSeconds, Settings->Strength));
	for (int32 Index = 0; Index < BFBossWindRules::MaxGusts; ++Index)
	{
		const FBFBossWindGust Gust = Gusts.IsValidIndex(Index) ? Gusts[Index] : FBFBossWindGust();
		bWritten &= Values->SetVectorParameterValue(PlaceNames[Index], FLinearColor(Gust.Origin.X, Gust.Origin.Y, Gust.Origin.Z, Gust.Age));
		bWritten &= Values->SetVectorParameterValue(BlowNames[Index], FLinearColor(Gust.Forward.X, Gust.Forward.Y, Gust.Speed * Settings->Strength, Gust.Reach));
	}
	ensureMsgf(bWritten, TEXT("%s has not all the parameters of the wind"), *GetNameSafe(Settings->Collection));
}
