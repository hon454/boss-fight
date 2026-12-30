#include "Validation/BFAssetRules.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Misc/PackageName.h"

#define LOCTEXT_NAMESPACE "BFAssetRules"

namespace BFAssetRules
{
	const TCHAR* const ProjectFolder = TEXT("/Game/_BossFight/");
	const TCHAR* const ScratchFolder = TEXT("/Game/_BossFight/Scratch/");
	const TCHAR* const ThirdPartyFolder = TEXT("/Game/_ThirdParty/");
	const TCHAR* const UntrackedFabFolders[] = {
		TEXT("/Game/Fab/"),
		TEXT("/Game/_Fab/"),
	};
	const TCHAR* const TemplateFolders[] = {
		TEXT("/Game/Variant_Combat/"),
		TEXT("/Game/ThirdPerson/"),
		TEXT("/Game/LevelPrototyping/"),
	};
	const TCHAR* const ScriptFolder = TEXT("/Script/");
	const TCHAR* const TransientPackage = TEXT("/Engine/Transient");

	struct FBFAllowedBrokenReference
	{
		const TCHAR* Package;
		const TCHAR* ReferencedPackage;
	};
	const FBFAllowedBrokenReference AllowedBrokenReferences[] = {
		{ TEXT("/Game/_BossFight/Player/Mesh/SKEL_DarkKnight"), TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn") },
		{ TEXT("/Game/_BossFight/Player/Mesh/SKEL_DarkKnight"), TEXT("/Game/DF_KNIGHT/MESHES/DEFAULT/SKM_Manny") },
	};

	TArray<FName> GetReferencedPackages(const IAssetRegistry& Registry, FName PackageName)
	{
		TArray<FName> References;
		Registry.GetDependencies(PackageName, References, UE::AssetRegistry::EDependencyCategory::Package);
		return References;
	}

	const FBFAssetPrefix* FindNearestPrefix(TConstArrayView<FTopLevelAssetPath> Lineage, TConstArrayView<FBFAssetPrefix> Prefixes)
	{
		for (const FTopLevelAssetPath& Class : Lineage)
		{
			if (const FBFAssetPrefix* Found = Prefixes.FindByPredicate([&Class](const FBFAssetPrefix& Entry) { return Entry.Class == Class; }))
			{
				return Found;
			}
		}
		return nullptr;
	}
}

const TArray<FBFAssetPrefix>& BFAssetRules::GetAssetPrefixes()
{
	static const TArray<FBFAssetPrefix> Prefixes = {
		{ { TEXT("/Script/Engine"), TEXT("Blueprint") }, TEXT("BP_") },
		{ { TEXT("/Script/Engine"), TEXT("AnimBlueprint") }, TEXT("ABP_") },
		{ { TEXT("/Script/UMGEditor"), TEXT("WidgetBlueprint") }, TEXT("WBP_") },
		{ { TEXT("/Script/Engine"), TEXT("DataAsset") }, TEXT("DA_") },
		{ { TEXT("/Script/StateTreeModule"), TEXT("StateTree") }, TEXT("ST_") },
		{ { TEXT("/Script/EnhancedInput"), TEXT("InputAction") }, TEXT("IA_") },
		{ { TEXT("/Script/EnhancedInput"), TEXT("InputMappingContext") }, TEXT("IMC_") },
		{ { TEXT("/Script/Engine"), TEXT("CurveTable") }, TEXT("CT_") },
		{ { TEXT("/Script/Engine"), TEXT("CurveFloat") }, TEXT("Curve_") },
		{ { TEXT("/Script/Engine"), TEXT("SkeletalMesh") }, TEXT("SK_") },
		{ { TEXT("/Script/Engine"), TEXT("StaticMesh") }, TEXT("SM_") },
		{ { TEXT("/Script/Engine"), TEXT("Skeleton") }, TEXT("SKEL_") },
		{ { TEXT("/Script/Engine"), TEXT("AnimMontage") }, TEXT("AM_") },
		{ { TEXT("/Script/Engine"), TEXT("AnimSequence") }, TEXT("AS_") },
		{ { TEXT("/Script/Engine"), TEXT("BlendSpace") }, TEXT("BS_") },
		{ { TEXT("/Script/Engine"), TEXT("Material") }, TEXT("M_") },
		{ { TEXT("/Script/Engine"), TEXT("MaterialInstanceConstant") }, TEXT("MI_") },
		{ { TEXT("/Script/Engine"), TEXT("MaterialParameterCollection") }, TEXT("MPC_") },
		{ { TEXT("/Script/Engine"), TEXT("Texture2D") }, TEXT("T_") },
		{ { TEXT("/Script/PhysicsCore"), TEXT("PhysicalMaterial") }, TEXT("PM_") },
		{ { TEXT("/Script/Niagara"), TEXT("NiagaraSystem") }, TEXT("NS_") },
		{ { TEXT("/Script/Niagara"), TEXT("NiagaraDataChannelAsset") }, TEXT("NDC_") },
		{ { TEXT("/Script/Niagara"), TEXT("NiagaraParameterCollection") }, TEXT("NPC_") },
		{ { TEXT("/Script/LevelSequence"), TEXT("LevelSequence") }, TEXT("LS_") },
		{ { TEXT("/Script/Engine"), TEXT("SoundWave") }, TEXT("SW_") },
		{ { TEXT("/Script/MetasoundEngine"), TEXT("MetaSoundSource") }, TEXT("MS_") },
		{ { TEXT("/Script/Engine"), TEXT("SoundAttenuation") }, TEXT("ATT_") },
		{ { TEXT("/Script/Engine"), TEXT("SoundConcurrency") }, TEXT("SCON_") },
		{ { TEXT("/Script/Engine"), TEXT("SoundClass") }, TEXT("SC_") },
	};
	return Prefixes;
}

const TArray<FBFAssetPrefix>& BFAssetRules::GetBlueprintParentPrefixes()
{
	static const TArray<FBFAssetPrefix> Prefixes = {
		{ { TEXT("/Script/GameplayAbilities"), TEXT("GameplayAbility") }, TEXT("GA_") },
		{ { TEXT("/Script/GameplayAbilities"), TEXT("GameplayEffect") }, TEXT("GE_") },
		{ { TEXT("/Script/GameplayAbilities"), TEXT("GameplayCueNotify_Static") }, TEXT("GC_") },
		{ { TEXT("/Script/GameplayAbilities"), TEXT("GameplayCueNotify_Actor") }, TEXT("GC_") },
		{ { TEXT("/Script/Engine"), TEXT("CameraShakeBase") }, TEXT("CS_") },
	};
	return Prefixes;
}

bool BFAssetRules::IsCheckedPackage(FStringView PackageName)
{
	return IsProjectPackage(PackageName) || IsThirdPartyPackage(PackageName);
}

bool BFAssetRules::IsProjectPackage(FStringView PackageName)
{
	return PackageName.StartsWith(ProjectFolder, ESearchCase::IgnoreCase) && !PackageName.StartsWith(ScratchFolder, ESearchCase::IgnoreCase);
}

bool BFAssetRules::IsThirdPartyPackage(FStringView PackageName)
{
	return PackageName.StartsWith(ThirdPartyFolder, ESearchCase::IgnoreCase);
}

bool BFAssetRules::IsUntrackedFabPackage(FStringView PackageName)
{
	for (const TCHAR* Folder : UntrackedFabFolders)
	{
		if (PackageName.StartsWith(Folder, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

bool BFAssetRules::IsTemporaryPackage(FStringView PackageName)
{
	if (PackageName.StartsWith(ScratchFolder, ESearchCase::IgnoreCase))
	{
		return true;
	}
	for (const TCHAR* Folder : TemplateFolders)
	{
		if (PackageName.StartsWith(Folder, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

bool BFAssetRules::IsIgnoredReference(FStringView PackageName)
{
	return PackageName.StartsWith(ScriptFolder, ESearchCase::IgnoreCase) || PackageName.Equals(TransientPackage, ESearchCase::IgnoreCase);
}

bool BFAssetRules::IsAllowedBrokenReference(FStringView PackageName, FStringView ReferencedPackageName)
{
	for (const FBFAllowedBrokenReference& Allowed : AllowedBrokenReferences)
	{
		if (PackageName.Equals(Allowed.Package, ESearchCase::IgnoreCase) && ReferencedPackageName.Equals(Allowed.ReferencedPackage, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

FString BFAssetRules::FindRequiredPrefix(TConstArrayView<FTopLevelAssetPath> ClassLineage, TConstArrayView<FTopLevelAssetPath> NativeParentLineage)
{
	const FBFAssetPrefix* ByClass = FindNearestPrefix(ClassLineage, GetAssetPrefixes());
	if (!ByClass)
	{
		return FString();
	}

	const FTopLevelAssetPath BlueprintClass(TEXT("/Script/Engine"), TEXT("Blueprint"));
	if (ByClass->Class != BlueprintClass)
	{
		return ByClass->Prefix;
	}
	if (const FBFAssetPrefix* ByParent = FindNearestPrefix(NativeParentLineage, GetBlueprintParentPrefixes()))
	{
		return ByParent->Prefix;
	}
	return ClassLineage[0] == BlueprintClass ? ByClass->Prefix : FString();
}

bool BFAssetRules::HasRequiredPrefix(FStringView AssetName, FStringView Prefix)
{
	return Prefix.IsEmpty() || AssetName.StartsWith(Prefix, ESearchCase::CaseSensitive);
}

TArray<FTopLevelAssetPath> BFAssetRules::GetClassLineage(const IAssetRegistry& Registry, const FTopLevelAssetPath& Class)
{
	TArray<FTopLevelAssetPath> Lineage;
	if (Class.IsValid())
	{
		Lineage.Add(Class);
		Registry.GetAncestorClassNames(Class, Lineage);
	}
	return Lineage;
}

TArray<FText> BFAssetRules::CheckReferences(FStringView PackageName, TConstArrayView<FName> ReferencedPackages, TFunctionRef<bool(const FString&)> DoesPackageExist)
{
	TArray<FText> Errors;
	const bool bProjectPackage = IsProjectPackage(PackageName);
	for (const FName Reference : ReferencedPackages)
	{
		const FString ReferencedPackage = Reference.ToString();
		if (IsIgnoredReference(ReferencedPackage))
		{
			continue;
		}
		if (IsUntrackedFabPackage(ReferencedPackage))
		{
			Errors.Add(FText::Format(LOCTEXT("FabReference", "[Fab reference] It references {0}, which is in /Game/Fab or /Game/_Fab. Git does not track those folders. Move that asset and the assets it needs to /Game/_ThirdParty/<asset name>/ in the editor, or reference another asset."),
				FText::FromString(ReferencedPackage)));
		}
		else if (!bProjectPackage)
		{
			continue;
		}
		else if (IsTemporaryPackage(ReferencedPackage))
		{
			Errors.Add(FText::Format(LOCTEXT("TemporaryReference", "[Temporary reference] It references {0}, which is in Scratch or a template folder. Move that asset to its own folder in /Game/_BossFight, or reference another asset."),
				FText::FromString(ReferencedPackage)));
		}
		else if (!DoesPackageExist(ReferencedPackage) && !IsAllowedBrokenReference(PackageName, ReferencedPackage))
		{
			Errors.Add(FText::Format(LOCTEXT("BrokenReference", "[Broken reference] It references {0}, which does not exist on disk. Restore or save that asset, or clear the reference and save this asset."),
				FText::FromString(ReferencedPackage)));
		}
	}
	return Errors;
}

TArray<FText> BFAssetRules::CheckAsset(const IAssetRegistry& Registry, const FAssetData& Asset)
{
	TArray<FText> Errors;
	const FString PackageName = Asset.PackageName.ToString();

	if (IsProjectPackage(PackageName))
	{
		const FString NativeParent = FPackageName::ExportTextPathToObjectPath(Asset.GetTagValueRef<FString>(FBlueprintTags::NativeParentClassPath));
		const FString Prefix = FindRequiredPrefix(GetClassLineage(Registry, Asset.AssetClassPath), GetClassLineage(Registry, FTopLevelAssetPath(NativeParent)));
		if (!HasRequiredPrefix(Asset.AssetName.ToString(), Prefix))
		{
			Errors.Add(FText::Format(LOCTEXT("Name", "[Name] An asset of class {0} needs the prefix '{1}'. Rename the asset. The prefixes are in docs/architecture/overview.md."),
				FText::FromName(Asset.AssetClassPath.GetAssetName()), FText::FromString(Prefix)));
		}
	}

	Errors.Append(CheckReferences(PackageName, GetReferencedPackages(Registry, Asset.PackageName), [](const FString& ReferencedPackage)
	{
		return FPackageName::DoesPackageExist(ReferencedPackage);
	}));
	return Errors;
}

TArray<FText> BFAssetRules::FindUnusedExceptions(const IAssetRegistry& Registry)
{
	TArray<FText> Errors;
	for (const FBFAllowedBrokenReference& Allowed : AllowedBrokenReferences)
	{
		if (!GetReferencedPackages(Registry, Allowed.Package).Contains(FName(Allowed.ReferencedPackage)))
		{
			Errors.Add(FText::Format(LOCTEXT("UnusedException", "{0}: [Broken reference] it no longer references {1}. Remove this pair from AllowedBrokenReferences in BFAssetRules.cpp."),
				FText::FromString(Allowed.Package), FText::FromString(Allowed.ReferencedPackage)));
		}
	}
	return Errors;
}

#undef LOCTEXT_NAMESPACE
