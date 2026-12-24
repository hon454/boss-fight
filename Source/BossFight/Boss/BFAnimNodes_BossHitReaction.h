#pragma once

#include "BoneControllers/AnimNode_SkeletalControlBase.h"
#include "BFAnimNodes_BossHitReaction.generated.h"

struct FBFBossHitReactionPose;

// Bends the struck parts over the incoming pose. The pose comes from UBFBossAnimInstance.
USTRUCT(BlueprintInternalUseOnly)
struct BOSSFIGHT_API FBFAnimNode_BossFlinch : public FAnimNode_SkeletalControlBase
{
	GENERATED_BODY()

public:
	virtual bool HasPreUpdate() const override { return true; }
	virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;

protected:
	virtual void EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms) override;
	virtual bool IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones) override;

private:
	FBFBossHitReactionPose* Pose = nullptr;
};

// Puts the ends of the legs back where they were before the flinch, so planted feet do not slide. Stands right after the flinch node.
USTRUCT(BlueprintInternalUseOnly)
struct BOSSFIGHT_API FBFAnimNode_BossHoldFeet : public FAnimNode_SkeletalControlBase
{
	GENERATED_BODY()

public:
	virtual bool HasPreUpdate() const override { return true; }
	virtual void PreUpdate(const UAnimInstance* InAnimInstance) override;

protected:
	virtual void EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms) override;
	virtual bool IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones) override;

private:
	FBFBossHitReactionPose* Pose = nullptr;
};
