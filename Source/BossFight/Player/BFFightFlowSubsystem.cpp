#include "Player/BFFightFlowSubsystem.h"

#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

bool UBFFightFlowSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBFFightFlowSubsystem::HandleBossDefeated(ABFBossCharacter& Boss)
{
	if (bBossDefeated)
	{
		return;
	}
	bBossDefeated = true;
	UWorld* World = GetWorld();
	UE_LOG(LogBossFight, Log, TEXT("BFFlow boss defeated boss=%s time=%.4f frame=%llu"), *Boss.GetName(), World->GetTimeSeconds(), GFrameCounter);
	OnBossDefeated.Broadcast(Boss);
}

void UBFFightFlowSubsystem::StartRetry()
{
	UWorld* World = GetWorld();
	ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
	// The player moves to the entrance first, so the first distance the boss tree measures is from there.
	if (Player)
	{
		Player->Respawn();
	}
	int32 BossCount = 0;
	for (TActorIterator<ABFBossCharacter> It(World); It; ++It)
	{
		It->ResetForRetry();
		++BossCount;
	}

	bBossDefeated = false;
	++RetryCount;
	UE_LOG(LogBossFight, Log, TEXT("BFFlow retry count=%d player=%s bosses=%d time=%.4f frame=%llu"), RetryCount, *GetNameSafe(Player), BossCount, World->GetTimeSeconds(), GFrameCounter);
	OnRetryStarted.Broadcast(RetryCount);
}
