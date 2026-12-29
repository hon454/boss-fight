#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Boss/BFBossCameraFadeSettings.h"
#include "Boss/BFBossWoundComponent.h"
#include "Boss/BFBossWoundRules.h"
#include "Boss/BFBossWoundSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageApplication.h"
#include "Combat/BFFadeRules.h"
#include "Combat/BFWeaponDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameplayEffect.h"
#include "Materials/Material.h"
#include "Tests/BFTestPrimitiveData.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFadeRulesTest, "BossFight.Combat.FadeRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossWoundStagesTest, "BossFight.Dragon.Wounds.Stages",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossWoundMaterialsTest, "BossFight.Dragon.Wounds.Materials",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSwordBloodTest, "BossFight.Player.SwordBlood",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFWoundsTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const DamageEffectClassPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");
	const TCHAR* const SlashPath = TEXT("/Game/_BossFight/Player/Data/DA_Player_AttackLight_1.DA_Player_AttackLight_1");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float Tolerance = 0.02f;
	// Where WOUND_MASK_CODE of build_dragon_skin.py ends a stage.
	constexpr float MaterialStages[] = { 0.5f, 1.f };

	void TickFor(const FBFTestWorld& World, float Seconds)
	{
		const int32 Frames = FMath::RoundToInt(Seconds / TickSeconds);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
		}
	}

	template <typename ActorType>
	ActorType* Spawn(FAutomationTestBase& Test, const FBFTestWorld& World, const TCHAR* ClassPath, const FVector& Location)
	{
		UClass* Class = LoadClass<ActorType>(nullptr, ClassPath);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ActorType* Actor = Class ? World.Get()->SpawnActor<ActorType>(Class, FTransform(Location), Params) : nullptr;
		Test.TestNotNull(FString::Printf(TEXT("%s spawns"), ClassPath), Actor);
		return Actor;
	}

	const UBFBossWoundSettings* GetSettings(FAutomationTestBase& Test, const ABFBossCharacter& Dragon)
	{
		const UBFBossWoundSettings* Settings = Dragon.FindComponentByClass<UBFBossWoundComponent>()->Settings;
		Test.TestNotNull(TEXT("The dragon has its wound settings"), Settings);
		return Settings;
	}
}

bool FBFFadeRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFFadeRules;

	FBFFade Fade = Redirect({}, 1.f, 2.f);
	TestEqual(TEXT("It starts where it was"), Evaluate(Fade, 2.f), 0.f);
	Fade.Elapsed = 0.5f;
	TestEqual(TEXT("A quarter of the time, a quarter of the way"), Evaluate(Fade, 2.f), 0.25f, 0.001f);
	TestEqual(TEXT("The same goal does not start it again"), Redirect(Fade, 1.f, 2.f).Elapsed, 0.5f);
	const FBFFade Back = Redirect(Fade, 0.f, 2.f);
	TestEqual(TEXT("A new goal starts from where it is"), Evaluate(Back, 2.f), 0.25f, 0.001f);
	TestFalse(TEXT("On its way it is not done"), IsDone(Fade, 2.f));
	Fade.Elapsed = 5.f;
	TestTrue(TEXT("Past its time it is done"), IsDone(Fade, 2.f));
	TestEqual(TEXT("Past its time it stays at its goal"), Evaluate(Fade, 2.f), 1.f);
	TestEqual(TEXT("Without a time it is there at once"), Evaluate({ 0.f, 1.f, 0.f }, 0.f), 1.f);
	return true;
}

bool FBFBossWoundStagesTest::RunTest(const FString& Parameters)
{
	using namespace BFWoundsTestData;

	FBFTestWorld World;
	const ABFBossCharacter* Dragon = Spawn<ABFBossCharacter>(*this, World, DragonClassPath, FVector::ZeroVector);
	const UBFBossWoundSettings* Settings = Dragon ? GetSettings(*this, *Dragon) : nullptr;
	if (!Settings)
	{
		return false;
	}
	UAbilitySystemComponent& ASC = *Dragon->GetAbilitySystemComponent();
	const float MaxHP = ASC.GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute());
	const auto Shown = [Dragon, Settings]() { return BFTestPrimitiveData::Read(*Dragon->GetMesh(), Settings->WoundParameter); };
	const auto SetHP = [&](float HP)
	{
		ASC.SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), HP);
	};

	TArray<FBFBossWoundStage> Stages = Settings->Stages;
	Stages.Sort([](const FBFBossWoundStage& A, const FBFBossWoundStage& B) { return A.HPFraction > B.HPFraction; });
	TestTrue(TEXT("There are stages"), Stages.Num() > 1);
	TestEqual(TEXT("A whole dragon has no wounds"), Shown(), 0.f);
	float Before = 0.f;
	for (const FBFBossWoundStage& Stage : Stages)
	{
		const FString What = FString::Printf(TEXT("At %.0f%% of the HP"), Stage.HPFraction * 100.f);
		TestTrue(What + TEXT(" the wounds get worse"), Stage.Wounds > Before);
		TestTrue(What + TEXT(" the wounds are a stage that the material can finish"), MakeArrayView(MaterialStages).Contains(Stage.Wounds));
		TestEqual(What + TEXT(" exactly, the stage is not there yet"), BFBossWoundRules::FindWounds(Settings->Stages, MaxHP * Stage.HPFraction, MaxHP), Before);
		SetHP(MaxHP * Stage.HPFraction - 1.f);
		TickFor(World, Settings->RevealSeconds * 0.5f);
		TestEqual(What + TEXT(" less 1, half the time shows half of the change"), Shown(), (Before + Stage.Wounds) * 0.5f, 0.06f);
		TickFor(World, Settings->RevealSeconds);
		TestEqual(What + TEXT(" less 1, the stage shows"), Shown(), Stage.Wounds);
		Before = Stage.Wounds;
	}
	SetHP(MaxHP);
	TickFor(World, Settings->RevealSeconds * 1.5f);
	TestEqual(TEXT("Filled HP takes the wounds back"), Shown(), 0.f);
	SetHP(1.f);
	TickFor(World, Settings->RevealSeconds * 1.5f);
	TestEqual(TEXT("A blow through every stage shows the last"), Shown(), Before);
	TestEqual(TEXT("Without a max HP there are no wounds"), BFBossWoundRules::FindWounds(Settings->Stages, 0.f, 0.f), 0.f);
	return true;
}

// A name that the material does not have, or a slot that two parameters share, shows nothing or the wrong thing without an error. A material
// without its usage draws as the default material in a packaged game alone.
bool FBFBossWoundMaterialsTest::RunTest(const FString& Parameters)
{
	using namespace BFWoundsTestData;

	FBFTestWorld World;
	const ABFBossCharacter* Dragon = Spawn<ABFBossCharacter>(*this, World, DragonClassPath, FVector::ZeroVector);
	const ABFPlayerCharacter* Player = Spawn<ABFPlayerCharacter>(*this, World, BFTestWorldData::PlayerBlueprintClassPath, FVector(2000.f, 0.f, 0.f));
	const UBFBossWoundSettings* Settings = Dragon ? GetSettings(*this, *Dragon) : nullptr;
	const UBFBossCameraFadeSettings* CameraFade = LoadObject<UBFBossCameraFadeSettings>(nullptr, TEXT("/Game/_BossFight/Dragon/Materials/DA_Dragon_CameraFade.DA_Dragon_CameraFade"));
	if (!Settings || !Player || !TestNotNull(TEXT("The camera fade settings load"), CameraFade))
	{
		return false;
	}
	const UMaterialInterface* Body = Dragon->GetMesh()->GetMaterial(0);
	TSet<int32> Slots;
	for (const FName Parameter : { Settings->WoundParameter, Settings->EyesOutParameter, CameraFade->HiddenParameter,
		CameraFade->TorsoHiddenParameter, CameraFade->InsideTorsoParameter })
	{
		const int32 Slot = BFTestPrimitiveData::FindIndex(Body, Parameter);
		TestTrue(FString::Printf(TEXT("The body reads %s from the primitive (slot %d)"), *Parameter.ToString(), Slot), Slot != INDEX_NONE);
		TestFalse(FString::Printf(TEXT("%s has its slot to itself"), *Parameter.ToString()), Slots.Contains(Slot));
		Slots.Add(Slot);
	}
	const UMaterialInterface* Sword = Player->GetWeaponMesh()->GetMaterial(0);
	TestTrue(TEXT("The sword reads its blood from the primitive"), BFTestPrimitiveData::FindIndex(Sword, Player->WeaponDefinition->Blood.AmountParameter) != INDEX_NONE);
	for (const UMaterialInterface* Material : { Body, Sword })
	{
		TestTrue(FString::Printf(TEXT("%s is cooked for skeletal meshes"), *GetNameSafe(Material)), Material && Material->GetMaterial()->GetUsageByFlag(MATUSAGE_SkeletalMesh));
	}
	return true;
}

bool FBFSwordBloodTest::RunTest(const FString& Parameters)
{
	using namespace BFWoundsTestData;

	FBFTestWorld World;
	ABFBossCharacter* Dragon = Spawn<ABFBossCharacter>(*this, World, DragonClassPath, FVector(2000.f, 0.f, 0.f));
	ABFPlayerCharacter* Player = Spawn<ABFPlayerCharacter>(*this, World, BFTestWorldData::PlayerBlueprintClassPath, FVector::ZeroVector);
	UClass* DamageEffect = LoadClass<UGameplayEffect>(nullptr, DamageEffectClassPath);
	const UBFAttackDefinition* Slash = LoadObject<UBFAttackDefinition>(nullptr, SlashPath);
	if (!Dragon || !Player || !TestNotNull(TEXT("The damage loads"), DamageEffect) || !TestNotNull(TEXT("The slash loads"), Slash))
	{
		return false;
	}
	const FBFWeaponBlood& Blood = Player->WeaponDefinition->Blood;
	const auto Shown = [Player, &Blood]() { return BFTestPrimitiveData::Read(*Player->GetWeaponMesh(), Blood.AmountParameter); };
	const auto Hit = [&]() { BFDamageApplication::ApplyAttackDamage(*Player->GetBFAbilitySystemComponent(), *Dragon->GetBFAbilitySystemComponent(), DamageEffect, *Slash, 1.f, nullptr); };

	Dragon->GetBFAbilitySystemComponent()->AddLooseGameplayTag(BFGameplayTags::State_IFrames);
	Hit();
	TestEqual(TEXT("A slash that takes no HP leaves the blade clean"), Shown(), 0.f);
	Dragon->GetBFAbilitySystemComponent()->RemoveLooseGameplayTag(BFGameplayTags::State_IFrames);

	Hit();
	TestEqual(TEXT("A slash that takes HP makes the blade bloody"), Shown(), 1.f);
	TickFor(World, Blood.FadeSeconds * 0.5f);
	TestEqual(TEXT("Half the time leaves half of the blood"), Shown(), 0.5f, Tolerance);
	Hit();
	TestEqual(TEXT("The next slash makes it fresh"), Shown(), 1.f);
	TickFor(World, Blood.FadeSeconds * 0.5f);
	TestEqual(TEXT("The fade starts from the last slash"), Shown(), 0.5f, Tolerance);
	TickFor(World, Blood.FadeSeconds * 0.5f + 0.1f);
	TestEqual(TEXT("In the end the blade is clean"), Shown(), 0.f);

	BFDamageApplication::ApplyAttackDamage(*Dragon->GetBFAbilitySystemComponent(), *Player->GetBFAbilitySystemComponent(), DamageEffect, *Slash, 1.f, nullptr);
	TestEqual(TEXT("Being cut does not make the blade bloody"), Shown(), 0.f);
	return true;
}

#endif
