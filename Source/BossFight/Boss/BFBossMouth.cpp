#include "Boss/BFBossMouth.h"

#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAsset.h"

namespace BFBossMouthRules
{
	FVector GapDirection(const FVector& UpperDirection, const FQuat& JawOpening, float Lean)
	{
		const FVector Upper = UpperDirection.GetSafeNormal();
		const FQuat Part = FQuat::Slerp(FQuat::Identity, JawOpening, FMath::Clamp(Lean, 0.f, 1.f));
		const FVector Gap = Part.RotateVector(Upper).GetSafeNormal();
		return Gap.IsZero() ? Upper : Gap;
	}
}

namespace BFBossMouth
{
	namespace
	{
		bool Measure(const USkeletalMeshComponent& Mesh, const FBFBossMouth& Mouth, const FQuat* FixedOpeningInUpper, FVector& OutGap, FVector& OutUpper)
		{
			const USkinnedAsset* Asset = Mesh.GetSkinnedAsset();
			const int32 UpperIndex = Mesh.GetBoneIndex(Mouth.UpperJawBone);
			const int32 LowerIndex = Mesh.GetBoneIndex(Mouth.LowerJawBone);
			if (!Asset || !Mouth.IsSet() || UpperIndex == INDEX_NONE || LowerIndex == INDEX_NONE)
			{
				return false;
			}
			FVector Tip = FVector::ZeroVector;
			for (const FName& Bone : Mouth.UpperTipBones)
			{
				if (Mesh.GetBoneIndex(Bone) == INDEX_NONE)
				{
					return false;
				}
				Tip += Mesh.GetBoneLocation(Bone);
			}
			Tip /= Mouth.UpperTipBones.Num();

			const FTransform Upper = Mesh.GetBoneTransform(UpperIndex);
			const FTransform Lower = Mesh.GetBoneTransform(LowerIndex);
			// The lower jaw's turn in the upper jaw's space, measured from where it sits in the reference pose.
			const FReferenceSkeleton& Reference = Asset->GetRefSkeleton();
			const FQuat ReferenceUpper = FAnimationRuntime::GetComponentSpaceTransformRefPose(Reference, UpperIndex).GetRotation();
			const FQuat ReferenceLower = FAnimationRuntime::GetComponentSpaceTransformRefPose(Reference, LowerIndex).GetRotation();
			const FQuat ReferenceInUpper = ReferenceUpper.Inverse() * ReferenceLower;
			const FQuat CurrentInUpper = Upper.GetRotation().Inverse() * Lower.GetRotation();
			const FQuat OpeningInUpper = FixedOpeningInUpper ? *FixedOpeningInUpper : CurrentInUpper * ReferenceInUpper.Inverse();
			const FQuat Opening = Upper.GetRotation() * OpeningInUpper * Upper.GetRotation().Inverse();

			OutUpper = (Tip - Upper.GetLocation()).GetSafeNormal();
			if (OutUpper.IsZero())
			{
				return false;
			}
			OutGap = BFBossMouthRules::GapDirection(OutUpper, Opening, Mouth.Lean);
			return true;
		}
	}

	bool Directions(const USkeletalMeshComponent& Mesh, const FBFBossMouth& Mouth, FVector& OutGap, FVector& OutUpper)
	{
		return Measure(Mesh, Mouth, nullptr, OutGap, OutUpper);
	}

	bool DirectionsAtOpening(const USkeletalMeshComponent& Mesh, const FBFBossMouth& Mouth, const FQuat& OpeningInUpper, FVector& OutGap, FVector& OutUpper)
	{
		return Measure(Mesh, Mouth, &OpeningInUpper, OutGap, OutUpper);
	}
}
