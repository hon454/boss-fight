#pragma once

#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "Animation/AnimMontage.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Boss/BFBossAttackDefinition.h"

namespace BFTestBossAttacks
{
	// Every attack asset of the dragon that has a montage. A test that walks them sees a new attack without being told of it.
	inline TArray<const UBFBossAttackDefinition*> LoadDragonAttacks(FAutomationTestBase& Test)
	{
		const FName DataPath = TEXT("/Game/_BossFight/Dragon/Data");
		FARFilter Filter;
		Filter.PackagePaths.Add(DataPath);
		Filter.ClassPaths.Add(UBFBossAttackDefinition::StaticClass()->GetClassPathName());
		TArray<FAssetData> Assets;
		IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		AssetRegistry.ScanPathsSynchronous({ DataPath.ToString() });
		AssetRegistry.GetAssets(Filter, Assets);
		TArray<const UBFBossAttackDefinition*> Attacks;
		for (const FAssetData& Asset : Assets)
		{
			const UBFBossAttackDefinition* Attack = Cast<UBFBossAttackDefinition>(Asset.GetAsset());
			if (Test.TestTrue(FString::Printf(TEXT("%s has a montage"), *Asset.AssetName.ToString()), Attack && Attack->Montage))
			{
				Attacks.Add(Attack);
			}
		}
		Test.TestTrue(TEXT("The dragon has attacks"), Attacks.Num() > 0);
		return Attacks;
	}

	// The windows that sweep a shape. Projectile windows are not among them.
	inline int32 CountHitWindows(const UAnimMontage& Montage)
	{
		int32 Count = 0;
		for (const FAnimNotifyEvent& Notify : Montage.Notifies)
		{
			Count += Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<UBFAnimNotifyState_HitWindow>() ? 1 : 0;
		}
		return Count;
	}
}

#endif
