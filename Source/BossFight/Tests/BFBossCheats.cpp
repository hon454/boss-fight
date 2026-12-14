#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Animation/AnimMontage.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLookAtSettings.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace
{
	const TCHAR* MontageUsage = TEXT("bf.Cheat.BossMontage <montage object path> [play_rate]. off stops every montage on the boss.");
	const TCHAR* LookAtUsage = TEXT("bf.Cheat.BossLookAt on|off|<look-at settings object path>.");
	const TCHAR* PatternUsage = TEXT("bf.Cheat.BossPattern <pattern name>. Starts the attack of the pattern through the boss attack ability against the player, as the StateTree does. The attack is DA_Dragon_Attack_<pattern name>.");
	const TCHAR* AIUsage = TEXT("bf.Cheat.BossAI on|off. Starts or stops the boss StateTree.");
	const TCHAR* TurnUsage = TEXT("bf.Cheat.BossTurn. Turns the boss in place toward the player once, as the StateTree task does. Stop the tree first with bf.Cheat.BossAI off.");

	UWorld* FindGameWorld(UWorld* World)
	{
		if (World && World->IsGameWorld())
		{
			return World;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.World() && Context.World()->IsGameWorld())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	ABFBossCharacter* FindBoss(UWorld* World)
	{
		UWorld* GameWorld = FindGameWorld(World);
		if (!GameWorld)
		{
			return nullptr;
		}
		for (TActorIterator<ABFBossCharacter> It(GameWorld); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	UBFBossAnimInstance* FindBossAnimInstance(ABFBossCharacter* Boss)
	{
		return Boss && Boss->GetMesh() ? Cast<UBFBossAnimInstance>(Boss->GetMesh()->GetAnimInstance()) : nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs BossMontageCommand(
		TEXT("bf.Cheat.BossMontage"),
		MontageUsage,
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ABFBossCharacter* Boss = FindBoss(World);
			UAnimInstance* AnimInstance = Boss && Boss->GetMesh() ? Boss->GetMesh()->GetAnimInstance() : nullptr;
			if (!AnimInstance || Args.Num() < 1)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFBossMontage needs a boss in a running game world. %s"), MontageUsage);
				return;
			}
			if (Args[0] == TEXT("off"))
			{
				AnimInstance->Montage_Stop(0.f);
				UE_LOG(LogBossFight, Log, TEXT("BFBossMontage stopped boss=%s"), *Boss->GetName());
				return;
			}
			UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, *Args[0]);
			const float PlayRate = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 1.f;
			if (!Montage || PlayRate <= 0.f)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFBossMontage bad arguments. %s"), MontageUsage);
				return;
			}
			const float Length = AnimInstance->Montage_Play(Montage, PlayRate);
			UE_LOG(LogBossFight, Log, TEXT("BFBossMontage play boss=%s montage=%s rate=%.2f length=%.3f location=%s yaw=%.2f"), *Boss->GetName(), *Montage->GetName(), PlayRate, Length,
				*Boss->GetActorLocation().ToCompactString(), Boss->GetActorRotation().Yaw);
		}));

	FAutoConsoleCommandWithWorldAndArgs BossLookAtCommand(
		TEXT("bf.Cheat.BossLookAt"),
		LookAtUsage,
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ABFBossCharacter* Boss = FindBoss(World);
			UBFBossAnimInstance* AnimInstance = FindBossAnimInstance(Boss);
			if (!AnimInstance || Args.Num() < 1)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFBossLookAt needs a boss with UBFBossAnimInstance in a running game world. %s"), LookAtUsage);
				return;
			}
			if (Args[0] == TEXT("on") || Args[0] == TEXT("off"))
			{
				AnimInstance->SetLookAtEnabled(Args[0] == TEXT("on"));
			}
			else if (const UBFBossLookAtSettings* Settings = LoadObject<UBFBossLookAtSettings>(nullptr, *Args[0]))
			{
				AnimInstance->SetLookAtSettings(Settings);
			}
			else
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFBossLookAt bad arguments. %s"), LookAtUsage);
				return;
			}
			UE_LOG(LogBossFight, Log, TEXT("BFBossLookAt boss=%s arg=%s settings=%s"), *Boss->GetName(), *Args[0], *GetNameSafe(AnimInstance->GetLookAtSettings()));
		}));

	FAutoConsoleCommandWithWorldAndArgs BossPatternCommand(
		TEXT("bf.Cheat.BossPattern"),
		PatternUsage,
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ABFBossCharacter* Boss = FindBoss(World);
			UBFBossCombatComponent* Combat = Boss ? Boss->FindComponentByClass<UBFBossCombatComponent>() : nullptr;
			AActor* Target = Combat ? Combat->GetTarget() : nullptr;
			if (!Target || Args.Num() < 1)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFBossPattern cheat needs a boss with a combat component and a player in a running game world. %s"), PatternUsage);
				return;
			}
			const FString AttackPath = FString::Printf(TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_%s.DA_Dragon_Attack_%s"), *Args[0], *Args[0]);
			const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, *AttackPath);
			if (!Attack)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFBossPattern cheat found no attack for the pattern %s. %s"), *Args[0], PatternUsage);
				return;
			}
			const bool bStarted = Combat->StartAttack(Target, Attack);
			UE_LOG(LogBossFight, Log, TEXT("BFBossPattern cheat boss=%s attack=%s started=%d"), *Boss->GetName(), *Attack->GetName(), bStarted ? 1 : 0);
		}));

	FAutoConsoleCommandWithWorldAndArgs BossAICommand(
		TEXT("bf.Cheat.BossAI"),
		AIUsage,
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ABFBossCharacter* Boss = FindBoss(World);
			UStateTreeAIComponent* Tree = Boss ? Boss->GetStateTreeAI() : nullptr;
			if (!Tree || Args.Num() < 1 || (Args[0] != TEXT("on") && Args[0] != TEXT("off")))
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFBossAI cheat needs a boss with a StateTree in a running game world. %s"), AIUsage);
				return;
			}
			if (Args[0] == TEXT("on"))
			{
				Tree->StartLogic();
			}
			else
			{
				Tree->StopLogic(TEXT("Cheat"));
			}
			UE_LOG(LogBossFight, Log, TEXT("BFBossAI cheat boss=%s arg=%s running=%d"), *Boss->GetName(), *Args[0], Tree->IsRunning() ? 1 : 0);
		}));

	FAutoConsoleCommandWithWorld BossTurnCommand(
		TEXT("bf.Cheat.BossTurn"),
		TurnUsage,
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			ABFBossCharacter* Boss = FindBoss(World);
			const UBFBossCombatComponent* Combat = Boss ? Boss->GetCombat() : nullptr;
			const AActor* Target = Combat ? Combat->GetTarget() : nullptr;
			if (!Target)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFBossTurn cheat needs a boss and a player in a running game world. %s"), TurnUsage);
				return;
			}
			const bool bTurning = Boss->GetLocomotion()->TurnToward(Target) == EBFBossMoveResult::Turning;
			UE_LOG(LogBossFight, Log, TEXT("BFBossTurn cheat boss=%s turning=%d"), *Boss->GetName(), bTurning ? 1 : 0);
		}));
}

#endif
