#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimInstance.h"
#include "Boss/BFBossCameraFadeRules.h"
#include "Boss/BFBossCameraFadeSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossCameraFadeRulesTest, "BossFight.Dragon.CameraFade.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossCameraFadeRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCameraFadeRules;

	const FSphere Tube[] = { FSphere(FVector(0.f, 0.f, 0.f), 10.f), FSphere(FVector(100.f, 0.f, 0.f), 20.f), FSphere(FVector(100.f, 100.f, 0.f), 20.f) };
	TestEqual(TEXT("Between two bones the skin is between their radii"), DistanceToTube(Tube, FVector(50.f, -40.f, 0.f)), 25.f, 0.01f);
	TestEqual(TEXT("Past the end the distance is to the last bone's skin"), DistanceToTube(Tube, FVector(100.f, 140.f, 0.f)), 20.f, 0.01f);
	TestEqual(TEXT("Inside it is negative"), DistanceToTube(Tube, FVector(100.f, 50.f, 0.f)), -20.f, 0.01f);
	TestTrue(TEXT("Without bones nothing is near"), DistanceToTube({}, FVector::ZeroVector) > 1.e6f);

	FBFBossCameraFadeParams Params;
	Params.Head = { 50.f, 130.f };
	Params.HeadTimes = { 0.1f, 0.2f };
	Params.TorsoByTorso = { 60.f, 100.f };
	Params.TorsoByHead = { 30.f, 50.f };
	Params.InsideTorso = { 20.f, 60.f };
	Params.TorsoTimes = { 0.2f, 0.4f };
	constexpr float Far = 1000.f;
	constexpr float Step = 0.05f;

	FBFBossCameraFade Fade = Advance({}, 50.f, Far, Params, Step);
	TestEqual(TEXT("A head that has not come close stays"), Fade.HeadHidden, 0.f);
	Fade = Advance(Fade, 49.f, Far, Params, Step);
	TestEqual(TEXT("A close head goes over its hide time"), Fade.HeadHidden, 0.5f, 0.001f);
	Fade = Advance(Fade, 129.f, Far, Params, Step);
	TestEqual(TEXT("Between the distances it goes on hiding"), Fade.HeadHidden, 1.f, 0.001f);
	Fade = Advance(Fade, 130.f, Far, Params, Step);
	TestEqual(TEXT("A far head comes back over its show time"), Fade.HeadHidden, 0.75f, 0.001f);
	Fade = Advance(Fade, 90.f, Far, Params, Step);
	TestEqual(TEXT("Between the distances it goes on coming back"), Fade.HeadHidden, 0.5f, 0.001f);
	TestEqual(TEXT("A head that hides outside the torso's own distance leaves the torso"), Fade.TorsoHidden, 0.f);
	Fade = Advance(Fade, Far, Far, Params, 10.f);
	TestEqual(TEXT("It stops when it is all back"), Fade.HeadHidden, 0.f);

	Fade = Advance({}, Far, 60.f, Params, Step);
	TestEqual(TEXT("A torso that has not come close stays"), Fade.TorsoHidden, 0.f);
	Fade = Advance(Fade, Far, 59.f, Params, Step);
	TestEqual(TEXT("A close torso goes over its hide time"), Fade.TorsoHidden, 0.25f, 0.001f);
	TestEqual(TEXT("The torso does not take the head along"), Fade.HeadHidden, 0.f);
	TestEqual(TEXT("A camera beside the torso is not in it"), Fade.InsideTorso, 0.f);
	Fade = Advance(Fade, Far, 99.f, Params, Step);
	TestEqual(TEXT("Between the distances the torso goes on hiding"), Fade.TorsoHidden, 0.5f, 0.001f);
	Fade = Advance(Fade, Far, 100.f, Params, Step);
	TestEqual(TEXT("A far torso comes back over its show time"), Fade.TorsoHidden, 0.375f, 0.001f);

	Fade = Advance({}, Far, 20.f, Params, Step);
	TestEqual(TEXT("At the skin the camera is not in the torso yet"), Fade.InsideTorso, 0.f);
	Fade = Advance(Fade, Far, 19.f, Params, Step);
	Fade = Advance(Fade, Far, 59.f, Params, Step);
	TestEqual(TEXT("It counts as inside until it is well out"), Fade.InsideTorso, 0.5f, 0.001f);
	Fade = Advance(Fade, Far, 60.f, Params, Step);
	TestEqual(TEXT("Out of the torso its outline comes back first"), Fade.InsideTorso, 0.375f, 0.001f);
	TestEqual(TEXT("and the rest of it waits for its own distance"), Fade.TorsoHidden, 1.f, 0.001f);

	Fade = Advance({}, 30.f, Far, Params, Step);
	TestEqual(TEXT("A jaw that only brushes the camera leaves the torso"), Fade.TorsoHidden, 0.f);
	Fade = Advance(Fade, 29.f, Far, Params, Step);
	TestEqual(TEXT("A camera at the neck takes the torso with it"), Fade.TorsoHidden, 0.25f, 0.001f);
	Fade = Advance(Fade, 51.f, Far, Params, Step);
	TestEqual(TEXT("The torso comes back while the head is still gone"), Fade.TorsoHidden, 0.125f, 0.001f);
	TestEqual(TEXT("and the head stays gone"), Fade.HeadHidden, 1.f, 0.001f);

	Fade = Advance({}, 0.f, 0.f, Params, 10.f);
	Fade = Advance(Fade, Far, 80.f, Params, Step);
	TestEqual(TEXT("One cause that ends does not bring the torso back while the other holds"), Fade.TorsoHidden, 1.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossCameraFadeAssetsTest, "BossFight.Dragon.CameraFade.Assets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossCameraFadeAssetsTest::RunTest(const FString& Parameters)
{
	const UClass* AnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/_BossFight/Dragon/ABP_Dragon.ABP_Dragon_C"));
	const FObjectProperty* Slot = AnimClass ? FindFProperty<FObjectProperty>(AnimClass, TEXT("CameraFadeSettings")) : nullptr;
	const UBFBossCameraFadeSettings* Settings = Slot ? Cast<UBFBossCameraFadeSettings>(Slot->GetObjectPropertyValue_InContainer(AnimClass->GetDefaultObject())) : nullptr;
	const USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon.SK_Dragon"));
	if (!TestNotNull(TEXT("ABP_Dragon has its camera fade settings"), Settings) || !TestNotNull(TEXT("The dragon's mesh loads"), Mesh))
	{
		return false;
	}
	TestTrue(TEXT("The head comes back farther out than it goes"), Settings->ShowDistance > Settings->HideDistance);
	TestTrue(TEXT("The torso comes back farther out than it goes"), Settings->TorsoShowDistance > Settings->TorsoHideDistance
		&& Settings->TorsoShowDistanceToHead > Settings->TorsoHideDistanceToHead && Settings->InsideTorsoShowDistance > Settings->InsideTorsoHideDistance);
	TestTrue(TEXT("The head goes before it takes the torso with it"), Settings->TorsoHideDistanceToHead < Settings->HideDistance);
	TestTrue(TEXT("There are tubes to measure to"), Settings->Bones.Num() > 1 && Settings->TorsoBones.Num() > 1);
	TArray<FBFBossCameraFadeBone> Points = Settings->Bones;
	Points.Append(Settings->TorsoBones);
	for (const FBFBossCameraFadeBone& Point : Points)
	{
		TestTrue(FString::Printf(TEXT("The dragon has the bone or the socket %s"), *Point.Bone.ToString()), Mesh->GetRefSkeleton().FindBoneIndex(Point.Bone) != INDEX_NONE || Mesh->FindSocket(Point.Bone));
	}
	for (const TCHAR* Path : { TEXT("/Game/_BossFight/Dragon/Materials/MI_Dragon_Body.MI_Dragon_Body"), TEXT("/Game/_BossFight/Dragon/Materials/MI_Dragon_Wing.MI_Dragon_Wing") })
	{
		const UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path);
		for (const FName Parameter : { Settings->HiddenParameter, Settings->TorsoHiddenParameter, Settings->InsideTorsoParameter })
		{
			FMaterialParameterMetadata Metadata;
			TestTrue(FString::Printf(TEXT("%s reads %s from the primitive"), Path, *Parameter.ToString()),
				Material && Material->GetParameterValue(EMaterialParameterType::Scalar, FMemoryImageMaterialParameterInfo(Parameter), Metadata) && Metadata.PrimitiveDataIndex != INDEX_NONE);
		}
	}
	return true;
}

#endif
