#include "Boss/BFBossClawTrailSettings.h"

#include "Animation/Skeleton.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Materials/MaterialInterface.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#if WITH_EDITOR
EDataValidationResult UBFBossClawTrailSettings::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Inherited = Super::IsDataValid(Context);
	bool bValid = true;
	const auto Refuse = [&Context, &bValid](const FString& Reason)
	{
		Context.AddError(FText::FromString(Reason));
		bValid = false;
	};

	if (!Material)
	{
		Refuse(TEXT("The claw trail has no material."));
	}
	if (Lifetime <= 0.f)
	{
		Refuse(TEXT("The claw trail's Lifetime is not above 0."));
	}
	if (ClawSheetWidth <= 0.f)
	{
		Refuse(TEXT("The claw trail's ClawSheetWidth is not above 0."));
	}
	if (MaxStepDistance <= 0.f)
	{
		Refuse(TEXT("The claw trail's MaxStepDistance is not above 0."));
	}
	if (Attacks.Contains(nullptr))
	{
		Refuse(TEXT("The claw trail's Attacks has an empty entry."));
	}
	if (!Skeleton)
	{
		Refuse(TEXT("The claw trail has no skeleton to check its bones against."));
		return EDataValidationResult::Invalid;
	}

	const FReferenceSkeleton& Reference = Skeleton->GetReferenceSkeleton();
	const auto CheckBone = [this, &Reference, &Refuse](FName Bone, int32 Paw)
	{
		if (Reference.FindBoneIndex(Bone) == INDEX_NONE)
		{
			Refuse(FString::Printf(TEXT("The paw %d names the bone %s, which %s does not have."), Paw, *Bone.ToString(), *Skeleton->GetName()));
		}
	};
	for (int32 Index = 0; Index < Paws.Num(); ++Index)
	{
		CheckBone(Paws[Index].HitBone, Index);
		if (Paws[Index].Claws.Num() < 2)
		{
			Refuse(FString::Printf(TEXT("The paw %d has fewer than two claws, so its trail has no width."), Index));
		}
		for (const FBFBossClaw& Claw : Paws[Index].Claws)
		{
			CheckBone(Claw.Bone, Index);
		}
	}
	return bValid ? CombineDataValidationResults(Inherited, EDataValidationResult::Valid) : EDataValidationResult::Invalid;
}
#endif
