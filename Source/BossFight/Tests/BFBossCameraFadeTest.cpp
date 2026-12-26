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
	Params.HideDistance = 200.f;
	Params.ShowDistance = 280.f;
	Params.HideSeconds = 0.1f;
	Params.ShowSeconds = 0.2f;

	FBFBossCameraFade Fade = Advance({}, 240.f, Params, 0.05f);
	TestEqual(TEXT("A head that has not come close stays"), Fade.Hidden, 0.f);
	Fade = Advance(Fade, 199.f, Params, 0.05f);
	TestEqual(TEXT("A close head goes over HideSeconds"), Fade.Hidden, 0.5f, 0.001f);
	Fade = Advance(Fade, 240.f, Params, 0.05f);
	TestEqual(TEXT("Between the distances it goes on hiding"), Fade.Hidden, 1.f, 0.001f);
	Fade = Advance(Fade, 281.f, Params, 0.05f);
	TestEqual(TEXT("A far head comes back over ShowSeconds"), Fade.Hidden, 0.75f, 0.001f);
	Fade = Advance(Fade, 240.f, Params, 0.05f);
	TestEqual(TEXT("Between the distances it goes on coming back"), Fade.Hidden, 0.5f, 0.001f);
	Fade = Advance(Fade, 1000.f, Params, 10.f);
	TestEqual(TEXT("It stops when it is all back"), Fade.Hidden, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossCameraFadeAssetsTest, "BossFight.Dragon.CameraFade.Assets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossCameraFadeAssetsTest::RunTest(const FString& Parameters)
{
	const UClass* AnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/_BossFight/Dragon/ABP_Dragon.ABP_Dragon_C"));
	const FObjectProperty* Slot = AnimClass ? FindFProperty<FObjectProperty>(AnimClass, TEXT("CameraFadeSettings")) : nullptr;
	const UBFBossCameraFadeSettings* Settings = Slot ? Cast<UBFBossCameraFadeSettings>(Slot->GetObjectPropertyValue_InContainer(AnimClass->GetDefaultObject())) : nullptr;
	const USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Fab/UltimateDragonBoss/Meshes/SK_Dragon.SK_Dragon"));
	if (!TestNotNull(TEXT("ABP_Dragon has its camera fade settings"), Settings) || !TestNotNull(TEXT("The dragon's mesh loads"), Mesh))
	{
		return false;
	}
	TestTrue(TEXT("The head comes back farther out than it goes"), Settings->ShowDistance > Settings->HideDistance);
	TestTrue(TEXT("There is a tube to measure to"), Settings->Bones.Num() > 1);
	for (const FBFBossCameraFadeBone& Point : Settings->Bones)
	{
		TestTrue(FString::Printf(TEXT("The dragon has the bone or the socket %s"), *Point.Bone.ToString()), Mesh->GetRefSkeleton().FindBoneIndex(Point.Bone) != INDEX_NONE || Mesh->FindSocket(Point.Bone));
	}
	for (const TCHAR* Path : { TEXT("/Game/_BossFight/Dragon/Materials/MI_Dragon_Body.MI_Dragon_Body"), TEXT("/Game/_BossFight/Dragon/Materials/MI_Dragon_Wing.MI_Dragon_Wing") })
	{
		const UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path);
		FMaterialParameterMetadata Metadata;
		TestTrue(FString::Printf(TEXT("%s reads the fade from the primitive"), Path),
			Material && Material->GetParameterValue(EMaterialParameterType::Scalar, FMemoryImageMaterialParameterInfo(Settings->HiddenParameter), Metadata) && Metadata.PrimitiveDataIndex != INDEX_NONE);
	}
	return true;
}

#endif
