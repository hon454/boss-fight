#include "Boss/BFBossHitReaction.h"

#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "Algo/Count.h"
#include "Animation/AnimMontage.h"
#include "AnimationRuntime.h"
#include "Boss/BFAnimNotifyState_BossProjectile.h"
#include "Boss/BFAnimNotify_BossProjectile.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossHitReactionSettings.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Combat/BFBoneSweepRules.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"

namespace
{
	// A flinch smaller than both is over.
	constexpr double RestDistance = 0.05;
	constexpr double RestSpeed = 0.5;

	bool IsSelfOrAncestor(const FReferenceSkeleton& Reference, int32 Ancestor, int32 Bone)
	{
		return Ancestor != INDEX_NONE && Bone != INDEX_NONE && (Ancestor == Bone || Reference.BoneIsChildOf(Bone, Ancestor));
	}

	// The reference pose stands on bent legs, so it shows which way each joint bends.
	FBFBossHitReactionLegBones FindLegBones(const FReferenceSkeleton& Reference, const FBFBossHitReactionLeg& Leg)
	{
		FBFBossHitReactionLegBones Bones = { Reference.FindBoneIndex(Leg.UpperBone), Reference.FindBoneIndex(Leg.MiddleBone), Reference.FindBoneIndex(Leg.EndBone) };
		if (Bones.Upper != INDEX_NONE && Bones.Middle != INDEX_NONE && Bones.End != INDEX_NONE)
		{
			const auto Place = [&Reference](int32 Bone) { return FAnimationRuntime::GetComponentSpaceTransform(Reference, Reference.GetRefBonePose(), Bone); };
			const FTransform Upper = Place(Bones.Upper);
			const FVector Line = (Place(Bones.End).GetLocation() - Upper.GetLocation()).GetSafeNormal();
			const FVector Side = FVector::VectorPlaneProject(Place(Bones.Middle).GetLocation() - Upper.GetLocation(), Line);
			Bones.BendSide = Upper.InverseTransformVectorNoScale(Side).GetSafeNormal();
		}
		return Bones;
	}

	void AddProjectileBones(const UBFBossProjectileDefinition* Projectile, TArray<FName>& OutBones)
	{
		if (Projectile)
		{
			OutBones.Add(Projectile->SpawnBone);
			if (Projectile->Mouth.IsSet())
			{
				OutBones.Add(Projectile->Mouth.UpperJawBone);
				OutBones.Add(Projectile->Mouth.LowerJawBone);
			}
		}
	}
}

void FBFBossHitReaction::Configure(const UBFBossHitReactionSettings& InSettings, const USkeletalMesh& InMesh)
{
	if (Settings == &InSettings && Mesh == &InMesh)
	{
		return;
	}
	Settings = &InSettings;
	Mesh = &InMesh;
	Flinches.Reset();
	Windows.Reset();
	AttackMontage = nullptr;

	const FReferenceSkeleton& Reference = Mesh->GetRefSkeleton();
	BodyBone = Reference.FindBoneIndex(Settings->BodyBone);
	Chains.Reset();
	for (const FBFBossHitReactionChain& Source : Settings->Chains)
	{
		FChain& Chain = Chains.AddDefaulted_GetRef();
		for (const FName Bone : Source.RotatedBones)
		{
			Chain.RotatedBones.Add(Reference.FindBoneIndex(Bone));
		}
		Chain.EndBone = Reference.FindBoneIndex(Source.EndBone);
	}
	Legs.Reset();
	for (const FBFBossHitReactionLeg& Leg : Settings->Legs)
	{
		Legs.Add(FindLegBones(Reference, Leg));
	}
	for (FChain& Chain : Chains)
	{
		const int32 Root = Chain.RotatedBones.IsEmpty() ? INDEX_NONE : Chain.RotatedBones[0];
		Chain.bTrunk = Algo::CountIf(Legs, [&Reference, Root](const FBFBossHitReactionLegBones& Leg) { return IsSelfOrAncestor(Reference, Root, Leg.Upper); }) > 1;
	}
}

int32 FBFBossHitReaction::FindChain(FName Bone, int32& OutBentBones) const
{
	OutBentBones = 0;
	if (!Settings)
	{
		return INDEX_NONE;
	}
	const FReferenceSkeleton& Reference = Mesh->GetRefSkeleton();
	for (int32 Index = Reference.FindBoneIndex(Bone); Index != INDEX_NONE; Index = Reference.GetParentIndex(Index))
	{
		const FName Name = Reference.GetBoneName(Index);
		for (int32 ChainIndex = 0; ChainIndex < Settings->Chains.Num(); ++ChainIndex)
		{
			const FBFBossHitReactionChain& Chain = Settings->Chains[ChainIndex];
			const int32 Bent = Chain.RotatedBones.Find(Name);
			if (Bent != INDEX_NONE || Name == Chain.EndBone || Chain.HitBones.Contains(Name))
			{
				OutBentBones = Bent != INDEX_NONE ? Bent + 1 : Chain.RotatedBones.Num();
				return ChainIndex;
			}
		}
	}
	return INDEX_NONE;
}

bool FBFBossHitReaction::AddHit(const FBFBossHitReactionHit& Hit)
{
	int32 BentBones = 0;
	const int32 ChainIndex = bLettingGo ? INDEX_NONE : FindChain(Hit.Bone, BentBones);
	if (ChainIndex == INDEX_NONE)
	{
		return false;
	}
	const FBFBossHitReactionChain& Chain = Settings->Chains[ChainIndex];
	FFlinch& Flinch = Flinches.AddDefaulted_GetRef();
	Flinch.Distance = Chain.GetDistance(Hit.Weight) * Settings->StrengthScale;
	Flinch.Chain = ChainIndex;
	Flinch.BentBones = BentBones;
	Flinch.Direction = BFBossHitReactionRules::PushDirection(Hit.AttackerLocation, Hit.ImpactPoint, Hit.ImpactNormal, Chain.UpwardBias);
	Flinch.Spring.Velocity = Flinch.Direction * BFBossHitReactionRules::KickSpeed(Flinch.Distance, Settings->SpringFrequency, Settings->SpringDampingRatio);
	return true;
}

void FBFBossHitReaction::AddWindow(const FFloatInterval& Seconds, TConstArrayView<FName> StillBones)
{
	const FReferenceSkeleton& Reference = Mesh->GetRefSkeleton();
	FBFBossHitReactionWindow& Window = Windows.AddDefaulted_GetRef();
	Window.Seconds = Seconds;
	Window.StillChains.Init(false, Chains.Num());
	for (const FName Name : StillBones)
	{
		const USkeletalMeshSocket* Socket = Mesh->FindSocket(Name);
		const int32 Bone = Reference.FindBoneIndex(Socket ? Socket->BoneName : Name);
		Window.bStillBody |= IsSelfOrAncestor(Reference, BodyBone, Bone);
		for (int32 ChainIndex = 0; ChainIndex < Chains.Num(); ++ChainIndex)
		{
			if (Chains[ChainIndex].RotatedBones.ContainsByPredicate([&Reference, Bone](int32 Rotated) { return IsSelfOrAncestor(Reference, Rotated, Bone); }))
			{
				Window.StillChains[ChainIndex] = true;
			}
		}
	}
	for (int32 ChainIndex = 0; ChainIndex < Chains.Num(); ++ChainIndex)
	{
		Window.StillChains[ChainIndex] = Window.StillChains[ChainIndex] || (Window.bStillBody && Chains[ChainIndex].bTrunk);
	}
}

void FBFBossHitReaction::SetAttack(const UBFBossAttackDefinition& Attack)
{
	Windows.Reset();
	AttackMontage = Attack.Montage;
	if (!Settings || !AttackMontage)
	{
		return;
	}

	TArray<FFloatInterval> HitWindows;
	TArray<FName> Bones;
	for (const FAnimNotifyEvent& Notify : AttackMontage->Notifies)
	{
		const FFloatInterval Seconds(Notify.GetTriggerTime(), Notify.GetEndTriggerTime());
		Bones.Reset();
		if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<UBFAnimNotifyState_HitWindow>())
		{
			HitWindows.Add(Seconds);
		}
		else if (const UBFAnimNotifyState_BossProjectile* Stream = Cast<UBFAnimNotifyState_BossProjectile>(Notify.NotifyStateClass))
		{
			AddProjectileBones(Stream->Projectile, Bones);
			AddWindow(Seconds, Bones);
		}
		else if (const UBFAnimNotify_BossProjectile* Shot = Cast<UBFAnimNotify_BossProjectile>(Notify.Notify))
		{
			AddProjectileBones(Shot->Projectile, Bones);
			AddWindow(Seconds, Bones);
		}
	}

	HitWindows.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
	for (int32 Index = 0; Index < HitWindows.Num(); ++Index)
	{
		Bones.Reset();
		for (const FBFBoneSweepShape& Shape : BFBoneSweepRules::SelectWindowShapes(Attack.Shapes, Attack.WindowShapes, Index))
		{
			Bones.Add(Shape.Bone);
			if (Shape.IsCapsule())
			{
				Bones.Add(Shape.EndBone);
			}
		}
		AddWindow(HitWindows[Index], Bones);
	}
}

void FBFBossHitReaction::LetGo()
{
	bLettingGo = true;
}

void FBFBossHitReaction::Reset()
{
	Flinches.Reset();
	Windows.Reset();
	AttackMontage = nullptr;
	bLettingGo = false;
	LetGoWeight = 1.0;
	BodyWeight = 1.0;
	for (FChain& Chain : Chains)
	{
		Chain.Weight = 1.0;
	}
}

void FBFBossHitReaction::StepWeights(double DeltaSeconds, const TOptional<FBFBossHitReactionMoment>& Moment)
{
	const double FadeSeconds = Settings->AttackFadeSeconds;
	TArray<double, TInlineAllocator<16>> Targets;
	Targets.Init(1.0, Chains.Num());
	double BodyTarget = 1.0;
	if (Moment)
	{
		for (const FBFBossHitReactionWindow& Window : Windows)
		{
			double Weight = BFBossHitReactionRules::WindowWeight(Moment->Start, Moment->Position, Moment->NextMove, Window.Seconds, FadeSeconds * Moment->Rate);
			if (Moment->BeforeJump)
			{
				// Nothing after this stretch plays, so no fade and no next move.
				Weight = FMath::Min(Weight, BFBossHitReactionRules::WindowWeight(Moment->BeforeJump->Min, Moment->BeforeJump->Max, 0.0, Window.Seconds, 0.0));
			}
			for (int32 ChainIndex = 0; ChainIndex < Chains.Num(); ++ChainIndex)
			{
				Targets[ChainIndex] = Window.StillChains[ChainIndex] ? FMath::Min(Targets[ChainIndex], Weight) : Targets[ChainIndex];
			}
			BodyTarget = Window.bStillBody ? FMath::Min(BodyTarget, Weight) : BodyTarget;
		}
	}
	for (int32 ChainIndex = 0; ChainIndex < Chains.Num(); ++ChainIndex)
	{
		Chains[ChainIndex].Weight = BFBossHitReactionRules::StepWeight(Chains[ChainIndex].Weight, Targets[ChainIndex], DeltaSeconds, FadeSeconds);
	}
	BodyWeight = BFBossHitReactionRules::StepWeight(BodyWeight, BodyTarget, DeltaSeconds, FadeSeconds);

	if (bLettingGo)
	{
		LetGoWeight = FadeSeconds > 0.0 ? FMath::Max(0.0, LetGoWeight - DeltaSeconds / FadeSeconds) : 0.0;
		if (LetGoWeight <= 0.0)
		{
			Flinches.Reset();
		}
	}
}

void FBFBossHitReaction::Update(double DeltaSeconds, const TOptional<FBFBossHitReactionMoment>& Moment, FBFBossHitReactionPose& OutPose)
{
	OutPose.Bends.Reset();
	OutPose.Moves.Reset();
	OutPose.BodyOffset = FVector::ZeroVector;
	if (Settings)
	{
		StepWeights(DeltaSeconds, Moment);
	}
	for (FFlinch& Flinch : Flinches)
	{
		BFBossHitReactionRules::StepSpring(Flinch.Spring, DeltaSeconds, Settings->SpringFrequency, Settings->SpringDampingRatio);
	}
	Flinches.RemoveAll([](const FFlinch& Flinch) { return Flinch.Spring.Position.Size() < RestDistance && Flinch.Spring.Velocity.Size() < RestSpeed; });
	OutPose.bReacting = IsReacting();
	if (!OutPose.bReacting)
	{
		return;
	}
	OutPose.BodyBone = BodyBone;
	OutPose.Legs = Legs;

	TArray<FVector, TInlineAllocator<16>> Sums;
	Sums.Init(FVector::ZeroVector, Chains.Num());
	// How many whole hits push each chain at once.
	TArray<double, TInlineAllocator<16>> Hits;
	Hits.Init(0.0, Chains.Num());
	for (const FFlinch& Flinch : Flinches)
	{
		Sums[Flinch.Chain] += Flinch.Spring.Position;
		Hits[Flinch.Chain] += Flinch.Distance > 0.0 ? Flinch.Spring.Position.Size() / Flinch.Distance : 0.0;
	}
	for (const FFlinch& Flinch : Flinches)
	{
		const FBFBossHitReactionChain& Values = Settings->Chains[Flinch.Chain];
		const FChain& Chain = Chains[Flinch.Chain];
		const double Limit = Values.MediumDistance * Settings->StrengthScale * Settings->MaxStackedHits;
		const FVector Push = Flinch.Spring.Position * (LetGoWeight * BFBossHitReactionRules::StackScale(Sums[Flinch.Chain].Size(), Limit));

		// The body sinks with the push and rises with the swing back.
		OutPose.BodyOffset += BodyWeight * (Push * Values.BodyShare - FVector::UpVector * ((Push | Flinch.Direction) * Values.BodySag));

		FBFBossHitReactionBend& Bend = OutPose.Bends.AddDefaulted_GetRef();
		Bend.Bones.Append(Chain.RotatedBones.GetData(), Flinch.BentBones);
		Bend.EndBone = Flinch.BentBones < Chain.RotatedBones.Num() ? Chain.RotatedBones[Flinch.BentBones] : Chain.EndBone;
		Bend.Push = Push * Chain.Weight;
		Bend.FullDistance = Flinch.Distance;
		Bend.MaxAngleRadians = FMath::DegreesToRadians(Values.MaxAnglePerBone) * BFBossHitReactionRules::StackScale(Hits[Flinch.Chain], Settings->MaxStackedHits);
	}
}
