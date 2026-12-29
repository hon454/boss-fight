#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossWindComponent.h"
#include "Boss/BFBossWindRules.h"
#include "Boss/BFBossWindSettings.h"
#include "Character/BFBossCharacter.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossWindRulesTest, "BossFight.Dragon.Wind.Rules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossWindTimeTest, "BossFight.Dragon.Wind.GoesWithTheBossAndEndsAtARetry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossWindRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossWindRules;

	const FBFBossWindWave Wave{ .FrontSpeed = 1000.f, .RiseSeconds = 0.2f, .FallSeconds = 1.f };
	FBFBossWindGust Gust{ .Origin = FVector(500.0, 0.0, 0.0), .Speed = 1000.f, .Reach = 2000.f };
	const auto At = [&Gust, &Wave](double X, float Age)
	{
		Gust.Age = Age;
		return GetWind(Gust, Wave, FVector(500.0 + X, 0.0, 0.0)).X;
	};

	TestTrue(TEXT("The front has reached the near place"), At(400.0, 0.5f) > 0.0);
	TestEqual(TEXT("It has not reached the far one"), At(1000.0, 0.5f), 0.0);
	TestTrue(TEXT("At its height the wind is weaker far away"), At(1000.0, 1.2f) > 0.0 && At(1000.0, 1.2f) < At(400.0, 0.6f));
	TestEqual(TEXT("It blows away from the origin on the other side"), At(-400.0, 0.6f), -At(400.0, 0.6f), 1e-3);
	TestEqual(TEXT("Nothing blows beyond the reach"), At(2100.0, 2.4f), 0.0);

	const float End = Wave.RiseSeconds + Wave.FallSeconds + Gust.Reach / Wave.FrontSpeed;
	TArray<FBFBossWindGust> Gusts;
	Gust.Age = 0.f;
	Add(Gusts, Gust);
	Advance(Gusts, Wave, End - 0.01f);
	TestEqual(TEXT("The gust stays until the wind is over everywhere"), Gusts.Num(), 1);
	Advance(Gusts, Wave, 0.02f);
	TestEqual(TEXT("Then it goes"), Gusts.Num(), 0);

	Gust.Forward = FVector2D(0.0, 1.0);
	Gust.Age = 0.6f;
	TestTrue(TEXT("A wind with a full forward share blows only forward"), GetWind(Gust, Wave, FVector(900.0, 0.0, 0.0)).GetSafeNormal().Equals(FVector::YAxisVector));

	for (int32 Index = 0; Index <= MaxGusts; ++Index)
	{
		Gust.Speed = Index;
		Add(Gusts, Gust);
	}
	TestTrue(TEXT("The oldest gust makes room for a new one"), Gusts.Num() == MaxGusts && Gusts[0].Speed == 1.f && Gusts.Last().Speed == MaxGusts);
	return true;
}

bool FBFBossWindTimeTest::RunTest(const FString& Parameters)
{
	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C"));
	FBFTestWorld World;
	ABFBossCharacter* Dragon = DragonClass ? World.Get()->SpawnActorDeferred<ABFBossCharacter>(DragonClass, FTransform::Identity) : nullptr;
	if (!TestNotNull(TEXT("The dragon spawns"), Dragon))
	{
		return false;
	}
	Dragon->bStartAIOnBeginPlay = false;
	Dragon->FinishSpawning(FTransform::Identity);
	UBFBossWindComponent* Wind = Dragon->FindComponentByClass<UBFBossWindComponent>();
	if (!TestTrue(TEXT("The dragon has a wind with a collection"), Wind && Wind->Settings && Wind->Settings->Collection))
	{
		return false;
	}
	UMaterialParameterCollectionInstance* Values = World.Get()->GetParameterCollectionInstance(Wind->Settings->Collection);
	// Its speed is in B, its reach in A. Only the reach tells a gust from none when the strength is 0.
	const auto GetBlow = [Values]()
	{
		FLinearColor Blow;
		Values->GetVectorParameterValue(TEXT("Gust0Blow"), Blow);
		return Blow;
	};
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float HitStop = 0.1f;

	Wind->Blow(EBFBossWind::Landing, FVector::ZeroVector);
	Dragon->CustomTimeDilation = HitStop;
	World.Get()->Tick(LEVELTICK_All, TickSeconds);
	TestEqual(TEXT("In a hit stop the wind is as slow as the dragon"), Wind->GetGusts()[0].Age, TickSeconds * HitStop, UE_KINDA_SMALL_NUMBER);
	const FBFBossWindShape& Landing = Wind->Settings->Landing;
	TestTrue(TEXT("The materials get the wind"), GetBlow().B == Landing.Speed * Wind->Settings->Strength && GetBlow().A == Landing.Reach);

	Dragon->ResetForRetry();
	TestTrue(TEXT("Nothing blows after a retry"), Wind->GetGusts().IsEmpty() && GetBlow().B == 0.f && GetBlow().A == 0.f);
	return true;
}

#endif
