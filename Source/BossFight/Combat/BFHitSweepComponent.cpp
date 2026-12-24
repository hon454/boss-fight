#include "Combat/BFHitSweepComponent.h"

#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "BossFight.h"
#include "Combat/BFCollisionChannels.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

UBFHitSweepComponent::UBFHitSweepComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBFHitSweepComponent::SetWeapon(USkeletalMeshComponent* InWeaponMesh, const FBFWeaponSweepShape& InShape)
{
	UnbindPoseMesh();
	BodyMesh = nullptr;
	BoneShapes.Reset();
	DefaultBoneShapes.Reset();
	WindowBoneShapes.Reset();
	WeaponMesh = InWeaponMesh;
	Shape = InShape;
	WeaponBoneChain.Reset();
	PreviousSample.Reset();

	BoundPoseMesh = GetPoseMesh();
	if (!BoundPoseMesh)
	{
		return;
	}
	PoseFinalizedHandle = BoundPoseMesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::OnPoseFinalized));

	const USkeletalMesh* MeshAsset = BoundPoseMesh->GetSkeletalMeshAsset();
	if (!MeshAsset)
	{
		return;
	}
	const FReferenceSkeleton& RefSkeleton = MeshAsset->GetRefSkeleton();
	for (int32 Bone = RefSkeleton.FindBoneIndex(BoundPoseMesh->GetSocketBoneName(WeaponMesh->GetAttachSocketName())); Bone != INDEX_NONE; Bone = RefSkeleton.GetParentIndex(Bone))
	{
		WeaponBoneChain.Insert(Bone, 0);
	}
}

void UBFHitSweepComponent::SetBoneShapes(USkeletalMeshComponent* InBodyMesh, TConstArrayView<FBFBoneSweepShape> InShapes, TConstArrayView<FBFBoneSweepShapeList> InWindowShapes,
	const FBFShockwave& InShockwave)
{
	UnbindPoseMesh();
	WeaponMesh = nullptr;
	WeaponBoneChain.Reset();
	BodyMesh = InBodyMesh;
	DefaultBoneShapes = InShapes;
	WindowBoneShapes = InWindowShapes;
	WindowShapeBaseSerial = HitWindowSerial;
	Shockwave = InShockwave;
	ApplyBoneShapes(DefaultBoneShapes);
	BindPoseMesh();
}

void UBFHitSweepComponent::ApplyBoneShapes(TConstArrayView<FBFBoneSweepShape> InShapes)
{
	PreviousSample.Reset();
	BoneShapes.Reset();
	BoneShapeIndices.Reset();
	BoneShapeEndIndices.Reset();
	BoneShapeChain.Reset();

	const USkeletalMesh* MeshAsset = BodyMesh ? BodyMesh->GetSkeletalMeshAsset() : nullptr;
	if (!MeshAsset)
	{
		return;
	}
	const FReferenceSkeleton& RefSkeleton = MeshAsset->GetRefSkeleton();
	TSet<int32> Needed;
	for (const FBFBoneSweepShape& BoneShape : InShapes)
	{
		const int32 Start = RefSkeleton.FindBoneIndex(BoneShape.Bone);
		const int32 End = BoneShape.IsCapsule() ? RefSkeleton.FindBoneIndex(BoneShape.EndBone) : Start;
		if (Start == INDEX_NONE || End == INDEX_NONE)
		{
			// A shape on a missing bone would sweep from the world origin, so it is left out.
			UE_LOG(LogBossFight, Warning, TEXT("BFHitSweep bone shape skipped bone=%s(%d) end=%s(%d) mesh=%s"), *BoneShape.Bone.ToString(), Start, *BoneShape.EndBone.ToString(), End, *GetNameSafe(MeshAsset));
			continue;
		}
		BoneShapes.Add(BoneShape);
		BoneShapeIndices.Add(Start);
		BoneShapeEndIndices.Add(End);
		for (const int32 Leaf : { Start, End })
		{
			for (int32 Bone = Leaf; Bone != INDEX_NONE && !Needed.Contains(Bone); Bone = RefSkeleton.GetParentIndex(Bone))
			{
				Needed.Add(Bone);
			}
		}
		UE_LOG(LogBossFight, Log, TEXT("BFHitSweep bone shape bone=%s(%d) end=%s(%d) radius=%.1f"), *BoneShape.Bone.ToString(), Start, *BoneShape.EndBone.ToString(), End, BoneShape.Radius);
	}
	BoneShapeChain = Needed.Array();
	BoneShapeChain.Sort();
}

void UBFHitSweepComponent::BindPoseMesh()
{
	BoundPoseMesh = GetPoseMesh();
	if (BoundPoseMesh)
	{
		PoseFinalizedHandle = BoundPoseMesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::OnPoseFinalized));
	}
}

void UBFHitSweepComponent::SetSubdivision(float InSubdivisionDistance, int32 InMaxSubdivisions)
{
	SubdivisionDistance = InSubdivisionDistance;
	MaxSubdivisions = InMaxSubdivisions;
}

void UBFHitSweepComponent::BeginHitWindow(const UAnimMontage* Montage, float WindowStart, float WindowEnd)
{
	HitActors.Reset();
	ShockwavePlace.Reset();
	LastHitWindowSweeps.Reset();
	++HitWindowSerial;
	if (IsBoneMode() && !WindowBoneShapes.IsEmpty())
	{
		const int32 WindowIndex = HitWindowSerial - WindowShapeBaseSerial - 1;
		UE_LOG(LogBossFight, Log, TEXT("BFHitSweep window shapes window_index=%d serial=%d"), WindowIndex, HitWindowSerial);
		ApplyBoneShapes(BFBoneSweepRules::SelectWindowShapes(DefaultBoneShapes, WindowBoneShapes, WindowIndex));
	}
	FWindow Window;
	Window.Montage = Montage;
	Window.Start = WindowStart;
	Window.End = WindowEnd;
	ActiveWindow = Window;

	const TOptional<FSample> Sample = TakeSample();
	const FVector Tip = Sample ? Sample->Weapon.TransformPosition(Shape.End) : FVector::ZeroVector;
	const FVector ComponentTip = WeaponMesh ? WeaponMesh->GetComponentTransform().TransformPosition(Shape.End) : FVector::ZeroVector;
	UE_LOG(LogBossFight, Log, TEXT("BFHitSweep window begin montage=%s window=%.3f-%.3f serial=%d position=%.4f frame=%llu time=%.4f socket_tip=%s component_tip=%s"),
		*GetNameSafe(Montage), WindowStart, WindowEnd, HitWindowSerial, Sample ? Sample->Position : -1.f, GFrameCounter, GetWorld()->GetTimeSeconds(), *Tip.ToCompactString(), *ComponentTip.ToCompactString());
}

void UBFHitSweepComponent::EndHitWindow(const UAnimMontage* Montage, float WindowStart)
{
	if (!ActiveWindow || ActiveWindow->Montage.Get() != Montage || !FMath::IsNearlyEqual(ActiveWindow->Start, WindowStart))
	{
		return;
	}
	ActiveWindow.Reset();
	UE_LOG(LogBossFight, Log, TEXT("BFHitSweep window end montage=%s sweeps=%d hits=%d frame=%llu time=%.4f"), *GetNameSafe(Montage), LastHitWindowSweeps.Num(), HitActors.Num(), GFrameCounter, GetWorld()->GetTimeSeconds());
}

void UBFHitSweepComponent::StopHitWindow()
{
	if (ActiveWindow)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFHitSweep window stop montage=%s sweeps=%d hits=%d frame=%llu time=%.4f"), *GetNameSafe(ActiveWindow->Montage.Get()), LastHitWindowSweeps.Num(), HitActors.Num(), GFrameCounter, GetWorld()->GetTimeSeconds());
	}
	ActiveWindow.Reset();
	HitActors.Reset();
}

void UBFHitSweepComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindPoseMesh();
	Super::EndPlay(EndPlayReason);
}

void UBFHitSweepComponent::UnbindPoseMesh()
{
	if (BoundPoseMesh && PoseFinalizedHandle.IsValid())
	{
		BoundPoseMesh->UnregisterOnBoneTransformsFinalizedDelegate(PoseFinalizedHandle);
	}
	PoseFinalizedHandle.Reset();
	BoundPoseMesh = nullptr;
}

USkeletalMeshComponent* UBFHitSweepComponent::GetPoseMesh() const
{
	if (BodyMesh)
	{
		return BodyMesh;
	}
	return WeaponMesh ? Cast<USkeletalMeshComponent>(WeaponMesh->GetAttachParent()) : nullptr;
}

TOptional<UBFHitSweepComponent::FSample> UBFHitSweepComponent::TakeSample() const
{
	const USkeletalMeshComponent* PoseMesh = GetPoseMesh();
	const UAnimInstance* AnimInstance = PoseMesh ? PoseMesh->GetAnimInstance() : nullptr;
	if (!AnimInstance)
	{
		return TOptional<FSample>();
	}

	FSample Sample;
	if (const FAnimMontageInstance* MontageInstance = AnimInstance->GetActiveMontageInstance())
	{
		Sample.Montage = MontageInstance->Montage.Get();
		Sample.Position = MontageInstance->GetPosition();
	}
	Sample.Weapon = WeaponMesh ? WeaponMesh->GetRelativeTransform() * PoseMesh->GetSocketTransform(WeaponMesh->GetAttachSocketName()) : FTransform::Identity;
	Sample.Mesh = PoseMesh->GetComponentTransform();
	if (IsBoneMode())
	{
		Sample.Segments = GetBoneSegments([PoseMesh](int32 MeshBone) { return PoseMesh->GetBoneTransform(MeshBone); });
	}
	return Sample;
}

TOptional<FTransform> UBFHitSweepComponent::SampleClipBoneTransform(const UAnimMontage& Montage, float Position) const
{
	const USkeletalMeshComponent* PoseMesh = GetPoseMesh();
	const USkeletalMesh* MeshAsset = PoseMesh ? PoseMesh->GetSkeletalMeshAsset() : nullptr;
	if (WeaponBoneChain.IsEmpty() || Montage.SlotAnimTracks.IsEmpty() || !MeshAsset)
	{
		return TOptional<FTransform>();
	}
	const FAnimSegment* Segment = Montage.SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(Position);
	const UAnimSequence* Sequence = Segment ? Cast<UAnimSequence>(Segment->GetAnimReference()) : nullptr;
	USkeleton* Skeleton = Sequence ? Sequence->GetSkeleton() : nullptr;
	if (!Skeleton)
	{
		return TOptional<FTransform>();
	}

	const FReferenceSkeleton& RefSkeleton = MeshAsset->GetRefSkeleton();
	const FAnimExtractContext Context(static_cast<double>(Segment->ConvertTrackPosToAnimPos(Position)));
	const bool bRootLocked = Montage.HasRootMotion();
	FTransform ComponentSpace = FTransform::Identity;
	for (const int32 MeshBone : WeaponBoneChain)
	{
		FTransform Local = RefSkeleton.GetRefBonePose()[MeshBone];
		const int32 SkeletonBone = Skeleton->GetSkeletonBoneIndexFromMeshBoneIndex(MeshAsset, MeshBone);
		if (SkeletonBone != INDEX_NONE && !(bRootLocked && MeshBone == 0))
		{
			Sequence->GetBoneTransform(Local, FSkeletonPoseBoneIndex(SkeletonBone), Context, false);
		}
		ComponentSpace = Local * ComponentSpace;
	}
	return ComponentSpace;
}

void UBFHitSweepComponent::OnPoseFinalized()
{
	const TOptional<FSample> Current = TakeSample();
	if (!Current)
	{
		return;
	}
	if (ActiveWindow && Current->Montage == ActiveWindow->Montage)
	{
		const bool bPreviousUsable = PreviousSample && PreviousSample->Montage == Current->Montage && PreviousSample->Position <= Current->Position;
		SweepBetween(bPreviousUsable ? *PreviousSample : *Current, *Current);
	}
	PreviousSample = Current;
}

void UBFHitSweepComponent::SweepBetween(const FSample& Previous, const FSample& Current)
{
	if (IsBoneMode())
	{
		// The blows come in the order of their times: the body until the shockwave starts, the shockwave, then the rest of the body's way.
		const float ShockwaveStart = Shockwave.IsSet() ? Shockwave.StartTime : UE_BIG_NUMBER;
		if (Previous.Position < ShockwaveStart)
		{
			SweepBonesBetween(Previous, Current, FFloatInterval(Previous.Position, FMath::Min(Current.Position, ShockwaveStart)));
		}
		if (ActiveWindow && Current.Position >= ShockwaveStart)
		{
			SweepShockwave(Previous, Current);
		}
		if (ActiveWindow && Current.Position >= ShockwaveStart)
		{
			SweepBonesBetween(Previous, Current, FFloatInterval(FMath::Max(Previous.Position, ShockwaveStart), Current.Position));
		}
		return;
	}
	const TOptional<FFloatInterval> Interval = BFHitDetectionRules::ClipToHitWindow(Previous.Position, Current.Position, ActiveWindow->Start, ActiveWindow->End);
	const UAnimMontage* Montage = ActiveWindow->Montage.Get();
	if (!Interval || !Montage)
	{
		return;
	}

	const TOptional<FTransform> ClipPrevious = SampleClipBoneTransform(*Montage, Previous.Position);
	const TOptional<FTransform> ClipCurrent = SampleClipBoneTransform(*Montage, Current.Position);
	const bool bFollowClip = ClipPrevious && ClipCurrent;
	const FTransform ResidualPrevious = bFollowClip ? Previous.Weapon * (*ClipPrevious * Previous.Mesh).Inverse() : FTransform::Identity;
	const FTransform ResidualCurrent = bFollowClip ? Current.Weapon * (*ClipCurrent * Current.Mesh).Inverse() : FTransform::Identity;
	const float Span = Current.Position - Previous.Position;

	const auto WeaponPoseAt = [&](float Position) -> FTransform
	{
		const float Alpha = Span > UE_KINDA_SMALL_NUMBER ? FMath::Clamp((Position - Previous.Position) / Span, 0.f, 1.f) : 1.f;
		FTransform Pose;
		if (!bFollowClip)
		{
			Pose.Blend(Previous.Weapon, Current.Weapon, Alpha);
			return Pose;
		}
		FTransform Mesh;
		Mesh.Blend(Previous.Mesh, Current.Mesh, Alpha);
		FTransform Residual;
		Residual.Blend(ResidualPrevious, ResidualCurrent, Alpha);
		const TOptional<FTransform> Clip = SampleClipBoneTransform(*Montage, Position);
		return Residual * Clip.Get(FTransform::Identity) * Mesh;
	};

	const FVector CurrentTip = Current.Weapon.TransformPosition(Shape.End);
	const float RawGap = bFollowClip ? static_cast<float>(FVector::Dist((*ClipCurrent * Current.Mesh).TransformPosition(Shape.End), CurrentTip)) : -1.f;
	const float ResidualDrift = bFollowClip ? static_cast<float>(FVector::Dist((ResidualPrevious * *ClipCurrent * Current.Mesh).TransformPosition(Shape.End), CurrentTip)) : -1.f;

	const TArray<FBFHitSweepStep> Steps = BFHitDetectionRules::MakeSweepSteps(WeaponPoseAt, *Interval, Shape, SubdivisionDistance, MaxSubdivisions);
	UE_LOG(LogBossFight, Log, TEXT("BFHitSweep frame=%llu time=%.4f previous=%.4f current=%.4f interval=%.4f-%.4f steps=%d follow_clip=%d raw_gap=%.2f residual_drift=%.2f"),
		GFrameCounter, GetWorld()->GetTimeSeconds(), Previous.Position, Current.Position, Interval->Min, Interval->Max, Steps.Num(), bFollowClip ? 1 : 0, RawGap, ResidualDrift);

	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Shape.Radius, BFHitDetectionRules::GetCapsuleHalfHeight(Shape));
	for (const FBFHitSweepStep& Step : Steps)
	{
		const TArray<FHitResult> NewHits = SweepCapsule(Step.Start, Step.End, Step.Rotation, Capsule, FFloatInterval(Step.StartPosition, Step.EndPosition));
		for (const FHitResult& Hit : NewHits)
		{
			HandleNewHit(Hit);
		}
		if (!ActiveWindow)
		{
			break;
		}
	}
}

TArray<FHitResult> UBFHitSweepComponent::SweepCapsule(const FVector& Start, const FVector& End, const FQuat& Rotation, const FCollisionShape& Capsule, const FFloatInterval& Positions)
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BFHitSweep), false, GetOwner());
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByChannel(Hits, Start, End, Rotation, BFCollisionChannels::HitDetection, Capsule, Params);
	const TArray<FHitResult> NewHits = BFHitDetectionRules::SelectNewHits(Hits, HitActors, GetOwner());

	FBFHitSweepRecord& Record = LastHitWindowSweeps.AddDefaulted_GetRef();
	Record.Start = Start;
	Record.End = End;
	Record.Rotation = Rotation.Rotator();
	Record.Radius = Capsule.GetCapsuleRadius();
	Record.HalfHeight = Capsule.GetCapsuleHalfHeight();
	Record.StartPosition = Positions.Min;
	Record.EndPosition = Positions.Max;
	Record.Frame = static_cast<int64>(GFrameCounter);
	for (const FHitResult& Hit : NewHits)
	{
		HitActors.Add(Hit.GetActor());
		Record.HitActors.Add(Hit.GetActor());
		Record.HitPoints.Add(Hit.ImpactPoint);
	}
	return NewHits;
}

void UBFHitSweepComponent::SweepShockwave(const FSample& Previous, const FSample& Current)
{
	const TOptional<FFloatInterval> Interval = BFHitDetectionRules::ClipToHitWindow(Previous.Position, Current.Position, FMath::Max(ActiveWindow->Start, Shockwave.StartTime),
		FMath::Min(ActiveWindow->End, Shockwave.StartTime + Shockwave.Duration));
	if (!Interval)
	{
		return;
	}
	if (!ShockwavePlace)
	{
		const float Span = Current.Position - Previous.Position;
		const float Alpha = Span > UE_KINDA_SMALL_NUMBER ? FMath::Clamp((Shockwave.StartTime - Previous.Position) / Span, 0.f, 1.f) : 1.f;
		ShockwavePlace = FMath::Lerp(Previous.Mesh.GetLocation(), Current.Mesh.GetLocation(), Alpha);
		UE_LOG(LogBossFight, Log, TEXT("BFHitSweep shockwave radius=%.1f place=%s start=%.4f position=%.4f frame=%llu time=%.4f"), Shockwave.Radius, *ShockwavePlace->ToCompactString(),
			Shockwave.StartTime, Current.Position, GFrameCounter, GetWorld()->GetTimeSeconds());
	}
	const FVector Middle = *ShockwavePlace;
	for (const FHitResult& Hit : SweepCapsule(Middle, Middle, FQuat::Identity, FCollisionShape::MakeCapsule(Shockwave.Radius, Shockwave.Radius), *Interval))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFHitSweep shockwave hit actor=%s distance=%.1f"), *GetNameSafe(Hit.GetActor()), FVector::Dist2D(Middle, Hit.GetActor()->GetActorLocation()));
		HandleNewHit(Hit, true);
	}
}

void UBFHitSweepComponent::HandleNewHit(const FHitResult& Hit, bool bShockwave)
{
	AActor* Owner = GetOwner();
	UE_LOG(LogBossFight, Log, TEXT("BFHitSweep hit actor=%s bone=%s frame=%llu time=%.4f point=%s"), *GetNameSafe(Hit.GetActor()), *Hit.BoneName.ToString(), GFrameCounter, GetWorld()->GetTimeSeconds(),
		*Hit.ImpactPoint.ToCompactString());

	FGameplayEventData Payload;
	Payload.EventTag = BFGameplayTags::Event_Hit;
	Payload.Instigator = Owner;
	Payload.Target = Hit.GetActor();
	Payload.TargetData.Add(new FGameplayAbilityTargetData_SingleTargetHit(Hit));
	if (bShockwave)
	{
		Payload.InstigatorTags.AddTag(BFGameplayTags::Hit_Shockwave);
	}
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Owner, BFGameplayTags::Event_Hit, Payload);
}

TArray<FBFBoneSweepSegment> UBFHitSweepComponent::GetBoneSegments(TFunctionRef<FTransform(int32 MeshBone)> BoneTransform) const
{
	TArray<FBFBoneSweepSegment> Segments;
	for (int32 Index = 0; Index < BoneShapes.Num(); ++Index)
	{
		FBFBoneSweepSegment& Segment = Segments.AddDefaulted_GetRef();
		if (BoneShapeIndices[Index] == INDEX_NONE || BoneShapeEndIndices[Index] == INDEX_NONE)
		{
			continue;
		}
		Segment.Start = BoneTransform(BoneShapeIndices[Index]).TransformPosition(BoneShapes[Index].Offset);
		Segment.End = BoneShapes[Index].IsCapsule() ? BoneTransform(BoneShapeEndIndices[Index]).TransformPosition(BoneShapes[Index].EndOffset) : Segment.Start;
	}
	return Segments;
}

TOptional<TArray<FBFBoneSweepSegment>> UBFHitSweepComponent::SampleClipSegments(const UAnimMontage& Montage, float Position, const FTransform& Mesh) const
{
	const USkeletalMesh* MeshAsset = BodyMesh ? BodyMesh->GetSkeletalMeshAsset() : nullptr;
	if (BoneShapeChain.IsEmpty() || Montage.SlotAnimTracks.IsEmpty() || !MeshAsset)
	{
		return TOptional<TArray<FBFBoneSweepSegment>>();
	}
	const FAnimSegment* Segment = Montage.SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(Position);
	const UAnimSequence* Sequence = Segment ? Cast<UAnimSequence>(Segment->GetAnimReference()) : nullptr;
	USkeleton* Skeleton = Sequence ? Sequence->GetSkeleton() : nullptr;
	if (!Skeleton)
	{
		return TOptional<TArray<FBFBoneSweepSegment>>();
	}

	const FReferenceSkeleton& RefSkeleton = MeshAsset->GetRefSkeleton();
	const FAnimExtractContext Context(static_cast<double>(Segment->ConvertTrackPosToAnimPos(Position)));
	const bool bRootLocked = Montage.HasRootMotion();
	TMap<int32, FTransform> ComponentSpace;
	for (const int32 MeshBone : BoneShapeChain)
	{
		FTransform Local = RefSkeleton.GetRefBonePose()[MeshBone];
		const int32 SkeletonBone = Skeleton->GetSkeletonBoneIndexFromMeshBoneIndex(MeshAsset, MeshBone);
		if (SkeletonBone != INDEX_NONE && !(bRootLocked && MeshBone == 0))
		{
			Sequence->GetBoneTransform(Local, FSkeletonPoseBoneIndex(SkeletonBone), Context, false);
		}
		const FTransform* Parent = ComponentSpace.Find(RefSkeleton.GetParentIndex(MeshBone));
		ComponentSpace.Add(MeshBone, Parent ? Local * *Parent : Local);
	}
	return GetBoneSegments([&ComponentSpace, &Mesh](int32 MeshBone) { const FTransform* Found = ComponentSpace.Find(MeshBone); return (Found ? *Found : FTransform::Identity) * Mesh; });
}

void UBFHitSweepComponent::SweepBonesBetween(const FSample& Previous, const FSample& Current, const FFloatInterval& Positions)
{
	const TOptional<FFloatInterval> Interval = BFHitDetectionRules::ClipToHitWindow(Positions.Min, Positions.Max, ActiveWindow->Start, ActiveWindow->End);
	const UAnimMontage* Montage = ActiveWindow->Montage.Get();
	if (!Interval || !Montage || Current.Segments.Num() != BoneShapes.Num() || Previous.Segments.Num() != BoneShapes.Num())
	{
		return;
	}

	const TOptional<TArray<FBFBoneSweepSegment>> ClipPrevious = SampleClipSegments(*Montage, Previous.Position, Previous.Mesh);
	const TOptional<TArray<FBFBoneSweepSegment>> ClipCurrent = SampleClipSegments(*Montage, Current.Position, Current.Mesh);
	const bool bFollowClip = ClipPrevious && ClipCurrent;
	const float Span = Current.Position - Previous.Position;
	float MaxResidual = 0.f;
	if (bFollowClip)
	{
		for (int32 Index = 0; Index < BoneShapes.Num(); ++Index)
		{
			MaxResidual = FMath::Max(MaxResidual, static_cast<float>(FVector::Dist((*ClipCurrent)[Index].Start, Current.Segments[Index].Start)));
		}
	}

	const auto SegmentsAt = [&](float Position) -> TArray<FBFBoneSweepSegment>
	{
		const float Alpha = Span > UE_KINDA_SMALL_NUMBER ? FMath::Clamp((Position - Previous.Position) / Span, 0.f, 1.f) : 1.f;
		TArray<FBFBoneSweepSegment> Segments;
		FTransform Mesh;
		Mesh.Blend(Previous.Mesh, Current.Mesh, Alpha);
		const TOptional<TArray<FBFBoneSweepSegment>> Clip = bFollowClip ? SampleClipSegments(*Montage, Position, Mesh) : TOptional<TArray<FBFBoneSweepSegment>>();
		for (int32 Index = 0; Index < BoneShapes.Num(); ++Index)
		{
			FBFBoneSweepSegment& Out = Segments.AddDefaulted_GetRef();
			if (!Clip)
			{
				Out.Start = FMath::Lerp(Previous.Segments[Index].Start, Current.Segments[Index].Start, Alpha);
				Out.End = FMath::Lerp(Previous.Segments[Index].End, Current.Segments[Index].End, Alpha);
				continue;
			}
			const FVector ResidualStart = FMath::Lerp(Previous.Segments[Index].Start - (*ClipPrevious)[Index].Start, Current.Segments[Index].Start - (*ClipCurrent)[Index].Start, Alpha);
			const FVector ResidualEnd = FMath::Lerp(Previous.Segments[Index].End - (*ClipPrevious)[Index].End, Current.Segments[Index].End - (*ClipCurrent)[Index].End, Alpha);
			Out.Start = (*Clip)[Index].Start + ResidualStart;
			Out.End = (*Clip)[Index].End + ResidualEnd;
		}
		return Segments;
	};

	TArray<float> Radii;
	for (const FBFBoneSweepShape& BoneShape : BoneShapes)
	{
		Radii.Add(BoneShape.Radius);
	}
	const TArray<FBFBoneSweepStep> Steps = BFBoneSweepRules::MakeSweepSteps(SegmentsAt, *Interval, Radii, SubdivisionDistance, MaxSubdivisions);
	UE_LOG(LogBossFight, Log, TEXT("BFHitSweep bones frame=%llu time=%.4f previous=%.4f current=%.4f interval=%.4f-%.4f shapes=%d steps=%d follow_clip=%d residual=%.2f"),
		GFrameCounter, GetWorld()->GetTimeSeconds(), Previous.Position, Current.Position, Interval->Min, Interval->Max, BoneShapes.Num(), Steps.Num(), bFollowClip ? 1 : 0, MaxResidual);

	for (const FBFBoneSweepStep& Step : Steps)
	{
		const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Step.Radius, Step.HalfHeight);
		const TArray<FHitResult> NewHits = SweepCapsule(Step.Start, Step.End, Step.Rotation, Capsule, FFloatInterval(Step.StartPosition, Step.EndPosition));
		for (const FHitResult& Hit : NewHits)
		{
			UE_LOG(LogBossFight, Log, TEXT("BFHitSweep bone hit shape=%d bone=%s position=%.4f-%.4f"), Step.ShapeIndex, *BoneShapes[Step.ShapeIndex].Bone.ToString(), Step.StartPosition, Step.EndPosition);
			HandleNewHit(Hit);
		}
		if (!ActiveWindow)
		{
			break;
		}
	}
}
