#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCharacterAbilitySystemTest, "BossFight.GASSkeleton.CharacterOwnsAbilitySystem",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace
{
	void TestOwnsAbilitySystem(FAutomationTestBase& Test, ABFCharacterBase* Character)
	{
		if (!Test.TestNotNull(TEXT("Character spawned"), Character))
		{
			return;
		}

		const IAbilitySystemInterface* AsInterface = Cast<IAbilitySystemInterface>(Character);
		if (!Test.TestNotNull(TEXT("Character implements IAbilitySystemInterface"), AsInterface))
		{
			return;
		}

		UAbilitySystemComponent* ASC = AsInterface->GetAbilitySystemComponent();
		Test.TestNotNull(TEXT("ASC is a UBFAbilitySystemComponent"), Cast<UBFAbilitySystemComponent>(ASC));
		if (!ASC)
		{
			return;
		}
		Test.TestTrue(TEXT("ASC is a component of the character"), ASC->GetOwner() == Character);
		Test.TestTrue(TEXT("ASC owner actor is the character"), ASC->GetOwnerActor() == Character);
		Test.TestTrue(TEXT("ASC avatar actor is the character"), ASC->GetAvatarActor() == Character);
	}
}

bool FBFCharacterAbilitySystemTest::RunTest(const FString& Parameters)
{
	FBFTestWorld World;
	ABFPlayerCharacter* Player = World.SpawnWithBlueprintMesh<ABFPlayerCharacter>();
	ABFBossCharacter* Boss = World.Spawn<ABFBossCharacter>();

	TestOwnsAbilitySystem(*this, Player);
	TestOwnsAbilitySystem(*this, Boss);

	if (Player && Boss)
	{
		TestTrue(TEXT("Player and boss have separate ASCs"), Player->GetAbilitySystemComponent() != Boss->GetAbilitySystemComponent());
	}
	return true;
}

#endif
