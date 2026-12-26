#include "AbilitySystem/BFTagCooldownEffect.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"

UBFTagCooldownEffect::UBFTagCooldownEffect()
{
	FSetByCallerFloat Duration;
	Duration.DataTag = BFGameplayTags::SetByCaller_Duration;
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(Duration);
}

void UBFTagCooldownEffect::Apply(UAbilitySystemComponent& ASC, const FGameplayTag& Tag, float Seconds)
{
	if (!Tag.IsValid())
	{
		return;
	}
	if (Seconds <= 0.f)
	{
		ASC.RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Tag));
		return;
	}
	const FGameplayEffectSpecHandle Spec = ASC.MakeOutgoingSpec(StaticClass(), 1.f, ASC.MakeEffectContext());
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(BFGameplayTags::SetByCaller_Duration, Seconds);
		Spec.Data->DynamicGrantedTags.AddTag(Tag);
		ASC.ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}
}
