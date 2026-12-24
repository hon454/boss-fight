#include "Combat/BFDamageApplication.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "BossFight.h"
#include "Character/BFCharacterBase.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageRules.h"
#include "GameplayEffect.h"

namespace BFDamageApplication
{
	EBFAttackHitResult ApplyAttackDamage(UAbilitySystemComponent& SourceASC, UAbilitySystemComponent& TargetASC, TSubclassOf<UGameplayEffect> DamageEffect,
		const UBFAttackDefinition& Attack, float Level, const FHitResult* Hit, bool bGuardedFromAnySide)
	{
		const bool bNegated = BFDamageRules::IsDamageNegatedByState(TargetASC.GetOwnedGameplayTags());
		AActor* Attacker = SourceASC.GetAvatarActor();
		ABFCharacterBase* Target = Cast<ABFCharacterBase>(TargetASC.GetAvatarActor());
		const bool bGuarded = !bNegated && Target && Target->IsGuardingAgainst(Attacker, bGuardedFromAnySide);

		if (DamageEffect)
		{
			FGameplayEffectContextHandle Context = SourceASC.MakeEffectContext();
			Context.AddSourceObject(&Attack);
			if (Hit)
			{
				Context.AddHitResult(*Hit, true);
			}
			const FGameplayEffectSpecHandle Spec = SourceASC.MakeOutgoingSpec(DamageEffect, Level, Context);
			if (Spec.IsValid())
			{
				Spec.Data->SetSetByCallerMagnitude(BFGameplayTags::SetByCaller_AttackMultiplier, Attack.AttackMultiplier);
				if (bGuarded)
				{
					Spec.Data->AddDynamicAssetTag(BFGameplayTags::Damage_Guarded);
				}
				if (Attack.DamageType == EBFDamageType::Fire)
				{
					Spec.Data->AddDynamicAssetTag(BFGameplayTags::Damage_Fire);
				}
				SourceASC.ApplyGameplayEffectSpecToTarget(*Spec.Data, &TargetASC);
			}
		}
		else
		{
			UE_LOG(LogBossFight, Warning, TEXT("BFDamage effect missing attack=%s"), *GetNameSafe(&Attack));
		}

		if (bNegated)
		{
			return EBFAttackHitResult::Negated;
		}
		if (!bGuarded)
		{
			return EBFAttackHitResult::Hit;
		}
		if (!TargetASC.HasMatchingGameplayTag(BFGameplayTags::State_Dead))
		{
			Target->HandleGuardedHit(Attack, Attacker);
		}
		return EBFAttackHitResult::Guarded;
	}
}
