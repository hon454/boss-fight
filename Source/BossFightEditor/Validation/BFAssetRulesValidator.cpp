#include "Validation/BFAssetRulesValidator.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "Logging/TokenizedMessage.h"
#include "Misc/DataValidation.h"
#include "Misc/PackageName.h"
#include "Validation/BFAssetRules.h"

bool UBFAssetRulesValidator::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const
{
	return BFAssetRules::IsCheckedPackage(InAssetData.PackageName.ToString());
}

EDataValidationResult UBFAssetRulesValidator::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	IAssetRegistry& Registry = IAssetRegistry::GetChecked();
	FString Filename;
	if (Context.GetValidationUsecase() == EDataValidationUsecase::Save && FPackageName::DoesPackageExist(InAssetData.PackageName.ToString(), &Filename))
	{
		Registry.ScanModifiedAssetFiles({ Filename });
	}

	const TArray<FText> Errors = BFAssetRules::CheckAsset(Registry, InAssetData);
	for (const FText& Error : Errors)
	{
		AssetMessage(InAssetData, EMessageSeverity::Error, Error);
	}
	if (Errors.IsEmpty())
	{
		AssetPasses(InAsset);
	}
	return GetValidationResult();
}
