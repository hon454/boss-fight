#include "Boss/BFAnimNodes_BossHitReaction.h"

#include "Animation/AnimInstanceProxy.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossHitReaction.h"
#include "TwoBoneIK.h"

namespace
{
	FCompactPoseBoneIndex ToPoseBone(const FBoneContainer& Bones, int32 MeshBone)
	{
		return MeshBone == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshBone));
	}

	FBFBossHitReactionPose* FindReactionPose(const UAnimInstance* AnimInstance)
	{
		UBFBossAnimInstance* Boss = const_cast<UBFBossAnimInstance*>(Cast<UBFBossAnimInstance>(AnimInstance));
		return Boss ? &Boss->GetHitReactionPose() : nullptr;
	}

	struct FBFFlinchTurn
	{
		int32 MeshBone = INDEX_NONE;
		FCompactPoseBoneIndex PoseBone = FCompactPoseBoneIndex(INDEX_NONE);
		FQuat Rotation = FQuat::Identity;
		FTransform Move = FTransform::Identity;
	};
}

void FBFAnimNode_BossFlinch::PreUpdate(const UAnimInstance* InAnimInstance)
{
	Pose = FindReactionPose(InAnimInstance);
}

bool FBFAnimNode_BossFlinch::IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones)
{
	return Pose && Pose->bReacting;
}

void FBFAnimNode_BossFlinch::EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms)
{
	const FBoneContainer& Bones = Output.Pose.GetPose().GetBoneContainer();
	const auto Incoming = [&Output](FCompactPoseBoneIndex Bone) { return Output.Pose.GetComponentSpaceTransform(Bone); };

	Pose->Moves.Reset();
	Pose->IncomingLegs.Reset();
	for (const FBFBossHitReactionLegBones& Leg : Pose->Legs)
	{
		for (const int32 MeshBone : { Leg.Upper, Leg.Middle, Leg.End })
		{
			const FCompactPoseBoneIndex Bone = ToPoseBone(Bones, MeshBone);
			Pose->IncomingLegs.Add(Bone.IsValid() ? Incoming(Bone) : FTransform::Identity);
		}
	}

	TArray<FBFFlinchTurn, TInlineAllocator<32>> Turns;
	const auto FindOrAddTurn = [&Turns, &Bones](int32 MeshBone) -> FBFFlinchTurn*
	{
		if (FBFFlinchTurn* Found = Turns.FindByPredicate([MeshBone](const FBFFlinchTurn& Turn) { return Turn.MeshBone == MeshBone; }))
		{
			return Found;
		}
		const FCompactPoseBoneIndex PoseBone = ToPoseBone(Bones, MeshBone);
		return PoseBone.IsValid() ? &Turns.Add_GetRef({ MeshBone, PoseBone }) : nullptr;
	};

	FindOrAddTurn(Pose->BodyBone);
	for (const FBFBossHitReactionBend& Bend : Pose->Bends)
	{
		const FCompactPoseBoneIndex End = ToPoseBone(Bones, Bend.EndBone);
		if (!End.IsValid() || Bend.Push.IsNearlyZero())
		{
			continue;
		}
		const FVector EndLocation = Incoming(End).GetLocation();
		const FVector Share = Bend.Push / Bend.Bones.Num();
		for (const int32 MeshBone : Bend.Bones)
		{
			if (FBFFlinchTurn* Turn = FindOrAddTurn(MeshBone))
			{
				Turn->Rotation = BFBossHitReactionRules::PushRotation(Incoming(Turn->PoseBone).GetLocation(), EndLocation, Share, Bend.FullDistance / Bend.Bones.Num(), Bend.MaxAngleRadians) * Turn->Rotation;
			}
		}
	}

	// Parents come first, so each bone finds the finished move of the one above it.
	Turns.Sort([](const FBFFlinchTurn& A, const FBFFlinchTurn& B) { return A.PoseBone.GetInt() < B.PoseBone.GetInt(); });
	const auto FindTurnAt = [&Turns, &Bones](FCompactPoseBoneIndex Bone) -> const FBFFlinchTurn*
	{
		for (; Bone.IsValid(); Bone = Bones.GetParentBoneIndex(Bone))
		{
			if (const FBFFlinchTurn* Turn = Turns.FindByPredicate([Bone](const FBFFlinchTurn& Other) { return Other.PoseBone == Bone; }))
			{
				return Turn;
			}
		}
		return nullptr;
	};
	for (int32 Index = 0; Index < Turns.Num(); ++Index)
	{
		FBFFlinchTurn& Turn = Turns[Index];
		if (const FBFFlinchTurn* ParentTurn = FindTurnAt(Bones.GetParentBoneIndex(Turn.PoseBone)))
		{
			Turn.Move = ParentTurn->Move;
		}
		if (Turn.MeshBone == Pose->BodyBone)
		{
			Turn.Move.AddToTranslation(Pose->BodyOffset);
		}
		const FVector Pivot = Turn.Move.TransformPosition(Incoming(Turn.PoseBone).GetLocation());
		Turn.Move *= FTransform(Turn.Rotation, Pivot - Turn.Rotation.RotateVector(Pivot));
	}

	// The feet stay, so a leg that is nearly straight in the clip holds the body back.
	TArray<BFBossHitReactionRules::FBFLegReach, TInlineAllocator<4>> Legs;
	double LargestHipShift = 0.0;
	for (int32 LegIndex = 0; LegIndex < Pose->Legs.Num(); ++LegIndex)
	{
		const FTransform* const Leg = &Pose->IncomingLegs[LegIndex * 3];
		const FBFFlinchTurn* Turn = FindTurnAt(ToPoseBone(Bones, Pose->Legs[LegIndex].Upper));
		const FVector Hip = Leg[0].GetLocation();
		const FVector Knee = Leg[1].GetLocation();
		const FVector Foot = Leg[2].GetLocation();
		const FVector FlinchedHip = Turn ? Turn->Move.TransformPosition(Hip) : Hip;
		LargestHipShift = FMath::Max(LargestHipShift, FVector::Dist(Hip, FlinchedHip));
		Legs.Add({ FlinchedHip, Foot, FVector::Dist(Hip, Knee), FVector::Dist(Knee, Foot), FVector::Dist(Hip, Foot) });
	}
	const FVector Correction = BFBossHitReactionRules::ReachCorrection(Legs, LargestHipShift);
	for (FBFFlinchTurn& Turn : Turns)
	{
		Turn.Move.AddToTranslation(Correction);
		Pose->Moves.Add({ Turn.MeshBone, Turn.Move });
		OutBoneTransforms.Add(FBoneTransform(Turn.PoseBone, Incoming(Turn.PoseBone) * Turn.Move));
	}
}

void FBFAnimNode_BossHoldFeet::PreUpdate(const UAnimInstance* InAnimInstance)
{
	Pose = FindReactionPose(InAnimInstance);
}

bool FBFAnimNode_BossHoldFeet::IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones)
{
	return Pose && Pose->bReacting;
}

void FBFAnimNode_BossHoldFeet::EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output, TArray<FBoneTransform>& OutBoneTransforms)
{
	if (Pose->IncomingLegs.Num() != Pose->Legs.Num() * 3)
	{
		return;
	}
	const FBoneContainer& Bones = Output.Pose.GetPose().GetBoneContainer();
	for (int32 LegIndex = 0; LegIndex < Pose->Legs.Num(); ++LegIndex)
	{
		const FBFBossHitReactionLegBones& Leg = Pose->Legs[LegIndex];
		const int32 MeshBones[] = { Leg.Upper, Leg.Middle, Leg.End };
		const FCompactPoseBoneIndex PoseBones[] = { ToPoseBone(Bones, Leg.Upper), ToPoseBone(Bones, Leg.Middle), ToPoseBone(Bones, Leg.End) };
		if (!PoseBones[0].IsValid() || !PoseBones[1].IsValid() || !PoseBones[2].IsValid())
		{
			continue;
		}
		const FTransform* const Incoming = &Pose->IncomingLegs[LegIndex * 3];
		FTransform Solved[] = { Output.Pose.GetComponentSpaceTransform(PoseBones[0]), Output.Pose.GetComponentSpaceTransform(PoseBones[1]), Output.Pose.GetComponentSpaceTransform(PoseBones[2]) };
		const FVector Foot = Incoming[2].GetLocation();
		const FVector KneeAim = BFBossHitReactionRules::KneeAim({ Incoming[0].GetLocation(), Incoming[1].GetLocation(), Foot }, { Solved[0].GetLocation(), Solved[1].GetLocation(), Foot },
			Incoming[0].TransformVectorNoScale(Leg.BendSide));
		AnimationCore::SolveTwoBoneIK(Solved[0], Solved[1], Solved[2], KneeAim, Foot, false, 1.0, 1.0);
		Solved[2].SetRotation(Incoming[2].GetRotation());
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Solved); ++Index)
		{
			OutBoneTransforms.Add(FBoneTransform(PoseBones[Index], Solved[Index]));
			const int32 MeshBone = MeshBones[Index];
			FBFBossHitReactionMove* Move = Pose->Moves.FindByPredicate([MeshBone](const FBFBossHitReactionMove& Other) { return Other.Bone == MeshBone; });
			(Move ? *Move : Pose->Moves.Add_GetRef({ MeshBone })).Move = Incoming[Index].Inverse() * Solved[Index];
		}
	}
	OutBoneTransforms.Sort(FCompareBoneTransformIndex());
}
