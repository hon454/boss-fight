#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Character/BFBossCharacter.h"
#include "Character/BFContactShadeComponent.h"
#include "Character/BFContactShadeSettings.h"
#include "Character/BFGameplayCueNotify_DeathDissolve.h"
#include "Components/DecalComponent.h"
#include "Misc/AutomationTest.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFContactShadeLooksDownTest, "BossFight.Character.ContactShadeLooksDown",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFContactShadeLeavesWithBodyTest, "BossFight.Character.ContactShadeLeavesWithBody",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossFloorShadowTest, "BossFight.Character.BossFloorShadow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFContactShadeTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const DissolveClassPath = TEXT("/Game/_BossFight/Player/Cues/GC_Player_DeathDissolve.GC_Player_DeathDissolve_C");

	template <typename ActorType>
	ActorType* Spawn(UWorld& World, const TCHAR* ClassPath)
	{
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		UClass* Class = LoadClass<ActorType>(nullptr, ClassPath);
		return Class ? World.SpawnActor<ActorType>(Class, FTransform(FRotator(0.f, 90.f, 0.f), FVector(0.f, 0.f, 100.f)), Parameters) : nullptr;
	}
}

// A spot that turned with its bone would lie on the shin or vanish under a lifted foot.
bool FBFContactShadeLooksDownTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* ClassPath : { BFTestWorldData::PlayerBlueprintClassPath, BFContactShadeTestData::DragonClassPath })
	{
		FBFTestWorld World;
		const ABFCharacterBase* Character = BFContactShadeTestData::Spawn<ABFCharacterBase>(*World.Get(), ClassPath);
		const UBFContactShadeSettings* Settings = Character ? Character->GetContactShade()->Settings : nullptr;
		if (!TestTrue(FString::Printf(TEXT("%s has spots"), ClassPath), Settings && !Settings->Spots.IsEmpty()))
		{
			return false;
		}
		Character->GetMesh()->SetWorldRotation(FRotator(40.f, 70.f, 20.f));
		TArray<FName> Bones;
		for (const UDecalComponent* Decal : TInlineComponentArray<UDecalComponent*>(Character))
		{
			Bones.Add(Decal->GetAttachSocketName());
			TestTrue(FString::Printf(TEXT("%s: the spot of %s looks down"), ClassPath, *Bones.Last().ToString()), Decal->GetForwardVector().Equals(FVector::DownVector, 0.01f));
		}
		for (const FBFContactShadeSpot& Spot : Settings->Spots)
		{
			TestTrue(FString::Printf(TEXT("%s: %s has its spot"), ClassPath, *Spot.Bone.ToString()), Bones.Contains(Spot.Bone));
		}
	}
	return true;
}

bool FBFContactShadeLeavesWithBodyTest::RunTest(const FString& Parameters)
{
	FBFTestWorld World;
	ACharacter* Player = BFContactShadeTestData::Spawn<ACharacter>(*World.Get(), BFTestWorldData::PlayerBlueprintClassPath);
	ABFGameplayCueNotify_DeathDissolve* Dissolve = BFContactShadeTestData::Spawn<ABFGameplayCueNotify_DeathDissolve>(*World.Get(), BFContactShadeTestData::DissolveClassPath);
	if (!TestNotNull(TEXT("The player spawns"), Player) || !TestNotNull(TEXT("The dissolve cue spawns"), Dissolve))
	{
		return false;
	}
	const TInlineComponentArray<UDecalComponent*> Decals(Player);
	if (!TestFalse(TEXT("The player has no spots"), Decals.IsEmpty()))
	{
		return false;
	}
	const auto TestOpacity = [this, &Decals](const TCHAR* When, float Expected)
	{
		for (const UDecalComponent* Decal : Decals)
		{
			TestEqual(FString::Printf(TEXT("%s: the opacity of the spot of %s"), When, *Decal->GetAttachSocketName().ToString()), Decal->DecalColor.A, Expected);
		}
	};
	TestOpacity(TEXT("Alive"), 1.f);
	Dissolve->OnActive(Player, FGameplayCueParameters());
	TestOpacity(TEXT("Dissolved"), 0.f);
	Dissolve->OnRemove(Player, FGameplayCueParameters());
	TestOpacity(TEXT("Restored"), 1.f);
	return true;
}

// The floor's own light stays off the boss, and the boss's shadow still falls in it.
bool FBFBossFloorShadowTest::RunTest(const FString& Parameters)
{
	FBFTestWorld World;
	ABFBossCharacter* Boss = BFContactShadeTestData::Spawn<ABFBossCharacter>(*World.Get(), BFContactShadeTestData::DragonClassPath);
	const USkeletalMeshComponent* Shadow = Boss ? FindObjectFast<USkeletalMeshComponent>(Boss, TEXT("FloorShadow")) : nullptr;
	if (!TestNotNull(TEXT("The dragon has a floor shadow"), Shadow) || !TestNotNull(TEXT("The dragon has a body"), Boss->GetMesh()))
	{
		return false;
	}
	TestFalse(TEXT("The dragon takes the floor's light"), static_cast<bool>(Boss->GetMesh()->LightingChannels.bChannel1));
	TestTrue(TEXT("The shadow falls in the floor's light"), static_cast<bool>(Shadow->LightingChannels.bChannel1));
	TestFalse(TEXT("The shadow falls in the light of the world"), static_cast<bool>(Shadow->LightingChannels.bChannel0));
	TestTrue(TEXT("The shadow casts while it is hidden"), Shadow->bHiddenInGame && Shadow->CastShadow && Shadow->bCastHiddenShadow);
	TestTrue(TEXT("The shadow has the shape of the dragon"), Shadow->GetSkinnedAsset() && Shadow->GetSkinnedAsset() == Boss->GetMesh()->GetSkinnedAsset());
	TestTrue(TEXT("The shadow moves with the dragon"), Shadow->LeaderPoseComponent.Get() == Boss->GetMesh());
	return true;
}

#endif
