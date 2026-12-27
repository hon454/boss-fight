#include "BFTuningApply.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Arena/BFArenaBoundary.h"
#include "Arena/BFArenaBoundarySettings.h"
#include "BFTuningCatalog.h"
#include "BFTuningValues.h"
#include "Character/BFContactShadeComponent.h"
#include "Character/BFContactShadeSettings.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFCombatSettings.h"
#include "Combat/BFShieldDefinition.h"
#include "Combat/BFWeaponDefinition.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "UI/BFBossHealthBarSettings.h"
#include "UI/BFBossHealthBarViewModel.h"
#include "UI/BFHealthBarSettings.h"
#include "UI/BFHealthBarViewModel.h"
#include "UI/BFHUD.h"
#include "UI/BFLockOnReticleSettings.h"
#include "UI/BFLockOnReticleViewModel.h"
#include "UI/BFStaminaBarViewModel.h"

namespace
{
	void ApplyAttribute(UWorld& World, const FBFTuningEntry& Entry)
	{
		FBFTuningValue Value;
		Entry.Read(Value);
		const float New = static_cast<float>(Value.Get());
		for (TActorIterator<ABFCharacterBase> It(&World); It; ++It)
		{
			UAbilitySystemComponent* ASC = It->GetAbilitySystemComponent();
			if (!ASC || !It->StartupEffects.Contains(Entry.Object->GetClass()))
			{
				continue;
			}
			if (Entry.Attribute == *UBFCombatAttributeSet::GetMaxHPAttribute().GetName())
			{
				BFTuningValues::SetMax(*ASC, UBFCombatAttributeSet::GetMaxHPAttribute(), UBFCombatAttributeSet::GetHPAttribute(), New);
			}
			else if (Entry.Attribute == *UBFPlayerAttributeSet::GetMaxStaminaAttribute().GetName())
			{
				BFTuningValues::SetMax(*ASC, UBFPlayerAttributeSet::GetMaxStaminaAttribute(), UBFPlayerAttributeSet::GetStaminaAttribute(), New);
			}
			else
			{
				ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetAttackPowerAttribute(), New);
			}
		}
	}

	void ApplyToHUD(UWorld& World, const UObject& Settings)
	{
		const APlayerController* Controller = World.GetFirstPlayerController();
		const ABFHUD* HUD = Controller ? Cast<ABFHUD>(Controller->GetHUD()) : nullptr;
		if (!HUD)
		{
			return;
		}
		if (Settings.IsA<UBFLockOnReticleSettings>() && HUD->GetLockOnReticle())
		{
			HUD->GetLockOnReticle()->ApplySettings();
		}
		if (HUD->GetPlayerHealthBar())
		{
			HUD->GetPlayerHealthBar()->ApplySettings();
		}
		if (HUD->GetPlayerStaminaBar())
		{
			HUD->GetPlayerStaminaBar()->ApplySettings();
		}
		if (HUD->GetBossHealthBar())
		{
			HUD->GetBossHealthBar()->ApplySettings();
		}
	}
}

namespace BFTuningApply
{
	bool Apply(UWorld& World, const FBFTuningEntry& Entry)
	{
		const UObject* Object = Entry.Object.Get();
		if (!Object)
		{
			return true;
		}
		if (!Entry.Attribute.IsNone())
		{
			ApplyAttribute(World, Entry);
			return true;
		}
		if (Object->IsA<UBFLockOnReticleSettings>() || Object->IsA<UBFHealthBarSettings>() || Object->IsA<UBFBossHealthBarSettings>())
		{
			ApplyToHUD(World, *Object);
			return true;
		}
		if (Object->IsA<UBFArenaBoundarySettings>())
		{
			for (TActorIterator<ABFArenaBoundary> It(&World); It; ++It)
			{
				It->RebuildRings();
			}
			return true;
		}
		if (Object->IsA<UBFContactShadeSettings>())
		{
			for (TActorIterator<ABFCharacterBase> It(&World); It; ++It)
			{
				It->GetContactShade()->ApplySettings();
			}
			return true;
		}
		for (TActorIterator<ABFPlayerCharacter> It(&World); It; ++It)
		{
			if (Object == It->CombatSettings)
			{
				It->ApplyCombatSettings();
			}
			else if (Object == It->ShieldDefinition)
			{
				It->ApplyShieldDefinition();
			}
			else if (Object == It->WeaponDefinition)
			{
				if (It->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Attack))
				{
					return false;
				}
				It->ApplyWeaponDefinition();
			}
		}
		return true;
	}

	FString FindOverride(const FBFTuningEntry& Entry)
	{
		struct FOverride
		{
			const TCHAR* Class;
			const TCHAR* Property;
			const TCHAR* Variable;
			// The variable is out of the way below this value.
			double From;
		};
		static const FOverride Overrides[] = {
			{ TEXT("BFCombatSettings"), TEXT("bWaiveStaminaCost"), TEXT("bf.Cheat.WaiveStaminaCost"), 0.0 },
			{ TEXT("BFWeaponDefinition"), TEXT("Trail.TipExtension"), TEXT("bf.Trail.TipExtension"), 0.0 },
			{ TEXT("BFWeaponDefinition"), TEXT("Trail.Lifetime"), TEXT("bf.Trail.Lifetime"), 0.0 },
			{ TEXT("BFWeaponDefinition"), TEXT("Trail.Color"), TEXT("bf.Trail.Opacity"), 0.0 },
		};
		const UObject* Object = Entry.Object.Get();
		for (const FOverride& Override : Overrides)
		{
			if (!Object || Object->GetClass()->GetName() != Override.Class || Entry.Property != Override.Property)
			{
				continue;
			}
			const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Override.Variable);
			if (Variable && Variable->GetFloat() >= Override.From)
			{
				return FString::Printf(TEXT("콘솔 %s %s이(가) 덮고 있다"), Override.Variable, *Variable->GetString());
			}
		}
		return FString();
	}
}
