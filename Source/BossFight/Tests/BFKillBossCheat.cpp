#include "CoreMinimal.h"

#if WITH_EDITOR

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Package.h"

namespace
{
	const TCHAR* KillBossUsage = TEXT("bf.Cheat.KillBoss. Sets the boss's HP to 0 through a gameplay effect, so the boss dies as from a killing blow and the victory screen starts.");

	UWorld* FindKillBossGameWorld(UWorld* World)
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

	FAutoConsoleCommandWithWorldAndArgs KillBossCommand(
		TEXT("bf.Cheat.KillBoss"),
		KillBossUsage,
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			// TActorIterator checks its world, so a call with no game world (the editor without PIE) stops here.
			UWorld* GameWorld = FindKillBossGameWorld(World);
			if (!GameWorld)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFKillBoss needs a running game world. %s"), KillBossUsage);
				return;
			}
			ABFBossCharacter* Boss = nullptr;
			for (TActorIterator<ABFBossCharacter> It(GameWorld); It; ++It)
			{
				Boss = *It;
				break;
			}
			UAbilitySystemComponent* ASC = Boss ? Boss->GetAbilitySystemComponent() : nullptr;
			if (!ASC || !ASC->HasAttributeSetForAttribute(UBFCombatAttributeSet::GetHPAttribute()))
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFKillBoss needs a boss with HP in a running game world. %s"), KillBossUsage);
				return;
			}

			// The HP change goes through the attribute set like any damage, so the out of HP event starts the boss's death.
			UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGameplayEffect::StaticClass(), TEXT("GE_Cheat_KillBoss")));
			Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
			FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
			Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
			Modifier.ModifierOp = EGameplayModOp::Override;
			Modifier.ModifierMagnitude = FScalableFloat(0.f);

			const float OldHP = ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			ASC->ApplyGameplayEffectToSelf(Effect, 1.f, ASC->MakeEffectContext());
			UE_LOG(LogBossFight, Log, TEXT("BFKillBoss world=%s boss=%s old_hp=%.2f new_hp=%.2f"), *GameWorld->GetName(), *Boss->GetName(), OldHP,
				ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()));
		}));
}

#endif
