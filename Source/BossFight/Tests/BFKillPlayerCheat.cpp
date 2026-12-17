#include "CoreMinimal.h"

#if WITH_EDITOR

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "BossFight.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Package.h"

namespace
{
	const TCHAR* KillPlayerUsage = TEXT("bf.Cheat.KillPlayer. Sets the player's HP to 0 through a gameplay effect, so the player dies as from a killing blow without an attack, with no hit sound.");

	UWorld* FindKillPlayerGameWorld(UWorld* World)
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

	FAutoConsoleCommandWithWorldAndArgs KillPlayerCommand(
		TEXT("bf.Cheat.KillPlayer"),
		KillPlayerUsage,
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWorld* GameWorld = FindKillPlayerGameWorld(World);
			APlayerController* Controller = GameWorld ? GameWorld->GetFirstPlayerController() : nullptr;
			APawn* Player = Controller ? Controller->GetPawn() : nullptr;
			UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player);
			if (!ASC || !ASC->HasAttributeSetForAttribute(UBFCombatAttributeSet::GetHPAttribute()))
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFKillPlayer needs a player with HP in a running game world. %s"), KillPlayerUsage);
				return;
			}

			// The HP change goes through the attribute set like any damage, so the out of HP event starts the death ability.
			UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGameplayEffect::StaticClass(), TEXT("GE_Cheat_KillPlayer")));
			Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
			FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
			Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
			Modifier.ModifierOp = EGameplayModOp::Override;
			Modifier.ModifierMagnitude = FScalableFloat(0.f);

			const float OldHP = ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			ASC->ApplyGameplayEffectToSelf(Effect, 1.f, ASC->MakeEffectContext());
			UE_LOG(LogBossFight, Log, TEXT("BFKillPlayer world=%s player=%s old_hp=%.2f new_hp=%.2f"), *GameWorld->GetName(), *Player->GetName(), OldHP,
				ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()));
		}));
}

#endif
