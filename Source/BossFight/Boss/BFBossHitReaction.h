#pragma once

#include "Boss/BFBossHitReactionRules.h"
#include "Combat/BFAttackDefinition.h"
#include "UObject/ObjectPtr.h"

class UAnimMontage;
class UBFBossAttackDefinition;
class UBFBossHitReactionSettings;
class USkeletalMesh;
struct FReferenceSkeleton;

// Everything is in the mesh's component space.
struct FBFBossHitReactionHit
{
	FName Bone;
	EBFAttackWeight Weight = EBFAttackWeight::Light;
	FVector AttackerLocation = FVector::ZeroVector;
	FVector ImpactPoint = FVector::ZeroVector;
	FVector ImpactNormal = FVector::ZeroVector;
};

// A stretch of a montage in which some parts must stand where the animation has them.
struct FBFBossHitReactionWindow
{
	FFloatInterval Seconds;
	TBitArray<> StillChains;
	bool bStillBody = false;
};

// Bones are indices into the mesh's reference skeleton.
struct FBFBossHitReactionBend
{
	TArray<int32, TInlineAllocator<8>> Bones;
	int32 EndBone = INDEX_NONE;
	FVector Push = FVector::ZeroVector;
	// How far the hit pushes at its peak, and how far it turns each bone there at most.
	double FullDistance = 0.0;
	double MaxAngleRadians = 0.0;
};

// What a flinch added to a bone and to the bones below it, up to the next entry.
struct FBFBossHitReactionMove
{
	int32 Bone = INDEX_NONE;
	FTransform Move = FTransform::Identity;
};

struct FBFBossHitReactionLegBones
{
	int32 Upper = INDEX_NONE;
	int32 Middle = INDEX_NONE;
	int32 End = INDEX_NONE;
	// The way the middle joint bends, in the space of the upper bone.
	FVector BendSide = FVector::ZeroVector;
};

// Where the attack's montage is, in montage seconds.
struct FBFBossHitReactionMoment
{
	// What the montage played since the last frame goes from Start to Position.
	double Start = 0.0;
	double Position = 0.0;
	// What it still played of the section it left, when it jumped in this frame.
	TOptional<FFloatInterval> BeforeJump;
	// How far the next frame can go.
	double NextMove = 0.0;
	// Montage seconds for each second.
	double Rate = 1.0;
};

// What the update hands to the anim nodes and they to each other. The game thread writes it before the graph runs, and the
// nodes own it while the graph runs.
struct FBFBossHitReactionPose
{
	bool bReacting = false;
	int32 BodyBone = INDEX_NONE;
	FVector BodyOffset = FVector::ZeroVector;
	TArray<FBFBossHitReactionBend> Bends;
	TArray<FBFBossHitReactionLegBones> Legs;

	// The nodes' own: upper, middle and end of each leg before the flinch, and the moves of this frame.
	TArray<FTransform> IncomingLegs;
	TArray<FBFBossHitReactionMove> Moves;
};

// The flinches of one boss: a spring for each hit, held still where an attack needs the pose of its animation.
class BOSSFIGHT_API FBFBossHitReaction
{
public:
	// Looks the settings' bones up on the mesh. Does nothing when both are the same as before.
	void Configure(const UBFBossHitReactionSettings& InSettings, const USkeletalMesh& InMesh);
	bool IsConfigured() const { return Settings != nullptr; }

	// The chain that a hit on Bone bends, or INDEX_NONE. OutBentBones counts the chain's rotated bones that turn.
	int32 FindChain(FName Bone, int32& OutBentBones) const;
	// False when no part claims the hit or the boss lets go of its flinches.
	bool AddHit(const FBFBossHitReactionHit& Hit);

	// The windows of the attack in montage seconds: its hit windows and the times its fire leaves the body.
	void SetAttack(const UBFBossAttackDefinition& Attack);
	const TArray<FBFBossHitReactionWindow>& GetWindows() const { return Windows; }
	const UAnimMontage* GetAttackMontage() const { return AttackMontage; }

	// Fades out what is left and takes no more hits, until Reset.
	void LetGo();
	void Reset();

	// Moment is of GetAttackMontage, not set while it does not play.
	void Update(double DeltaSeconds, const TOptional<FBFBossHitReactionMoment>& Moment, FBFBossHitReactionPose& OutPose);
	bool IsReacting() const { return !Flinches.IsEmpty(); }

private:
	struct FChain
	{
		TArray<int32> RotatedBones;
		int32 EndBone = INDEX_NONE;
		// Carries more than one leg, so bending it moves the body on its planted feet.
		bool bTrunk = false;
		double Weight = 1.0;
	};

	struct FFlinch
	{
		int32 Chain = INDEX_NONE;
		int32 BentBones = 0;
		FVector Direction = FVector::ZeroVector;
		double Distance = 0.0;
		BFBossHitReactionRules::FBFFlinchSpring Spring;
	};

	void StepWeights(double DeltaSeconds, const TOptional<FBFBossHitReactionMoment>& Moment);
	void AddWindow(const FFloatInterval& Seconds, TConstArrayView<FName> StillBones);

	// The owner of the hit reaction keeps both alive.
	const UBFBossHitReactionSettings* Settings = nullptr;
	const USkeletalMesh* Mesh = nullptr;

	TArray<FChain> Chains;
	TArray<FBFBossHitReactionLegBones> Legs;
	int32 BodyBone = INDEX_NONE;
	double BodyWeight = 1.0;

	TArray<FFlinch> Flinches;
	TArray<FBFBossHitReactionWindow> Windows;
	const UAnimMontage* AttackMontage = nullptr;
	bool bLettingGo = false;
	double LetGoWeight = 1.0;
};
