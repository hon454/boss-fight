#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFMeleeAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackRules.h"
#include "Combat/BFWeaponDefinition.h"
#include "Tests/BFTestMontageWindows.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPlayerWeaponDataTest, "BossFight.Attack.PlayerWeaponData",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAttackMontageWindowsTest, "BossFight.Attack.MontageWindows",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFMeleeAttackTestData
{
	using BFTestMontageWindows::FBFTestMontageWindow;
	using BFTestMontageWindows::ReadGrantTagWindows;

	const TCHAR* PlayerBlueprintPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	constexpr int32 MaxComboLength = 16;
	constexpr float WindowTolerance = 0.001f;

	const ABFPlayerCharacter* LoadPlayerDefaults(FAutomationTestBase& Test)
	{
		const UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerBlueprintPath);
		return Test.TestNotNull(TEXT("BP_PlayerCharacter loads"), PlayerClass) ? GetDefault<ABFPlayerCharacter>(PlayerClass) : nullptr;
	}

	TArray<const UBFAttackDefinition*> FollowLightCombo(const UBFAttackDefinition* FirstAttack)
	{
		TArray<const UBFAttackDefinition*> Combo;
		for (const UBFAttackDefinition* Attack = FirstAttack; Attack && !Combo.Contains(Attack) && Combo.Num() < MaxComboLength; Attack = Attack->NextLightAttack)
		{
			Combo.Add(Attack);
		}
		return Combo;
	}
}

bool FBFPlayerWeaponDataTest::RunTest(const FString& Parameters)
{
	using namespace BFMeleeAttackTestData;

	const ABFPlayerCharacter* Player = LoadPlayerDefaults(*this);
	if (!Player)
	{
		return false;
	}

	for (const FBFAbilityGrant& Grant : Player->StartupAbilities)
	{
		TestFalse(FString::Printf(TEXT("Startup ability %s is not an attack"), *GetNameSafe(Grant.Ability.Get())), Grant.Ability && Grant.Ability->IsChildOf<UBFMeleeAttackAbility>());
	}

	const UBFWeaponDefinition* Weapon = Player->WeaponDefinition;
	if (!TestNotNull(TEXT("BP_PlayerCharacter has a weapon definition"), Weapon))
	{
		return false;
	}

	const FBFAbilityGrant* LightGrant = Weapon->Abilities.FindByPredicate([](const FBFAbilityGrant& Grant) { return Grant.InputTag.MatchesTagExact(BFGameplayTags::InputTag_Attack_Light); });
	if (TestNotNull(TEXT("The weapon grants an ability on InputTag.Attack.Light"), LightGrant) && TestNotNull(TEXT("The light attack ability class is set"), LightGrant->Ability.Get()))
	{
		const UBFMeleeAttackAbility* Ability = Cast<UBFMeleeAttackAbility>(LightGrant->Ability->GetDefaultObject());
		if (TestNotNull(TEXT("The light attack ability is a melee attack"), Ability))
		{
			TestTrue(TEXT("The light attack carries Ability.Player.Attack.Light"), Ability->GetAssetTags().HasTagExact(BFGameplayTags::Ability_Player_Attack_Light));
			TestEqual(TEXT("The light attack reads the light combo slot"), Ability->AttackInput, EBFAttackInput::Light);
			TestTrue(TEXT("The light attack is held during an attack"), Ability->InputBufferBlockingTags.HasTagExact(BFGameplayTags::State_Attack));
			TestTrue(TEXT("The light attack is held during a dodge"), Ability->InputBufferBlockingTags.HasTagExact(BFGameplayTags::State_Dodge));
			TestTrue(TEXT("The light attack opens on the attack cancel window"), Ability->InputCancelWindowTag.MatchesTagExact(BFGameplayTags::State_CancelWindow_Attack));
		}
	}

	const TArray<const UBFAttackDefinition*> Combo = FollowLightCombo(Weapon->FindFirstAttack(BFGameplayTags::InputTag_Attack_Light));
	if (TestTrue(TEXT("The light combo has attacks"), Combo.Num() > 0))
	{
		TestNull(TEXT("The last light attack has no next light attack, so the combo goes back to the first"), Combo.Last()->NextLightAttack.Get());
		TestEqual(TEXT("After the last light attack the rules pick the first"), BFAttackRules::SelectNextAttack(Combo.Last(), EBFAttackInput::Light, Combo[0]), Combo[0]);
	}
	for (const UBFAttackDefinition* Attack : Combo)
	{
		const UAnimMontage* Montage = Attack->Montage;
		if (!TestNotNull(FString::Printf(TEXT("%s has a montage"), *Attack->GetName()), Montage))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s plays forward"), *Attack->GetName()), Attack->PlayRate > 0.f);
		TestTrue(FString::Printf(TEXT("%s starts inside its montage"), *Attack->GetName()), Attack->MontageStartSeconds >= 0.f && Attack->MontageStartSeconds < Montage->GetPlayLength());
		TestTrue(FString::Printf(TEXT("%s costs Stamina"), *Attack->GetName()), Attack->StaminaCost > 0.f);
		TestTrue(FString::Printf(TEXT("%s deals damage"), *Attack->GetName()), Attack->AttackMultiplier > 0.f);
	}

	TestTrue(TEXT("The sweep has a length"), !Weapon->SweepShape.Start.Equals(Weapon->SweepShape.End));
	TestTrue(TEXT("The sweep has a radius"), Weapon->SweepShape.Radius > 0.f);
	return true;
}

bool FBFAttackMontageWindowsTest::RunTest(const FString& Parameters)
{
	using namespace BFMeleeAttackTestData;

	const ABFPlayerCharacter* Player = LoadPlayerDefaults(*this);
	const UBFWeaponDefinition* Weapon = Player ? Player->WeaponDefinition.Get() : nullptr;
	if (!TestNotNull(TEXT("BP_PlayerCharacter has a weapon definition"), Weapon))
	{
		return false;
	}

	TArray<const UBFAttackDefinition*> Attacks;
	for (const TPair<FGameplayTag, TObjectPtr<const UBFAttackDefinition>>& First : Weapon->FirstAttacks)
	{
		for (const UBFAttackDefinition* Attack : FollowLightCombo(First.Value))
		{
			Attacks.AddUnique(Attack);
		}
	}
	TestTrue(TEXT("The weapon has attacks"), Attacks.Num() > 0);

	const FGameplayTag Hit = BFGameplayTags::State_HitWindow;
	const FGameplayTag Turn = BFGameplayTags::State_TurnWindow;
	const FGameplayTag CancelAttack = BFGameplayTags::State_CancelWindow_Attack;
	const FGameplayTag CancelDodge = BFGameplayTags::State_CancelWindow_Dodge;
	const FGameplayTag CancelMove = BFGameplayTags::State_CancelWindow_Move;
	const FGameplayTag DodgeInput = BFGameplayTags::State_InputWindow_Dodge;

	for (const UBFAttackDefinition* Attack : Attacks)
	{
		const UAnimMontage* Montage = Attack->Montage;
		if (!TestNotNull(FString::Printf(TEXT("%s has a montage"), *Attack->GetName()), Montage))
		{
			continue;
		}
		const FString Name = Montage->GetName();
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(*Montage);
		bool bAllPresent = true;
		const FGameplayTag WindowTags[] = { Hit, Turn, CancelAttack, CancelDodge, CancelMove, DodgeInput };
		for (const FGameplayTag& Tag : WindowTags)
		{
			const TArray<FBFTestMontageWindow>* Found = Windows.Find(Tag);
			bAllPresent &= TestEqual(FString::Printf(TEXT("%s has one %s window"), *Name, *Tag.ToString()), Found ? Found->Num() : 0, 1);
		}
		if (!bAllPresent)
		{
			continue;
		}

		const FBFTestMontageWindow& HitWindow = Windows[Hit][0];
		const FBFTestMontageWindow& TurnWindow = Windows[Turn][0];
		const FBFTestMontageWindow& AttackWindow = Windows[CancelAttack][0];
		const FBFTestMontageWindow& DodgeWindow = Windows[CancelDodge][0];
		const FBFTestMontageWindow& MoveWindow = Windows[CancelMove][0];
		const FBFTestMontageWindow& DodgeInputWindow = Windows[DodgeInput][0];
		const float Length = Montage->GetPlayLength();

		TestTrue(FString::Printf(TEXT("%s: the Hit Window has a length"), *Name), HitWindow.End > HitWindow.Start);
		TestTrue(FString::Printf(TEXT("%s: the Turn Window has a length"), *Name), TurnWindow.End > TurnWindow.Start);
		TestTrue(FString::Printf(TEXT("%s: the Turn Window ends before the Hit Window starts"), *Name), TurnWindow.End <= HitWindow.Start + WindowTolerance);
		TestTrue(FString::Printf(TEXT("%s: the attack Cancel Window opens after the Hit Window ends"), *Name), AttackWindow.Start >= HitWindow.End - WindowTolerance);
		TestTrue(FString::Printf(TEXT("%s: the dodge Cancel Window opens after the Hit Window ends"), *Name), DodgeWindow.Start >= HitWindow.End - WindowTolerance);
		TestTrue(FString::Printf(TEXT("%s: the move Cancel Window opens after the dodge Cancel Window"), *Name), MoveWindow.Start > DodgeWindow.Start + WindowTolerance);
		for (const FBFTestMontageWindow* CancelWindow : { &AttackWindow, &DodgeWindow, &MoveWindow })
		{
			TestEqual(FString::Printf(TEXT("%s: a Cancel Window lasts to the montage end"), *Name), CancelWindow->End, Length, WindowTolerance);
		}
		TestTrue(FString::Printf(TEXT("%s: the Hit Window starts after the attack's start position"), *Name), HitWindow.Start > Attack->MontageStartSeconds);
		TestTrue(FString::Printf(TEXT("%s: the dodge input window has a length"), *Name), DodgeInputWindow.End > DodgeInputWindow.Start);
		TestTrue(FString::Printf(TEXT("%s: the dodge input window opens before the Hit Window starts"), *Name), DodgeInputWindow.Start < HitWindow.Start);
		TestTrue(FString::Printf(TEXT("%s: the dodge input window closes by the time the dodge Cancel Window opens"), *Name), DodgeInputWindow.End <= DodgeWindow.Start + WindowTolerance);

		const FGameplayTagContainer AtStart = UBFAnimNotifyState_GrantTag::GetTagsOpenAt(*Montage, Attack->MontageStartSeconds);
		TestTrue(FString::Printf(TEXT("%s: the dodge input window is open at the start position %.3f"), *Name, Attack->MontageStartSeconds), AtStart.HasTagExact(DodgeInput));
		TestFalse(FString::Printf(TEXT("%s: the hit window is not open at the start position"), *Name), AtStart.HasTagExact(Hit));
		TestFalse(FString::Printf(TEXT("%s: no cancel window is open at the start position"), *Name), AtStart.HasTag(BFGameplayTags::State_CancelWindow));
		const FGameplayTagContainer InHit = UBFAnimNotifyState_GrantTag::GetTagsOpenAt(*Montage, (HitWindow.Start + HitWindow.End) / 2.f);
		TestTrue(FString::Printf(TEXT("%s: the hit window is open inside its range"), *Name), InHit.HasTagExact(Hit));
	}
	return true;
}


#endif
