#pragma once

#include "CoreMinimal.h"
#include "UObject/TopLevelAssetPath.h"

class IAssetRegistry;
struct FAssetData;

struct FBFAssetPrefix
{
	FTopLevelAssetPath Class;
	FString Prefix;
};

namespace BFAssetRules
{
	const TArray<FBFAssetPrefix>& GetAssetPrefixes();
	const TArray<FBFAssetPrefix>& GetBlueprintParentPrefixes();

	bool IsCheckedPackage(FStringView PackageName);
	bool IsProjectPackage(FStringView PackageName);
	bool IsThirdPartyPackage(FStringView PackageName);
	bool IsUntrackedFabPackage(FStringView PackageName);
	bool IsTemporaryPackage(FStringView PackageName);
	bool IsIgnoredReference(FStringView PackageName);
	bool IsAllowedBrokenReference(FStringView PackageName, FStringView ReferencedPackageName);
	FString FindRequiredPrefix(TConstArrayView<FTopLevelAssetPath> ClassLineage, TConstArrayView<FTopLevelAssetPath> NativeParentLineage);
	bool HasRequiredPrefix(FStringView AssetName, FStringView Prefix);

	TArray<FText> CheckReferences(FStringView PackageName, TConstArrayView<FName> ReferencedPackages, TFunctionRef<bool(const FString&)> DoesPackageExist);

	TArray<FTopLevelAssetPath> GetClassLineage(const IAssetRegistry& Registry, const FTopLevelAssetPath& Class);
	TArray<FText> CheckAsset(const IAssetRegistry& Registry, const FAssetData& Asset);
	TArray<FText> FindUnusedExceptions(const IAssetRegistry& Registry);
}
