#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Animation/AnimMontage.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLookAtSettings.h"
#include "Boss/BFBossPatternSet.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"

namespace
{
	const TCHAR* MontageUsage = TEXT("bf.Cheat.BossMontage <montage object path> [play_rate]. off stops every montage on the boss.");
	const TCHAR* LookAtUsage = TEXT("bf.Cheat.BossLookAt on|off|<look-at settings object path>.");
	const TCHAR* PatternUsage = TEXT("bf.Cheat.BossPattern <pattern name>|choose [pattern set object path]. Starts the pattern through the boss attack ability against the player, as the StateTree does. The set defaults to the dragon's phase 1 patterns.");
	const TCHAR* DefaultPatternSetPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Patterns_Phase1.DA_Dragon_Patterns_Phase1");
	const TCHAR* AIUsage = TEXT("bf.Cheat.BossAI on|off. Starts or stops the boss StateTree.");
	const TCHAR* StepUsage = TEXT("bf.Cheat.BossApproach | bf.Cheat.BossTurn | bf.Cheat.BossRecover. Runs one action through the same combat component functions as its StateTree task until the action ends. Stop the tree first with bf.Cheat.BossAI off.");

	ABFBossCharacter* FindBoss(UWorld* World);

	// One cheat step at a time, ticked every engine frame until the component says it is done.
	FTSTicker::FDelegateHandle StepTicker;
	// Runs when the step ends or is replaced, as the StateTree task's ExitState does.
	TFunction<void()> StepExit;

	void FinishStep()
	{
		StepTicker.Reset();
		TFunction<void()> Exit = MoveTemp(StepExit);
		StepExit = nullptr;
		if (Exit)
		{
			Exit();
		}
	}

	void StopStep()
	{
		if (StepTicker.IsValid())
		{
			FTSTicker::RemoveTicker(StepTicker);
			UE_LOG(LogBossFight, Log, TEXT("BFBossStep replaced frame=%llu"), GFrameCounter);
			FinishStep();
		}
	}

	void RunStep(const TCHAR* Name, UWorld* World, TFunction<EBFBossStepResult(UBFBossCombatComponent&, float)> Step, TFunction<void(UBFBossCombatComponent&)> OnExit = nullptr)
	{
		ABFBossCharacter* Boss = FindBoss(World);
		UBFBossCombatComponent* Combat = Boss ? Boss->FindComponentByClass<UBFBossCombatComponent>() : nullptr;
		if (!Combat)
		{
			UE_LOG(LogBossFight, Warning, TEXT("BFBossStep %s needs a boss with a combat component in a running game world. %s"), Name, StepUsage);
			return;
		}
		StopStep();
		UE_LOG(LogBossFight, Log, TEXT("BFBossStep %s begin boss=%s frame=%llu time=%.4f"), Name, *Boss->GetName(), GFrameCounter, Boss->GetWorld()->GetTimeSeconds());
		const FString StepName(Name);
		TWeakObjectPtr<UBFBossCombatComponent> WeakCombat(Combat);
		StepExit = [WeakCombat, OnExit]()
		{
			if (UBFBossCombatComponent* Live = WeakCombat.Get(); Live && OnExit)
			{
				OnExit(*Live);
			}
		};
		StepTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([StepName, WeakCombat, Step](float)
		{
			UBFBossCombatComponent* Live = WeakCombat.Get();
			if (!Live || !Live->GetWorld())
			{
				FinishStep();
				return false;
			}
			const EBFBossStepResult Result = Step(*Live, Live->GetWorld()->GetDeltaSeconds());
			if (Result == EBFBossStepResult::Running)
			{
				return true;
			}
			UE_LOG(LogBossFight, Log, TEXT("BFBossStep %s end result=%s frame=%llu time=%.4f"), *StepName, Result == EBFBossStepResult::Done ? TEXT("done") : TEXT("failed"), GFrameCounter,
				Live->GetWorld()->GetTimeSeconds());
			FinishStep();
			return false;
		}));
	}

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
			const UBFBossPatternSet* PatternSet = LoadObject<UBFBossPatternSet>(nullptr, Args.Num() > 1 ? *Args[1] : DefaultPatternSetPath);
			if (!PatternSet)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFBossPattern cheat found no pattern set. %s"), PatternUsage);
				return;
			}
			const bool bStarted = Args[0] == TEXT("choose") ? Combat->TryStartChosenAttack(*PatternSet, Target) : Combat->StartPatternByName(*PatternSet, FName(*Args[0]), Target);
			UE_LOG(LogBossFight, Log, TEXT("BFBossPattern cheat boss=%s arg=%s set=%s started=%d"), *Boss->GetName(), *Args[0], *PatternSet->GetName(), bStarted ? 1 : 0);
		}));

	FAutoConsoleCommandWithWorldAndArgs BossAICommand(
		TEXT("bf.Cheat.BossAI"),
		AIUsage,
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ABFBossCharacter* Boss = FindBoss(World);
			UStateTreeComponent* Tree = Boss ? Boss->FindComponentByClass<UStateTreeComponent>() : nullptr;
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

	FAutoConsoleCommandWithWorld BossApproachCommand(
		TEXT("bf.Cheat.BossApproach"),
		StepUsage,
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			// The same stop distance as the Approach state binds: ApproachStopDistance plus ApproachStopTravel.
			RunStep(TEXT("approach"), World, [](UBFBossCombatComponent& Combat, float)
				{
					const UBFBossCombatSettings* Settings = Combat.GetSettings();
					return Settings ? Combat.StepApproach(Settings->ApproachStopDistance + Settings->ApproachStopTravel) : EBFBossStepResult::Failed;
				},
				[](UBFBossCombatComponent& Combat)
				{
					if (UBFBossLocomotionComponent* Locomotion = Combat.GetLocomotion())
					{
						Locomotion->StopMoving();
					}
				});
		}));

	FAutoConsoleCommandWithWorld BossTurnCommand(
		TEXT("bf.Cheat.BossTurn"),
		StepUsage,
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			RunStep(TEXT("turn"), World, [](UBFBossCombatComponent& Combat, float) { return Combat.StepTurn(); });
		}));

	FAutoConsoleCommandWithWorld BossRecoverCommand(
		TEXT("bf.Cheat.BossRecover"),
		StepUsage,
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			// Same calls as the Recover task: roll the time on entry, count it down, then clear State.Boss.Recovering (also on replacement).
			TSharedRef<TOptional<float>> Remaining = MakeShared<TOptional<float>>();
			RunStep(TEXT("recover"), World, [Remaining](UBFBossCombatComponent& Combat, float DeltaSeconds)
			{
				if (!Remaining->IsSet())
				{
					*Remaining = Combat.BeginRecovery();
					return EBFBossStepResult::Running;
				}
				*Remaining = Remaining->GetValue() - DeltaSeconds;
				if (Remaining->GetValue() > 0.f)
				{
					return EBFBossStepResult::Running;
				}
				return EBFBossStepResult::Done;
			}, [](UBFBossCombatComponent& Combat) { Combat.FinishRecovery(); });
		}));
}

#endif
