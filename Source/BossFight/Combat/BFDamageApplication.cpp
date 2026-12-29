#include "Combat/BFDamageApplication.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "BossFight.h"
#include "Character/BFCharacterBase.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageRules.h"
#include "Engine/World.h"
#include "GameplayEffect.h"

namespace
{
	void ExecuteHitCue(const FGameplayTag& CueTag, UAbilitySystemComponent& TargetASC, const UBFAttackDefinition& Attack, AActor* Attacker, FGameplayCueParameters Parameters)
	{
		Parameters.SourceObject = &Attack;
		Parameters.Instigator = Attacker;
		Parameters.EffectCauser = Attacker;
		UE_LOG(LogBossFight, Log, TEXT("BFHitSound cue=%s attack=%s attacker=%s target=%s point=%s frame=%llu time=%.4f"), *CueTag.ToString(), *Attack.GetName(), *GetNameSafe(Attacker),
			*GetNameSafe(TargetASC.GetAvatarActor()), *Parameters.Location.ToCompactString(), GFrameCounter, TargetASC.GetWorld()->GetTimeSeconds());
		TargetASC.ExecuteGameplayCue(CueTag, Parameters);
	}

	uint32 GetProtectedHPLossCount(const UAbilitySystemComponent& ASC)
	{
#if !UE_BUILD_SHIPPING
		const UBFCombatAttributeSet* Attributes = ASC.GetSet<UBFCombatAttributeSet>();
		return Attributes ? Attributes->GetProtectedHPLossCount() : 0;
#else
		return 0;
#endif
	}

	void ExecuteSlashCue(UAbilitySystemComponent& TargetASC, const UBFAttackDefinition& Attack, AActor* Attacker, const FGameplayEffectContextHandle& Context, const FHitResult* Hit)
	{
		const AActor* Target = TargetASC.GetAvatarActor();
		FGameplayCueParameters Parameters(Context);
		Parameters.Location = Hit ? FVector(Hit->ImpactPoint) : Target ? Target->GetActorLocation() : FVector::ZeroVector;
		Parameters.Normal = Hit ? FVector(Hit->ImpactNormal) : FVector::ZeroVector;
		ExecuteHitCue(BFGameplayTags::GameplayCue_Hit_Slash, TargetASC, Attack, Attacker, Parameters);
	}
}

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
				const float HPBefore = TargetASC.GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
				const uint32 ProtectedBefore = GetProtectedHPLossCount(TargetASC);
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
				const bool bHurt = TargetASC.GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()) < HPBefore || GetProtectedHPLossCount(TargetASC) != ProtectedBefore;
				if (bHurt && !bGuarded && Attack.Contact == EBFAttackContact::Slash)
				{
					ExecuteSlashCue(TargetASC, Attack, Attacker, Context, Hit);
					if (ABFCharacterBase* Slasher = Cast<ABFCharacterBase>(Attacker))
					{
						Slasher->HandleSlashLanded();
					}
				}
				if (bHurt && !bGuarded && Attack.DamageType == EBFDamageType::Fire)
				{
					ExecuteHitCue(BFGameplayTags::GameplayCue_Hit_Fire, TargetASC, Attack, Attacker, FGameplayCueParameters());
				}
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
