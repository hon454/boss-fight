#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Character/BFPlayerCharacter.h"
#include "Tests/BFTestInputAbility.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputTagPathTest, "BossFight.GASSkeleton.InputTagPath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFInputTagPathTest::RunTest(const FString& Parameters)
{
	FBFTestWorld World;
	ABFPlayerCharacter* Player = World.SpawnWithBlueprintMesh<ABFPlayerCharacter>();
	if (!TestNotNull(TEXT("Player spawned"), Player))
	{
		return false;
	}
	UBFAbilitySystemComponent* ASC = Player->GetBFAbilitySystemComponent();

	const FGameplayTag BoundTag = BFGameplayTags::InputTag_Attack_Light;
	const FGameplayTag UnboundTag = BFGameplayTags::InputTag;

	FBFAbilityGrant BoundGrant;
	BoundGrant.Ability = UBFTestInputAbility::StaticClass();
	BoundGrant.InputTag = BoundTag;
	FBFAbilityGrant UntaggedGrant;
	UntaggedGrant.Ability = UBFTestInputAbility::StaticClass();

	const FGameplayAbilitySpecHandle BoundHandle = ASC->GrantAbility(BoundGrant);
	const FGameplayAbilitySpecHandle UntaggedHandle = ASC->GrantAbility(UntaggedGrant);

	auto Instance = [ASC](FGameplayAbilitySpecHandle Handle) -> UBFTestInputAbility*
	{
		const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
		return Spec ? Cast<UBFTestInputAbility>(Spec->GetPrimaryInstance()) : nullptr;
	};
	UBFTestInputAbility* Bound = Instance(BoundHandle);
	UBFTestInputAbility* Untagged = Instance(UntaggedHandle);
	if (!TestNotNull(TEXT("Bound ability has an instance"), Bound) || !TestNotNull(TEXT("Untagged ability has an instance"), Untagged))
	{
		return false;
	}

	ASC->AbilityInputTagPressed(UnboundTag);
	ASC->AbilityInputTagReleased(UnboundTag);
	TestEqual(TEXT("A tag with no bound ability activates nothing"), Bound->ActivationCount + Untagged->ActivationCount, 0);

	ASC->AbilityInputTagPressed(BoundTag);
	TestEqual(TEXT("Pressing the bound tag activates the bound ability"), Bound->ActivationCount, 1);
	TestTrue(TEXT("Bound ability is active"), Bound->IsActive());
	TestEqual(TEXT("Pressing the bound tag leaves the untagged ability alone"), Untagged->ActivationCount, 0);

	ASC->AbilityInputTagReleased(BoundTag);
	TestEqual(TEXT("Release reaches the active ability"), Bound->InputReleasedCount, 1);
	TestEqual(TEXT("Release is not delivered as a press"), Bound->InputPressedCount, 0);

	ASC->AbilityInputTagPressed(BoundTag);
	TestEqual(TEXT("Press reaches the active ability"), Bound->InputPressedCount, 1);
	TestEqual(TEXT("Press on an active ability does not activate it again"), Bound->ActivationCount, 1);
	TestEqual(TEXT("Press is not delivered as a release"), Bound->InputReleasedCount, 1);

	return true;
}

#endif
