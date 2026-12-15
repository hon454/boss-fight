#pragma once

#include "UI/BFGaugeViewModel.h"
#include "BFBossHealthBarViewModel.generated.h"

class UBFBossHealthBarSettings;

UCLASS(BlueprintType)
class BOSSFIGHT_API UBFBossHealthBarViewModel : public UBFGaugeViewModel
{
	GENERATED_BODY()

public:
	void BindBoss(UAbilitySystemComponent* InAbilitySystem, const UBFBossHealthBarSettings* InSettings, const FText& InBossName);
	// Call after Tick: the presence reads the fills of this frame.
	void AdvancePresence(float DeltaSeconds, bool bEngaged, bool bDead);

	const FText& GetBossName() const { return BossName; }
	float GetOpacity() const { return Opacity; }
	bool IsVisible() const { return bVisible; }
	bool IsDelayedFillVisible() const { return bDelayedFillVisible; }

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Boss Health Bar", meta = (AllowPrivateAccess = true))
	FText BossName;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Boss Health Bar", meta = (AllowPrivateAccess = true))
	float Opacity = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Boss Health Bar", meta = (AllowPrivateAccess = true))
	bool bVisible = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Boss Health Bar", meta = (AllowPrivateAccess = true))
	bool bDelayedFillVisible = false;

	UPROPERTY()
	TObjectPtr<const UBFBossHealthBarSettings> BossSettings;
};
