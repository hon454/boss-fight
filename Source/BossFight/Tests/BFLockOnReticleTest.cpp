#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Materials/MaterialInterface.h"
#include "UI/BFLockOnReticleSettings.h"
#include "UI/BFLockOnReticleViewModel.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnReticleSwitchTest, "BossFight.LockOnReticle.ViewModel.Switch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnReticleViewModelReleaseTest, "BossFight.LockOnReticle.ViewModel.Release",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnReticleViewModelOffScreenTest, "BossFight.LockOnReticle.ViewModel.OffScreen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnReticleSettingsAssetTest, "BossFight.LockOnReticle.SettingsAsset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFLockOnReticleTestData
{
	const TCHAR* SettingsPath = TEXT("/Game/_BossFight/UI/DA_LockOnReticle.DA_LockOnReticle");
	constexpr float Tolerance = 0.0001f;
	const FVector2D Viewport(1920.0, 1080.0);
	const FVector Head(1000.0, 0.0, 400.0);
	const FVector Chest(800.0, 100.0, 250.0);
	const TOptional<FVector> NoLock;

	// Values of its own, so that tuning the reticle's data asset changes nothing here.
	UBFLockOnReticleViewModel* MakeViewModel()
	{
		UBFLockOnReticleSettings* Settings = NewObject<UBFLockOnReticleSettings>();
		const auto Set = [Settings](const TCHAR* Name, float Value)
		{
			*FindFProperty<FFloatProperty>(UBFLockOnReticleSettings::StaticClass(), Name)->ContainerPtrToValuePtr<float>(Settings) = Value;
		};
		Set(TEXT("AcquireSeconds"), 0.17f);
		Set(TEXT("AcquireStartScale"), 2.3f);
		Set(TEXT("AcquireStartOpacity"), 0.35f);
		Set(TEXT("AcquireEaseExponent"), 3.f);
		Set(TEXT("ReleaseSeconds"), 0.07f);
		UBFLockOnReticleViewModel* ViewModel = NewObject<UBFLockOnReticleViewModel>();
		ViewModel->Initialize(Settings);
		return ViewModel;
	}
}

bool FBFLockOnReticleSwitchTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnReticleTestData;
	UBFLockOnReticleViewModel* ViewModel = MakeViewModel();
	ViewModel->Advance(0.016f, Head);
	ViewModel->Place(FVector2D(900.0, 300.0), Viewport, 1.f);
	ViewModel->Advance(0.2f, Head);
	ViewModel->Place(FVector2D(900.0, 300.0), Viewport, 1.f);
	ViewModel->Advance(0.016f, Chest);
	ViewModel->Place(FVector2D(1200.0, 600.0), Viewport, 1.f);
	TestEqual(TEXT("The world point is the new one in the same frame"), ViewModel->GetPointLocation(), Chest);
	TestEqual(TEXT("The reticle is at the new point in the same frame"), ViewModel->GetScreenPosition(), FVector2D(1200.0, 600.0));
	TestEqual(TEXT("A switch after the contraction keeps scale 1"), ViewModel->GetScale(), FVector2D::UnitVector);
	TestEqual(TEXT("A switch after the contraction keeps opacity 1"), ViewModel->GetOpacity(), 1.f, Tolerance);

	UBFLockOnReticleViewModel* Early = MakeViewModel();
	Early->Advance(0.016f, Head);
	Early->Advance(0.05f, Head);
	Early->Advance(0.035f, Chest);
	TestEqual(TEXT("A switch during the contraction goes on with the time left"), static_cast<float>(Early->GetScale().X), 1.1625f, Tolerance);

	ViewModel->Place(FVector2D(1200.0, 600.0), FVector2D(1280.0, 720.0), 2.f / 3.f);
	TestTrue(TEXT("The position is divided by the viewport scale"), ViewModel->GetScreenPosition().Equals(FVector2D(1800.0, 900.0), 0.001));
	return true;
}

bool FBFLockOnReticleViewModelReleaseTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnReticleTestData;
	UBFLockOnReticleViewModel* ViewModel = MakeViewModel();
	ViewModel->Place(FVector2D(900.0, 300.0), Viewport, 1.f);
	TestFalse(TEXT("The reticle is not drawn without a lock"), ViewModel->IsVisible());

	ViewModel->Advance(0.016f, Head);
	ViewModel->Advance(0.2f, Head);
	ViewModel->Advance(0.016f, NoLock);
	ViewModel->Place(FVector2D(900.0, 300.0), Viewport, 1.f);
	TestTrue(TEXT("The reticle is drawn while it fades"), ViewModel->IsVisible());
	ViewModel->Advance(0.035f, NoLock);
	TestEqual(TEXT("The fade is half way"), ViewModel->GetOpacity(), 0.5f, Tolerance);
	TestEqual(TEXT("The fade keeps the scale"), ViewModel->GetScale(), FVector2D::UnitVector);
	TestEqual(TEXT("The fade stays at the last world point"), ViewModel->GetPointLocation(), Head);

	ViewModel->Advance(0.016f, Chest);
	TestEqual(TEXT("A lock during the fade plays the contraction from the start"), static_cast<float>(ViewModel->GetScale().X), 2.3f, Tolerance);
	TestEqual(TEXT("A lock during the fade starts at the start opacity"), ViewModel->GetOpacity(), 0.35f, Tolerance);

	ViewModel->Advance(0.016f, NoLock);
	ViewModel->Advance(0.07f, NoLock);
	ViewModel->Place(FVector2D(900.0, 300.0), Viewport, 1.f);
	TestFalse(TEXT("The reticle is not drawn after the fade"), ViewModel->IsVisible());

	ViewModel->Advance(0.016f, Head);
	ViewModel->Advance(0.085f, Head);
	ViewModel->Advance(0.f, NoLock);
	TestEqual(TEXT("A fade during the contraction keeps the scale it had"), static_cast<float>(ViewModel->GetScale().X), 1.1625f, Tolerance);
	TestEqual(TEXT("A fade during the contraction starts from the opacity it had"), ViewModel->GetOpacity(), 0.91875f, Tolerance);
	return true;
}

bool FBFLockOnReticleViewModelOffScreenTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnReticleTestData;
	UBFLockOnReticleViewModel* ViewModel = MakeViewModel();
	ViewModel->Advance(0.016f, Head);
	ViewModel->Place(FVector2D(900.0, -5.0), Viewport, 1.f);
	TestFalse(TEXT("A lock on a point above the screen is not drawn"), ViewModel->IsVisible());
	ViewModel->Advance(0.085f, Head);
	ViewModel->Place(FVector2D(900.0, 5.0), Viewport, 1.f);
	TestTrue(TEXT("The reticle is drawn when the point comes back"), ViewModel->IsVisible());
	TestEqual(TEXT("The contraction ran while the point was off screen"), static_cast<float>(ViewModel->GetScale().X), 1.1625f, Tolerance);
	ViewModel->Place(TOptional<FVector2D>(), Viewport, 1.f);
	TestFalse(TEXT("A failed projection hides the reticle"), ViewModel->IsVisible());
	ViewModel->Advance(0.2f, Head);
	ViewModel->Place(FVector2D(900.0, 5.0), Viewport, 1.f);
	TestTrue(TEXT("The reticle comes back"), ViewModel->IsVisible());
	TestEqual(TEXT("It comes back at scale 1"), ViewModel->GetScale(), FVector2D::UnitVector);
	TestEqual(TEXT("It comes back at opacity 1"), ViewModel->GetOpacity(), 1.f, Tolerance);
	return true;
}

bool FBFLockOnReticleSettingsAssetTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnReticleTestData;
	const UBFLockOnReticleSettings* Settings = LoadObject<UBFLockOnReticleSettings>(nullptr, SettingsPath);
	if (!TestNotNull(TEXT("DA_LockOnReticle loads"), Settings))
	{
		return false;
	}
	const UMaterialInterface* Material = Settings->Material;
	if (!TestNotNull(TEXT("The settings have a material"), Material))
	{
		return false;
	}
	for (const FName Name : { BFLockOnReticleMaterial::CoreRatio, BFLockOnReticleMaterial::CoreEdgeSoftness, BFLockOnReticleMaterial::HaloOpacity })
	{
		float Value = 0.f;
		TestTrue(FString::Printf(TEXT("The material has %s"), *Name.ToString()), Material->GetScalarParameterValue(Name, Value));
	}
	for (const FName Name : { BFLockOnReticleMaterial::CoreColor, BFLockOnReticleMaterial::HaloColor })
	{
		FLinearColor Value = FLinearColor::Black;
		TestTrue(FString::Printf(TEXT("The material has %s"), *Name.ToString()), Material->GetVectorParameterValue(Name, Value));
	}
	return true;
}

#endif
