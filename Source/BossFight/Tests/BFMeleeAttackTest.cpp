#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Abilities/GameplayAbility.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFMeleeAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackRules.h"
#include "Combat/BFWeaponDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/BFTestMontageWindows.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAttackFacingYawTest, "BossFight.Attack.Rules.FacingYaw",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAttackTurnTest, "BossFight.Attack.Rules.TurnTowardFacing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFWeaponGrantTest, "BossFight.Attack.WeaponGrantsAbilities",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPlayerWeaponDataTest, "BossFight.Attack.PlayerWeaponData",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAttackMontageWindowsTest, "BossFight.Attack.MontageWindows",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAttackWindowsOpenAtStartTest, "BossFight.Attack.MontageWindowsOpenAtStart",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLightComboSpacingTest, "BossFight.Attack.LightComboSpacing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFMeleeAttackTestData
{
	using BFTestMontageWindows::FBFTestMontageWindow;
	using BFTestMontageWindows::ReadGrantTagWindows;

	const TCHAR* PlayerBlueprintPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	constexpr int32 MaxComboLength = 16;
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr int32 MaxAttackFrames = 180;
	constexpr float WindowTolerance = 0.001f;

	const ABFPlayerCharacter* LoadPlayerDefaults(FAutomationTestBase& Test)
	{
		const UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerBlueprintPath);
		return Test.TestNotNull(TEXT("BP_PlayerCharacter loads"), PlayerClass) ? GetDefault<ABFPlayerCharacter>(PlayerClass) : nullptr;
	}

	void TestLightAttackCancelClosesWindow(FAutomationTestBase& Test, const FGameplayTag& Tag)
	{
		FBFTestWorld World;
		UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerBlueprintPath);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ABFPlayerCharacter* Player = PlayerClass ? World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params) : nullptr;
		if (!Test.TestNotNull(TEXT("BP_PlayerCharacter spawns"), Player))
		{
			return;
		}
		Player->GetCharacterMovement()->GravityScale = 0.f;
		Player->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		UBFAbilitySystemComponent* ASC = Player->GetBFAbilitySystemComponent();
		const auto Tick = [&World]()
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
		};
		Tick();
		ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
		ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Attack_Light);
		for (int32 Frame = 0; Frame < MaxAttackFrames && !ASC->HasMatchingGameplayTag(Tag); ++Frame)
		{
			Tick();
		}
		const FGameplayAbilitySpec* AttackSpec = ASC->GetActivatableAbilities().FindByPredicate([](const FGameplayAbilitySpec& Spec) { return Spec.Ability && Spec.Ability->IsA<UBFMeleeAttackAbility>(); });
		if (!Test.TestTrue(FString::Printf(TEXT("The light attack opens %s"), *Tag.ToString()), AttackSpec && AttackSpec->IsActive() && ASC->HasMatchingGameplayTag(Tag)))
		{
			return;
		}
		ASC->CancelAbilityHandle(AttackSpec->Handle);
		Test.TestEqual(FString::Printf(TEXT("The light attack closes %s when it is cancelled"), *Tag.ToString()), ASC->GetTagCount(Tag), 0);
		Test.TestEqual(FString::Printf(TEXT("The light attack cancelled in %s leaves no window"), *Tag.ToString()), ASC->GetOpenMontageWindowsForTest().Num(), 0);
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

	bool HasAttackAbility(const UBFAbilitySystemComponent& ASC)
	{
		for (const FGameplayAbilitySpec& Spec : ASC.GetActivatableAbilities())
		{
			if (Spec.Ability && Spec.Ability->IsA<UBFMeleeAttackAbility>())
			{
				return true;
			}
		}
		return false;
	}
}

bool FBFAttackFacingYawTest::RunTest(const FString& Parameters)
{
	using BFAttackRules::SelectAttackFacingYaw;

	const TOptional<float> NoYaw;
	TestEqual(TEXT("Without Lock-On the attack faces the move input"), SelectAttackFacingYaw(NoYaw, TOptional<float>(90.f)).Get(0.f), 90.f);
	TestEqual(TEXT("With Lock-On the attack faces the target even with move input"), SelectAttackFacingYaw(TOptional<float>(-30.f), TOptional<float>(90.f)).Get(0.f), -30.f);
	TestEqual(TEXT("With Lock-On and no move input the attack faces the target"), SelectAttackFacingYaw(TOptional<float>(-30.f), NoYaw).Get(0.f), -30.f);
	TestFalse(TEXT("Without Lock-On and move input the body keeps its facing"), SelectAttackFacingYaw(NoYaw, NoYaw).IsSet());
	return true;
}

bool FBFAttackTurnTest::RunTest(const FString& Parameters)
{
	using BFAttackRules::TurnTowardAttackFacing;

	TestEqual(TEXT("A turn moves at most the rate times the frame time"), TurnTowardAttackFacing(0.f, 90.f, 720.f, 0.05f), 36.f, 0.01f);
	TestEqual(TEXT("A turn stops on the facing"), TurnTowardAttackFacing(80.f, 90.f, 720.f, 0.05f), 90.f, 0.01f);
	TestEqual(TEXT("A turn takes the short way across 180"), TurnTowardAttackFacing(170.f, -170.f, 720.f, 0.01f), 177.2f, 0.01f);
	TestEqual(TEXT("A turn to the left goes left"), TurnTowardAttackFacing(0.f, -90.f, 720.f, 0.05f), -36.f, 0.01f);
	return true;
}

bool FBFWeaponGrantTest::RunTest(const FString& Parameters)
{
	using namespace BFMeleeAttackTestData;

	FBFTestWorld World;
	ABFPlayerCharacter* Player = World.SpawnWithBlueprintMesh<ABFPlayerCharacter>();
	if (!TestNotNull(TEXT("Player spawned"), Player))
	{
		return false;
	}
	UBFAbilitySystemComponent* ASC = Player->GetBFAbilitySystemComponent();
	TestFalse(TEXT("Without a weapon definition the player has no attack ability"), HasAttackAbility(*ASC));

	UBFWeaponDefinition* Weapon = NewObject<UBFWeaponDefinition>();
	FBFAbilityGrant Grant;
	Grant.Ability = UBFMeleeAttackAbility::StaticClass();
	Grant.InputTag = BFGameplayTags::InputTag_Attack_Light;
	Weapon->Abilities.Add(Grant);

	Player->WeaponDefinition = Weapon;
	Player->GrantWeaponAbilities();
	const FGameplayAbilitySpec* AttackSpec = nullptr;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.Ability->IsA<UBFMeleeAttackAbility>())
		{
			AttackSpec = &Spec;
		}
	}
	if (TestNotNull(TEXT("The weapon definition grants its attack ability"), AttackSpec))
	{
		TestTrue(TEXT("The granted ability is bound to the weapon's input tag"), AttackSpec->GetDynamicSpecSourceTags().HasTagExact(BFGameplayTags::InputTag_Attack_Light));
		TestEqual(TEXT("The granted ability's source object is the weapon definition"), AttackSpec->SourceObject.Get(), static_cast<UObject*>(Weapon));
	}

	Player->GrantWeaponAbilities();
	int32 AttackSpecs = 0;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		AttackSpecs += Spec.Ability && Spec.Ability->IsA<UBFMeleeAttackAbility>() ? 1 : 0;
	}
	TestEqual(TEXT("Granting again replaces the weapon abilities"), AttackSpecs, 1);

	Player->WeaponDefinition = nullptr;
	Player->GrantWeaponAbilities();
	TestFalse(TEXT("Clearing the weapon definition removes its attack ability"), HasAttackAbility(*ASC));
	return true;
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
			const FGameplayTag WindowTags[] = { BFGameplayTags::State_HitWindow, BFGameplayTags::State_TurnWindow, BFGameplayTags::State_CancelWindow_Attack, BFGameplayTags::State_CancelWindow_Dodge, BFGameplayTags::State_CancelWindow_Move, BFGameplayTags::State_InputWindow_Dodge };
			for (const FGameplayTag& Tag : WindowTags)
			{
				TestLightAttackCancelClosesWindow(*this, Tag);
			}
		}
	}

	const TArray<const UBFAttackDefinition*> Combo = FollowLightCombo(Weapon->FindFirstAttack(BFGameplayTags::InputTag_Attack_Light));
	TestEqual(TEXT("The light combo has three attacks"), Combo.Num(), 3);
	if (Combo.Num() > 0)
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
	}
	return true;
}


bool FBFAttackWindowsOpenAtStartTest::RunTest(const FString& Parameters)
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

	for (const UBFAttackDefinition* Attack : Attacks)
	{
		const UAnimMontage* Montage = Attack->Montage;
		if (!TestNotNull(FString::Printf(TEXT("%s has a montage"), *Attack->GetName()), Montage))
		{
			continue;
		}
		const FString Name = Montage->GetName();
		const FGameplayTagContainer AtStart = UBFAnimNotifyState_GrantTag::GetTagsOpenAt(*Montage, Attack->MontageStartSeconds);
		TestTrue(FString::Printf(TEXT("%s: the dodge input window is open at the start position %.3f"), *Name, Attack->MontageStartSeconds), AtStart.HasTagExact(BFGameplayTags::State_InputWindow_Dodge));
		TestFalse(FString::Printf(TEXT("%s: the hit window is not open at the start position"), *Name), AtStart.HasTagExact(BFGameplayTags::State_HitWindow));
		TestFalse(FString::Printf(TEXT("%s: no cancel window is open at the start position"), *Name),
			AtStart.HasTagExact(BFGameplayTags::State_CancelWindow_Attack) || AtStart.HasTagExact(BFGameplayTags::State_CancelWindow_Dodge) || AtStart.HasTagExact(BFGameplayTags::State_CancelWindow_Move));

		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(*Montage);
		const TArray<FBFTestMontageWindow>* HitWindows = Windows.Find(BFGameplayTags::State_HitWindow);
		if (HitWindows && HitWindows->Num() > 0)
		{
			const FBFTestMontageWindow& HitWindow = (*HitWindows)[0];
			const FGameplayTagContainer InHit = UBFAnimNotifyState_GrantTag::GetTagsOpenAt(*Montage, (HitWindow.Start + HitWindow.End) / 2.f);
			TestTrue(FString::Printf(TEXT("%s: the hit window is open inside its range"), *Name), InHit.HasTagExact(BFGameplayTags::State_HitWindow));
		}
	}
	return true;
}

bool FBFLightComboSpacingTest::RunTest(const FString& Parameters)
{
	using namespace BFMeleeAttackTestData;

	const float AttackCancelAfterHitSeconds[] = { 0.083f, 0.083f, 0.200f };
	const float ExpectedHitSpacingSeconds[] = { 0.533f, 0.567f };

	const ABFPlayerCharacter* Player = LoadPlayerDefaults(*this);
	const UBFWeaponDefinition* Weapon = Player ? Player->WeaponDefinition.Get() : nullptr;
	const UBFAttackDefinition* First = Weapon ? Weapon->FindFirstAttack(BFGameplayTags::InputTag_Attack_Light) : nullptr;
	if (!TestNotNull(TEXT("The weapon has a first Light Attack"), First))
	{
		return false;
	}
	const TArray<const UBFAttackDefinition*> Combo = FollowLightCombo(First);
	if (!TestEqual(TEXT("The Light Attack combo has three attacks"), Combo.Num(), int32(UE_ARRAY_COUNT(ExpectedHitSpacingSeconds)) + 1))
	{
		return false;
	}

	struct FAttackTimes
	{
		float Start = 0.f;
		float HitStart = 0.f;
		float AttackCancel = 0.f;
		float Rate = 1.f;
	};
	TArray<FAttackTimes> Times;
	for (const UBFAttackDefinition* Attack : Combo)
	{
		const UAnimMontage* Montage = Attack->Montage;
		if (!TestNotNull(FString::Printf(TEXT("%s has a montage"), *Attack->GetName()), Montage))
		{
			return false;
		}
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(*Montage);
		const TArray<FBFTestMontageWindow>* Hit = Windows.Find(BFGameplayTags::State_HitWindow);
		const TArray<FBFTestMontageWindow>* Cancel = Windows.Find(BFGameplayTags::State_CancelWindow_Attack);
		if (!TestTrue(FString::Printf(TEXT("%s has a hit window and an attack cancel window"), *Montage->GetName()), Hit && Hit->Num() == 1 && Cancel && Cancel->Num() == 1))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("%s: the attack cancel window opens at its tuned time after the hit window ends"), *Montage->GetName()),
			(*Cancel)[0].Start, (*Hit)[0].End + AttackCancelAfterHitSeconds[Times.Num()], WindowTolerance * 2.f);
		Times.Add({ Attack->MontageStartSeconds, (*Hit)[0].Start, (*Cancel)[0].Start, Attack->PlayRate > 0.f ? Attack->PlayRate : 1.f });
	}

	for (int32 Index = 0; Index + 1 < Times.Num(); ++Index)
	{
		const FAttackTimes& Current = Times[Index];
		const FAttackTimes& Next = Times[Index + 1];
		const float Spacing = (Current.AttackCancel - Current.HitStart) / Current.Rate + (Next.HitStart - Next.Start) / Next.Rate;
		TestEqual(FString::Printf(TEXT("Hit window %d to %d of a buffered combo"), Index + 1, Index + 2), Spacing, ExpectedHitSpacingSeconds[Index], WindowTolerance * 2.f);
	}
	return true;
}

#endif
