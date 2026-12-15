#include "UI/BFBossHealthBarViewModel.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "UI/BFBossHealthBarRules.h"
#include "UI/BFBossHealthBarSettings.h"

void UBFBossHealthBarViewModel::BindBoss(UAbilitySystemComponent* InAbilitySystem, const UBFBossHealthBarSettings* InSettings, const FText& InBossName)
{
	BossSettings = InSettings;
	Bind(InAbilitySystem, UBFCombatAttributeSet::GetHPAttribute(), UBFCombatAttributeSet::GetMaxHPAttribute(), InSettings);
	UE_MVVM_SET_PROPERTY_VALUE(BossName, InBossName);
	if (!InAbilitySystem)
	{
		UE_MVVM_SET_PROPERTY_VALUE(Opacity, 0.f);
		UE_MVVM_SET_PROPERTY_VALUE(bVisible, false);
		UE_MVVM_SET_PROPERTY_VALUE(bDelayedFillVisible, false);
	}
}

void UBFBossHealthBarViewModel::AdvancePresence(float DeltaSeconds, bool bEngaged, bool bDead)
{
	const bool bShow = BFBossHealthBarRules::ShouldShow(bEngaged, bDead, GetFillPercent(), GetDelayedFillPercent());
	const float NewOpacity = BFBossHealthBarRules::AdvanceOpacity(Opacity, bShow, DeltaSeconds, BossSettings ? BossSettings->FadeInSeconds : 0.f);
	UE_MVVM_SET_PROPERTY_VALUE(Opacity, NewOpacity);
	UE_MVVM_SET_PROPERTY_VALUE(bVisible, NewOpacity > 0.f);
	UE_MVVM_SET_PROPERTY_VALUE(bDelayedFillVisible, BFBossHealthBarRules::IsDelayedFillVisible(GetFillPercent(), GetDelayedFillPercent()));
}
