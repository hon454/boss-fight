#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFGameplayCueNotify_Slash.h"
#include "Combat/BFSlashEffectRules.h"
#include "Combat/BFSlashEffectSettings.h"
#include "Engine/HitResult.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSlashEffectRulesTest, "BossFight.SlashEffect.FollowsTheCut",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSlashEffectAssetsTest, "BossFight.SlashEffect.AssetsTakeTheValues",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFSlashEffectRulesTest::RunTest(const FString& Parameters)
{
	FHitResult Hit;
	Hit.TraceStart = FVector(100.0, 50.0, 80.0);
	Hit.TraceEnd = FVector(100.0, 20.0, 80.0);
	TestEqual(TEXT("The cut is the way the blade moved"), BFSlashEffectRules::GetCutDirection(&Hit, FVector::ForwardVector), -FVector::RightVector);
	Hit.TraceEnd = Hit.TraceStart;
	TestEqual(TEXT("A blade that did not move gives the fallback"), BFSlashEffectRules::GetCutDirection(&Hit, FVector::RightVector), FVector::RightVector);
	TestEqual(TEXT("No hit result gives the fallback"), BFSlashEffectRules::GetCutDirection(nullptr, FVector::RightVector), FVector::RightVector);

	FBFSlashPlacement Placement;
	Placement.TowardAttacker = 20.f;
	const FVector HitPoint(500.0, 0.0, 100.0);
	const FVector Attacker(0.0, 0.0, 100.0);
	const FVector Body(700.0, 0.0, 300.0);
	const FTransform Out = BFSlashEffectRules::PlaceEffect(HitPoint, FVector::RightVector, Attacker, Body, Placement);
	TestEqual(TEXT("The effect stands out of the body, towards the attacker"), Out.GetLocation(), FVector(480.0, 0.0, 100.0));
	TestEqual(TEXT("The effect's X is the cut"), Out.GetUnitAxis(EAxis::X), FVector::RightVector);

	Placement.TowardAttacker = 0.f;
	Placement.TowardBodyCenter = 0.5f;
	Placement.VerticalScale = 0.f;
	const FTransform Flat = BFSlashEffectRules::PlaceEffect(HitPoint, FVector(0.0, 1.0, -1.0).GetSafeNormal(), Attacker, Body, Placement);
	TestEqual(TEXT("The effect goes into the body"), Flat.GetLocation(), FVector(600.0, 0.0, 200.0));
	TestEqual(TEXT("A cut that goes down is laid flat"), Flat.GetUnitAxis(EAxis::X), FVector::RightVector);
	const FTransform Down = BFSlashEffectRules::PlaceEffect(HitPoint, FVector::DownVector, FVector(500.0, 300.0, 200.0), Body, Placement);
	TestEqual(TEXT("A cut straight down goes level, away from the attacker"), Down.GetUnitAxis(EAxis::X), -FVector::RightVector);
	return true;
}

bool FBFSlashEffectAssetsTest::RunTest(const FString& Parameters)
{
	const UClass* CueClass = LoadClass<UBFGameplayCueNotify_Slash>(nullptr, TEXT("/Game/_BossFight/Shared/GC_Hit_Slash.GC_Hit_Slash_C"));
	const UBFSlashEffectSettings* Settings = CueClass ? GetDefault<UBFGameplayCueNotify_Slash>(CueClass)->Settings.Get() : nullptr;
	if (!TestNotNull(TEXT("The cue has its settings"), Settings))
	{
		return false;
	}
	TestTrue(TEXT("The dragon bleeds by the values of the boss"), &Settings->SelectEffects(GetDefault<ABFBossCharacter>()) == &Settings->BossEffects);
	TestTrue(TEXT("The knight bleeds by those of the player"), &Settings->SelectEffects(GetDefault<ABFPlayerCharacter>()) == &Settings->PlayerEffects);

	// A component ignores a value whose name the system does not have, so a system put in later would show at its own size and colour.
	const auto TestTakes = [this](const UNiagaraSystem* System, const FNiagaraVariable& Variable)
	{
		if (System)
		{
			TArray<FNiagaraVariable> Exposed;
			System->GetExposedParameters().GetUserParameters(Exposed);
			TestTrue(FString::Printf(TEXT("%s takes %s"), *System->GetName(), *Variable.GetName().ToString()), Exposed.Contains(Variable));
		}
	};
	for (const FBFSlashEffects* Effects : { &Settings->BossEffects, &Settings->PlayerEffects })
	{
		TestTakes(Effects->BloodSystem, FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("Seed")));
		TestTakes(Effects->BloodSystem, FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("Scale")));
		TestTakes(Effects->HitSystem, FNiagaraVariable(FNiagaraTypeDefinition::GetColorDef(), TEXT("Color")));
		TestTakes(Effects->HitSystem, FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("Size")));
		TestTakes(Effects->HitSystem, FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("Lifetime")));
	}
	return true;
}

#endif
