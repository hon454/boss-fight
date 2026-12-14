#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/BFLockOnReticleRules.h"
#include "UI/BFLockOnReticleSettings.h"
#include "UI/BFLockOnReticleViewModel.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnReticleAcquireTest, "BossFight.LockOnReticle.Rules.Acquire",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnReticleReleaseTest, "BossFight.LockOnReticle.Rules.Release",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnReticleOnScreenTest, "BossFight.LockOnReticle.Rules.OnScreen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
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

	FBFLockOnReticleTiming MakeTiming()
	{
		FBFLockOnReticleTiming Timing;
		Timing.AcquireSeconds = 0.17f;
		Timing.AcquireStartScale = 2.3f;
		Timing.AcquireStartOpacity = 0.35f;
		Timing.AcquireEaseExponent = 3.f;
		Timing.ReleaseSeconds = 0.07f;
		return Timing;
	}

	UBFLockOnReticleViewModel* MakeViewModel(FAutomationTestBase& Test)
	{
		const UBFLockOnReticleSettings* Settings = LoadObject<UBFLockOnReticleSettings>(nullptr, SettingsPath);
		if (!Test.TestNotNull(TEXT("DA_LockOnReticle loads"), Settings))
		{
			return nullptr;
		}
		UBFLockOnReticleViewModel* ViewModel = NewObject<UBFLockOnReticleViewModel>();
		ViewModel->Initialize(Settings);
		return ViewModel;
	}
}

bool FBFLockOnReticleAcquireTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnReticleTestData;
	struct FCase
	{
		float Seconds;
		float Scale;
		float Opacity;
	};
	const FCase Cases[] = { { 0.f, 2.3f, 0.35f }, { 0.085f, 1.1625f, 0.91875f }, { 0.17f, 1.f, 1.f }, { 0.3f, 1.f, 1.f } };
	for (const FCase& Case : Cases)
	{
		const FBFLockOnReticleAppearance Appearance = BFLockOnReticleRules::GetAcquireAppearance(MakeTiming(), Case.Seconds);
		TestEqual(FString::Printf(TEXT("Scale at %.3f s"), Case.Seconds), Appearance.Scale, Case.Scale, Tolerance);
		TestEqual(FString::Printf(TEXT("Opacity at %.3f s"), Case.Seconds), Appearance.Opacity, Case.Opacity, Tolerance);
	}
	return true;
}

bool FBFLockOnReticleReleaseTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnReticleTestData;
	const FBFLockOnReticleTiming Timing = MakeTiming();
	TestEqual(TEXT("Release starts at the opacity it had"), BFLockOnReticleRules::GetReleaseOpacity(Timing, 1.f, 0.f), 1.f, Tolerance);
	TestEqual(TEXT("Release is half way at 0.035 s"), BFLockOnReticleRules::GetReleaseOpacity(Timing, 1.f, 0.035f), 0.5f, Tolerance);
	TestEqual(TEXT("Release ends at 0.07 s"), BFLockOnReticleRules::GetReleaseOpacity(Timing, 1.f, 0.07f), 0.f, Tolerance);

	FBFLockOnReticleState State = BFLockOnReticleRules::Advance(FBFLockOnReticleState(), Timing, false, 0.1f);
	TestTrue(TEXT("Without a lock the reticle stays hidden"), State.Phase == EBFLockOnReticlePhase::Hidden);
	State = BFLockOnReticleRules::Advance(State, Timing, true, 0.1f);
	TestEqual(TEXT("The first locked frame starts the contraction"), State.Appearance.Scale, 2.3f, Tolerance);
	State = BFLockOnReticleRules::Advance(State, Timing, true, 0.085f);
	State = BFLockOnReticleRules::Advance(State, Timing, false, 0.01f);
	TestTrue(TEXT("Losing the lock starts the release"), State.Phase == EBFLockOnReticlePhase::Releasing);
	TestEqual(TEXT("Releasing keeps the scale it had"), State.Appearance.Scale, 1.1625f, Tolerance);
	TestEqual(TEXT("Releasing starts from the opacity it had"), State.Appearance.Opacity, 0.91875f, Tolerance);
	State = BFLockOnReticleRules::Advance(State, Timing, false, 0.07f);
	TestTrue(TEXT("The reticle is hidden after the release"), State.Phase == EBFLockOnReticlePhase::Hidden);
	TestEqual(TEXT("The hidden reticle has no opacity"), State.Appearance.Opacity, 0.f, Tolerance);
	return true;
}

bool FBFLockOnReticleOnScreenTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnReticleTestData;
	using BFLockOnReticleRules::IsOnScreen;
	TestTrue(TEXT("The middle is on screen"), IsOnScreen(FVector2D(960.0, 540.0), Viewport));
	TestTrue(TEXT("Just inside the edge is on screen"), IsOnScreen(FVector2D(1919.0, 1.0), Viewport));
	TestFalse(TEXT("Left of the screen is off screen"), IsOnScreen(FVector2D(-1.0, 540.0), Viewport));
	TestFalse(TEXT("Right of the screen is off screen"), IsOnScreen(FVector2D(1921.0, 540.0), Viewport));
	TestFalse(TEXT("Above the screen is off screen"), IsOnScreen(FVector2D(960.0, -1.0), Viewport));
	TestFalse(TEXT("Below the screen is off screen"), IsOnScreen(FVector2D(960.0, 1081.0), Viewport));
	TestFalse(TEXT("A failed projection is off screen"), IsOnScreen(TOptional<FVector2D>(), Viewport));
	return true;
}

bool FBFLockOnReticleSwitchTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnReticleTestData;
	UBFLockOnReticleViewModel* ViewModel = MakeViewModel(*this);
	if (!ViewModel)
	{
		return false;
	}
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

	UBFLockOnReticleViewModel* Early = MakeViewModel(*this);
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
	UBFLockOnReticleViewModel* ViewModel = MakeViewModel(*this);
	if (!ViewModel)
	{
		return false;
	}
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
	return true;
}

bool FBFLockOnReticleViewModelOffScreenTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnReticleTestData;
	UBFLockOnReticleViewModel* ViewModel = MakeViewModel(*this);
	if (!ViewModel)
	{
		return false;
	}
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
	TestEqual(TEXT("Core diameter"), Settings->CoreDiameter, 11.f);
	TestEqual(TEXT("Halo diameter"), Settings->HaloDiameter, 24.f);
	TestEqual(TEXT("Core colour"), Settings->CoreColor, FColor(255, 255, 255));
	TestEqual(TEXT("Halo colour"), Settings->HaloColor, FColor(190, 215, 255));
	TestEqual(TEXT("Halo opacity"), Settings->HaloOpacity, 0.45f);
	TestEqual(TEXT("Acquire time"), Settings->AcquireSeconds, 0.17f);
	TestEqual(TEXT("Acquire start scale"), Settings->AcquireStartScale, 2.3f);
	TestEqual(TEXT("Acquire start opacity"), Settings->AcquireStartOpacity, 0.35f);
	TestEqual(TEXT("Acquire ease exponent"), Settings->AcquireEaseExponent, 3.f);
	TestEqual(TEXT("Release time"), Settings->ReleaseSeconds, 0.07f);

	const UMaterialInterface* Material = Settings->Material;
	if (!TestNotNull(TEXT("The settings have a material"), Material))
	{
		return false;
	}
	TestTrue(TEXT("The material is a UI material"), Material->IsUIMaterial());
	TArray<FMaterialParameterInfo> Infos;
	TArray<FGuid> Ids;
	Material->GetAllParameterInfoOfType(EMaterialParameterType::Texture, Infos, Ids);
	TestEqual(TEXT("The material has no texture parameter"), Infos.Num(), 0);
	TArray<UTexture*> Textures;
	Material->GetUsedTextures(Textures);
	TestEqual(TEXT("The material uses no texture"), Textures.Num(), 0);

	UBFLockOnReticleViewModel* ViewModel = NewObject<UBFLockOnReticleViewModel>();
	ViewModel->Initialize(Settings);
	TestEqual(TEXT("The widget size is the halo diameter"), ViewModel->GetDiameter(), 24.f);
	const UMaterialInterface* Instance = ViewModel->GetMaterial();
	if (!TestNotNull(TEXT("The ViewModel makes a material instance"), Instance))
	{
		return false;
	}
	const auto TestScalar = [this, Material, Instance](const FName Name, float Expected)
	{
		float Value = 0.f;
		TestTrue(FString::Printf(TEXT("The material has %s"), *Name.ToString()), Material->GetScalarParameterValue(Name, Value));
		TestTrue(FString::Printf(TEXT("The instance has %s"), *Name.ToString()), Instance->GetScalarParameterValue(Name, Value));
		TestEqual(*Name.ToString(), Value, Expected, Tolerance);
	};
	const auto TestColor = [this, Material, Instance](const FName Name, const FColor& Expected)
	{
		FLinearColor Value = FLinearColor::Black;
		TestTrue(FString::Printf(TEXT("The material has %s"), *Name.ToString()), Material->GetVectorParameterValue(Name, Value));
		TestTrue(FString::Printf(TEXT("The instance has %s"), *Name.ToString()), Instance->GetVectorParameterValue(Name, Value));
		TestEqual(*Name.ToString(), Value.ToFColorSRGB(), Expected);
	};
	TestScalar(BFLockOnReticleMaterial::CoreRatio, 11.f / 24.f);
	TestScalar(BFLockOnReticleMaterial::CoreEdgeSoftness, Settings->CoreEdgeSoftness);
	TestScalar(BFLockOnReticleMaterial::HaloOpacity, 0.45f);
	TestColor(BFLockOnReticleMaterial::CoreColor, FColor(255, 255, 255));
	TestColor(BFLockOnReticleMaterial::HaloColor, FColor(190, 215, 255));
	return true;
}

#endif
