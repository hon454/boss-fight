#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "Boss/BFBossAnimInstance.h"
#include "Character/BFBossCharacter.h"
#include "Combat/BFLockOnPointSet.h"
#include "Combat/BFTargetable.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameplayEffect.h"
#include "Materials/MaterialInterface.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBlueprintTest, "BossFight.Dragon.Blueprint",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonBlueprintTestData
{
	const TCHAR* DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* DragonMeshPath = TEXT("/Game/Fab/UltimateDragonBoss/Meshes/SK_Dragon.SK_Dragon");
	const TCHAR* DragonInitEffectPath = TEXT("/Game/_BossFight/Dragon/Data/GE_Dragon_InitAttributes.GE_Dragon_InitAttributes_C");
	const TCHAR* DragonMaterialFolder = TEXT("/Game/_BossFight/Dragon/");
	const FName HeadBone(TEXT("Head"));
	const FName ChestBone(TEXT("Spine_03"));
	constexpr int32 MaterialSlotCount = 2;
}

bool FBFDragonBlueprintTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBlueprintTestData;

	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	const USkeletalMesh* DragonMesh = LoadObject<USkeletalMesh>(nullptr, DragonMeshPath);
	UClass* InitEffectClass = LoadClass<UGameplayEffect>(nullptr, DragonInitEffectPath);
	if (!TestNotNull(TEXT("Dragon blueprint loads"), DragonClass) || !TestNotNull(TEXT("Dragon mesh loads"), DragonMesh) || !TestNotNull(TEXT("Dragon init effect loads"), InitEffectClass))
	{
		return false;
	}

	FBFTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
	if (!TestNotNull(TEXT("Dragon blueprint spawns"), Dragon))
	{
		return false;
	}

	USkeletalMeshComponent* Mesh = Dragon->GetMesh();
	TestTrue(TEXT("Mesh is the Fab dragon"), Mesh->GetSkeletalMeshAsset() == DragonMesh);
	TestEqual(TEXT("Mesh has two material slots"), Mesh->GetNumMaterials(), MaterialSlotCount);
	for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
	{
		const UMaterialInterface* Material = Mesh->GetMaterial(Index);
		const bool bFromDragonFolder = Material && Material->GetPathName().StartsWith(DragonMaterialFolder);
		TestTrue(FString::Printf(TEXT("Material slot %d is filled from %s"), Index, DragonMaterialFolder), bFromDragonFolder);
	}

	Mesh->RefreshBoneTransforms();
	const FVector HeadInActor = Dragon->GetActorTransform().InverseTransformPosition(Mesh->GetBoneLocation(HeadBone));
	TestTrue(FString::Printf(TEXT("Head bone is ahead of the actor along +X (local %s)"), *HeadInActor.ToCompactString()), HeadInActor.X > FMath::Abs(HeadInActor.Y));

	TestTrue(TEXT("Dragon is a lock-on target"), Dragon->GetClass()->ImplementsInterface(UBFTargetable::StaticClass()));
	if (TestNotNull(TEXT("Dragon has a lock-on point set"), Dragon->LockOnPoints.Get()))
	{
		TestEqual(TEXT("The dragon's point set is DA_Dragon_LockOnPoints"), Dragon->LockOnPoints->GetName(), FString(TEXT("DA_Dragon_LockOnPoints")));
	}
	const TConstArrayView<FBFLockOnPoint> Points = Dragon->GetLockOnPoints();
	if (TestEqual(TEXT("The dragon has two lock-on points"), Points.Num(), 2))
	{
		TestEqual(TEXT("Lock-on point 0 is the head"), Points[0].BoneName, HeadBone);
		TestEqual(TEXT("Lock-on point 1 is the chest"), Points[1].BoneName, ChestBone);
		for (const FBFLockOnPoint& Point : Points)
		{
			TestTrue(FString::Printf(TEXT("Lock-on bone %s is on the dragon mesh"), *Point.BoneName.ToString()), Mesh->GetBoneIndex(Point.BoneName) != INDEX_NONE);
		}
	}

	TestTrue(TEXT("Anim class derives from UBFBossAnimInstance"), Mesh->GetAnimClass() && Mesh->GetAnimClass()->IsChildOf(UBFBossAnimInstance::StaticClass()));
	TestEqual(TEXT("Bones update off screen"), Mesh->VisibilityBasedAnimTickOption, EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones);

	TestTrue(TEXT("Startup effects hold the dragon init effect"), Dragon->StartupEffects.Contains(InitEffectClass));
	const UGameplayEffect* InitEffect = InitEffectClass->GetDefaultObject<UGameplayEffect>();
	const UAbilitySystemComponent* ASC = Dragon->GetAbilitySystemComponent();
	for (const FGameplayModifierInfo& Info : InitEffect->Modifiers)
	{
		float Expected = 0.f;
		if (Info.ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, Expected))
		{
			TestEqual(FString::Printf(TEXT("Dragon %s comes from the init effect"), *Info.Attribute.GetName()), ASC->GetNumericAttribute(Info.Attribute), Expected);
		}
	}
	TestTrue(TEXT("Dragon MaxHP is above zero"), ASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()) > 0.f);
	return true;
}

#endif
