#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossClawTrailComponent.h"
#include "Boss/BFBossClawTrailSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFSwordTrailComponent.h"
#include "Combat/BFWeaponDefinition.h"
#include "Materials/MaterialInterface.h"
#include "PSOPrecache.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTrailPrecacheTest, "BossFight.Combat.Trail.AsksForPipelineStatesBeforeTheFirstSheet",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFTrailPrecacheTestData
{
	const TCHAR* const PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");

	void TestAsksFor(FAutomationTestBase& Test, const TCHAR* What, UPrimitiveComponent& Trail, const UMaterialInterface* Material)
	{
		FPSOPrecacheParams Params;
		Trail.SetupPrecachePSOParams(Params);
		FMaterialInterfacePSOPrecacheParamsList Asked;
		Trail.CollectPSOPrecacheData(Params, Asked);
		Test.TestTrue(FString::Printf(TEXT("%s asks for the states of the material it draws with"), What),
			Material && Asked.Num() == 1 && Asked[0].MaterialInterface == Material && Asked[0].VertexFactoryDataList.Num() == 1);
	}
}

bool FBFTrailPrecacheTest::RunTest(const FString& Parameters)
{
	using namespace BFTrailPrecacheTestData;

	UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	if (!TestNotNull(TEXT("The player loads"), PlayerClass) || !TestNotNull(TEXT("The dragon loads"), DragonClass))
	{
		return false;
	}
	FBFTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const ABFPlayerCharacter* Player = World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform(FVector(3000.0, 0.0, 0.0)), Params);
	const ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
	UBFSwordTrailComponent* Sword = Player ? Player->FindComponentByClass<UBFSwordTrailComponent>() : nullptr;
	UBFBossClawTrailComponent* Claws = Dragon ? Dragon->FindComponentByClass<UBFBossClawTrailComponent>() : nullptr;
	if (!TestNotNull(TEXT("The player has a sword trail"), Sword) || !TestNotNull(TEXT("The dragon has a claw trail"), Claws)
		|| !TestNotNull(TEXT("The player has a weapon"), Player->WeaponDefinition.Get()) || !TestNotNull(TEXT("The claw trail has settings"), Claws->Settings.Get()))
	{
		return false;
	}
	TestAsksFor(*this, TEXT("The sword trail"), *Sword, Player->WeaponDefinition->Trail.Material);
	TestAsksFor(*this, TEXT("The claw trail"), *Claws, Claws->Settings->Material);
	return true;
}

#endif
