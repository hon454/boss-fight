#include "Boss/BFBossHitReactionSettings.h"

#include "Animation/Skeleton.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#if WITH_EDITOR
EDataValidationResult UBFBossHitReactionSettings::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Inherited = Super::IsDataValid(Context);
	bool bValid = true;
	const auto Refuse = [&Context, &bValid](const FString& Reason)
	{
		Context.AddError(FText::FromString(Reason));
		bValid = false;
	};
	if (!Skeleton)
	{
		Refuse(TEXT("The hit reaction has no skeleton to check its bones against."));
		return EDataValidationResult::Invalid;
	}

	const FReferenceSkeleton& Reference = Skeleton->GetReferenceSkeleton();
	const auto CheckBone = [this, &Reference, &Refuse](FName Bone, const FString& Place)
	{
		if (Reference.FindBoneIndex(Bone) == INDEX_NONE)
		{
			Refuse(FString::Printf(TEXT("%s names the bone %s, which %s does not have."), *Place, *Bone.ToString(), *Skeleton->GetName()));
		}
	};
	CheckBone(BodyBone, TEXT("BodyBone"));
	for (const FBFBossHitReactionChain& Chain : Chains)
	{
		const FString Place = FString::Printf(TEXT("The chain %s"), *Chain.Name.ToString());
		if (Chain.RotatedBones.IsEmpty())
		{
			Refuse(Place + TEXT(" rotates no bone."));
		}
		for (const FName Bone : Chain.RotatedBones)
		{
			CheckBone(Bone, Place);
		}
		CheckBone(Chain.EndBone, Place);
		for (const FName Bone : Chain.HitBones)
		{
			CheckBone(Bone, Place);
		}
	}
	for (int32 Index = 0; Index < Legs.Num(); ++Index)
	{
		const FString Place = FString::Printf(TEXT("The leg %d"), Index);
		CheckBone(Legs[Index].UpperBone, Place);
		CheckBone(Legs[Index].MiddleBone, Place);
		CheckBone(Legs[Index].EndBone, Place);
	}
	return bValid ? CombineDataValidationResults(Inherited, EDataValidationResult::Valid) : EDataValidationResult::Invalid;
}
#endif
