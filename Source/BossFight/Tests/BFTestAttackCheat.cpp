#include "CoreMinimal.h"

#if WITH_EDITOR

#include "BossFight.h"
#include "Combat/BFAttackDefinition.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "Tests/BFTestAttackRules.h"
#include "Tests/BFTestHitSweepActor.h"

namespace
{
	const TCHAR* TestAttackEffectClassPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");
	const TCHAR* TestAttackUsage = TEXT("bf.Cheat.TestAttack [interval_s] [attack_power] [front|back|left|right|rotate] [guard_stamina_cost] [small|large] [stagger|smallblow|largeblow|faceplant]. Defaults 2 100 front 30 small stagger. No argument or off stops it.");

	TMap<TObjectKey<UWorld>, TWeakObjectPtr<ABFTestHitSweepActor>> Attackers;

	UWorld* FindTestAttackWorld(UWorld* World)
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

	void StopAttacker(UWorld& World)
	{
		TWeakObjectPtr<ABFTestHitSweepActor> Existing;
		if (Attackers.RemoveAndCopyValue(&World, Existing) && Existing.IsValid())
		{
			UE_LOG(LogBossFight, Log, TEXT("BFTestAttack off world=%s actor=%s"), *World.GetName(), *Existing->GetName());
			Existing->Destroy();
		}
	}

	void StartAttacker(UWorld& World, const BFTestAttackRules::FBFTestAttackCommand& Command)
	{
		APlayerController* Controller = World.GetFirstPlayerController();
		APawn* Player = Controller ? Controller->GetPawn() : nullptr;
		UClass* DamageEffectClass = LoadClass<UGameplayEffect>(nullptr, TestAttackEffectClassPath);
		if (!Player || !DamageEffectClass)
		{
			UE_LOG(LogBossFight, Warning, TEXT("BFTestAttack not started player=%s effect=%s"), *GetNameSafe(Player), *GetNameSafe(DamageEffectClass));
			return;
		}
		StopAttacker(World);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		ABFTestHitSweepActor* Attacker = World.SpawnActor<ABFTestHitSweepActor>(ABFTestHitSweepActor::StaticClass(), FTransform::Identity, Params);
		if (!Attacker)
		{
			return;
		}
		UBFAttackDefinition* Attack = NewObject<UBFAttackDefinition>(Attacker);
		Attack->GuardStaminaCost = Command.GuardStaminaCost;
		Attack->GuardHitSize = Command.GuardHitSize;
		Attack->HitGrade = Command.HitGrade;
		Attacker->Configure(Attack, DamageEffectClass, Command.AttackPower, FVector::ZeroVector, FVector::ZeroVector, BFTestAttackRules::SweepRadius,
			Command.IntervalSeconds, Command.IntervalSeconds, FMath::Min(BFTestAttackRules::DebugDrawSeconds, Command.IntervalSeconds));
		Attacker->Follow(Player, Command.Direction, Command.bRotate);
		Attackers.Add(&World, Attacker);
		UE_LOG(LogBossFight, Log, TEXT("BFTestAttack on world=%s player=%s interval=%.3f attack_power=%.2f direction=%s guard_stamina_cost=%.2f guard_hit=%s hit_grade=%s"), *World.GetName(),
			*Player->GetName(), Command.IntervalSeconds, Command.AttackPower, Command.bRotate ? TEXT("rotate") : *UEnum::GetValueAsString(Command.Direction), Command.GuardStaminaCost,
			*UEnum::GetValueAsString(Command.GuardHitSize), *UEnum::GetValueAsString(Command.HitGrade));
	}

	FAutoConsoleCommandWithWorldAndArgs TestAttackCommand(
		TEXT("bf.Cheat.TestAttack"),
		TestAttackUsage,
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWorld* GameWorld = FindTestAttackWorld(World);
			if (!GameWorld)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFTestAttack needs a running game world. %s"), TestAttackUsage);
				return;
			}
			const TOptional<BFTestAttackRules::FBFTestAttackCommand> Command = BFTestAttackRules::ParseCommand(Args);
			if (!Command)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFTestAttack bad arguments. %s"), TestAttackUsage);
				return;
			}
			if (Command->bOff)
			{
				StopAttacker(*GameWorld);
				UE_LOG(LogBossFight, Log, TEXT("BFTestAttack stopped world=%s"), *GameWorld->GetName());
				return;
			}
			StartAttacker(*GameWorld, *Command);
		}));
}

#endif
