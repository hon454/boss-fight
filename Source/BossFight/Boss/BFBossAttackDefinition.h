#pragma once

#include "Boss/BFBossAim.h"
#include "Boss/BFBossDive.h"
#include "Combat/BFBoneSweepShape.h"
#include "Combat/BFShockwave.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "BFBossAttackDefinition.generated.h"

class UAnimMontage;
class UBFAttackDefinition;
class UGameplayEffect;

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossAttackDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack")
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = 0.1))
	float PlayRate = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = -180.0, ClampMax = 180.0, Units = "deg"))
	float AimYawDegrees = 0.f;

	// A jump the montage may take from the end of OptionalLinkFrom to OptionalLinkTo, rolled once per activation. It
	// shortens a montage that lays a looping section down several times.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack")
	FName OptionalLinkFrom;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack")
	FName OptionalLinkTo;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float OptionalLinkChance = 0.f;

	bool HasOptionalLink() const { return !OptionalLinkFrom.IsNone() && !OptionalLinkTo.IsNone(); }

	// How fast the boss turns toward the target while this attack winds up. 0 turns tracking off: the clip's own root
	// rotation still plays.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tracking", meta = (ClampMin = 0.0, Units = "deg/s"))
	float TrackingRate = 0.f;

	// When the turn toward the target starts, in montage seconds. Until then the body keeps the facing it had when the attack was chosen.
	// Used only with a montage that has a hit window or fires projectiles.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tracking", meta = (ClampMin = 0.0, Units = "s"))
	float TrackingStart = 0.f;

	// Where in the wind-up the turn happens: the shares of TrackingRate over montage seconds, from TrackingStart to the facing lock. Only the
	// shape counts: the shares are scaled until their mean over the seconds that are really played is 1. Without keys the rate stays the same.
	// Used only with a montage that has a hit window or fires projectiles.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tracking")
	FRuntimeFloatCurve TrackingCurve;

	// With TrackingCurve the boss turns at most the yaw that is left divided by this, so it slows down before it faces the target.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tracking", meta = (ClampMin = 0.0, Units = "s"))
	float TrackingEaseSeconds = 0.25f;

	// How fast the boss keeps turning toward the target after the facing locks, through the hit windows. 0 holds the
	// locked facing until the attack ends.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tracking", meta = (ClampMin = 0.0, Units = "deg/s"))
	float HitTrackingRate = 0.f;

	// When the turn after the facing lock is over, in montage seconds. It slows down from the end of the last hit window on. 0 turns until the
	// attack ends.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tracking", meta = (ClampMin = 0.0, Units = "s"))
	float HitTrackingEnd = 0.f;

	// End of the follow-through pose after the last hit window, in montage seconds. The Windup and the hit windows come
	// from the montage's hit window notifies; Recovery runs from here to the end of the montage.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Phases", meta = (ClampMin = 0.0, Units = "s"))
	float FollowThroughEnd = 0.f;

	// Whether the head watches the target again from FollowThroughEnd on, as it does between attacks. When off, the head stays on the clip until
	// the attack ends. A look-at window of the montage wins over the watch.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Phases")
	bool bWatchAfterFollowThrough = true;

	// How long before the first hit window the facing locks, in montage seconds.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tracking", meta = (ClampMin = 0.0, Units = "s"))
	float FacingLockLead = 0.f;

	// The way to the target's place, fixed when the facing locks. Used only with a montage that has a hit window or fires projectiles.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dive")
	FBFBossDive Dive;

	// How the strikes are aimed again while the attack runs, in the order their aims lock. Without one the attack keeps the way of its clips.
	// Used only with a montage that has a hit window or fires projectiles.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim")
	TArray<FBFBossAim> Aims;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep")
	TArray<FBFBoneSweepShape> Shapes;

	// The shapes of each hit window, in the order the windows open in the montage. Either empty, and every window sweeps
	// Shapes, or one entry for each hit window (projectile windows do not count). A window with an empty entry sweeps Shapes.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep")
	TArray<FBFBoneSweepShapeList> WindowShapes;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep")
	FBFShockwave Shockwave;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep", meta = (ClampMin = 0.0, Units = "cm"))
	float SweepSubdivisionDistance = 50.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Sweep", meta = (ClampMin = 1))
	int32 MaxSweepSubdivisions = 64;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	TObjectPtr<const UBFAttackDefinition> HitAttack;

	// The hit attack of each hit window, in the order the windows open in the montage. Either empty, when all windows deal
	// the same damage and use HitAttack, or one entry for each hit window (projectile windows do not count). A window with an
	// empty entry uses HitAttack.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	TArray<TObjectPtr<const UBFAttackDefinition>> WindowHitAttacks;

	// WindowIndex counts the hit windows opened in one activation, from 0.
	const UBFAttackDefinition* GetHitAttackForWindow(int32 WindowIndex) const
	{
		const UBFAttackDefinition* WindowAttack = WindowHitAttacks.IsValidIndex(WindowIndex) ? WindowHitAttacks[WindowIndex].Get() : nullptr;
		return WindowAttack ? WindowAttack : HitAttack.Get();
	}

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	TSubclassOf<UGameplayEffect> DamageEffect;
};
