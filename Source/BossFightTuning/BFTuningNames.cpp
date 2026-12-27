#include "BFTuningNames.h"

#include "BFTuningCatalog.h"

namespace
{
	struct FDial
	{
		const TCHAR* Asset;
		const TCHAR* Property;
		const TCHAR* Label;
		EBFTuningCategory Category;
		bool bPinnedAtFirst = false;
	};

	const FDial Dials[] = {
		{ TEXT("GE_Player_InitAttributes"), TEXT("MaxHP"), TEXT("플레이어 최대 HP"), EBFTuningCategory::Player, true },
		{ TEXT("GE_Player_InitAttributes"), TEXT("MaxStamina"), TEXT("플레이어 최대 Stamina"), EBFTuningCategory::Player, true },
		{ TEXT("GE_Dragon_InitAttributes"), TEXT("MaxHP"), TEXT("드래곤 최대 HP"), EBFTuningCategory::Dragon, true },
		{ TEXT("GE_Dragon_InitAttributes"), TEXT("AttackPower"), TEXT("드래곤 공격력"), EBFTuningCategory::Dragon, true },
		{ TEXT("DA_Dragon_Combat"), TEXT("RecoverSeconds"), TEXT("공격 뒤 쉬는 시간"), EBFTuningCategory::Dragon, true },
		{ TEXT("DA_Dragon_Combat"), TEXT("ApproachStopDistance"), TEXT("다가와 멈추는 거리"), EBFTuningCategory::Dragon },
		{ TEXT("DA_Dragon_Combat"), TEXT("RelocateSideDistance"), TEXT("비켜 걷는 옆 거리"), EBFTuningCategory::Dragon },
		{ TEXT("DA_PlayerMovement"), TEXT("RunSpeed"), TEXT("달리기 속도"), EBFTuningCategory::Player },
		{ TEXT("DA_PlayerMovement"), TEXT("SprintSpeed"), TEXT("질주 속도"), EBFTuningCategory::Player },
		{ TEXT("DA_Combat"), TEXT("InputBufferSeconds"), TEXT("선입력 시간"), EBFTuningCategory::Player },
		{ TEXT("DA_Combat"), TEXT("AttackTurnRateYaw"), TEXT("공격 중 회전 속도"), EBFTuningCategory::Player },
		{ TEXT("DA_LockOn"), TEXT("YawTurnSpeed"), TEXT("록온 회전 속도, 가까이"), EBFTuningCategory::Camera },
		{ TEXT("DA_LockOn"), TEXT("YawTurnSpeedFar"), TEXT("록온 회전 속도, 멀리"), EBFTuningCategory::Camera },
		{ TEXT("CR_Free"), TEXT("FieldOfView.Value"), TEXT("시야각, 자유"), EBFTuningCategory::Camera },
		{ TEXT("CR_Free"), TEXT("BoomOffset.Value.X"), TEXT("카메라의 앞뒤 자리, 자유"), EBFTuningCategory::Camera },
		{ TEXT("CR_Free"), TEXT("BoomOffset.Value.Z"), TEXT("카메라의 높이, 자유"), EBFTuningCategory::Camera },
		{ TEXT("CR_LockOn"), TEXT("FieldOfView.Value"), TEXT("시야각, 록온"), EBFTuningCategory::Camera },
		{ TEXT("CR_LockOn"), TEXT("BoomOffset.Value.X"), TEXT("카메라의 앞뒤 자리, 록온"), EBFTuningCategory::Camera },
		{ TEXT("CR_LockOn"), TEXT("BoomOffset.Value.Z"), TEXT("카메라의 높이, 록온"), EBFTuningCategory::Camera },
		{ TEXT("CR_LockOn"), TEXT("IdealFramingLocation.Value.Y"), TEXT("록온 지점의 화면 세로 자리"), EBFTuningCategory::Camera },
		{ TEXT("DA_HitFeel"), TEXT("HitStopSeconds[Light]"), TEXT("히트스톱, 약"), EBFTuningCategory::HitFeel },
		{ TEXT("DA_HitFeel"), TEXT("HitStopSeconds[Medium]"), TEXT("히트스톱, 중"), EBFTuningCategory::HitFeel },
		{ TEXT("DA_HitFeel"), TEXT("HitStopTimeDilation"), TEXT("히트스톱 중의 느려짐"), EBFTuningCategory::HitFeel },
		{ TEXT("DA_HitFeel"), TEXT("HitShakeAmplitude"), TEXT("맞은 몸의 흔들림 폭"), EBFTuningCategory::HitFeel },
	};

	const TPair<const TCHAR*, const TCHAR*> PropertyNames[] = {
		{ TEXT("HitGrade"), TEXT("피격 등급") },
		{ TEXT("bExplodeOnImpact"), TEXT("닿으면 폭발") },
		{ TEXT("bAimAtTarget"), TEXT("플레이어를 겨눔") },
		{ TEXT("SpawnOffset"), TEXT("나오는 자리") },
		{ TEXT("SpawnBone"), TEXT("나오는 뼈") },
	};

	struct FTimingRule
	{
		const TCHAR* Class;
		// Empty for the whole class.
		const TCHAR* Property;
		EBFTuningTiming Timing;
	};

	// The first rule that fits. Each class was measured in play (Q-059).
	const FTimingRule TimingRules[] = {
		{ TEXT("BFPlayerMovementSettings"), TEXT("BlendSeconds"), EBFTuningTiming::Never },
		{ TEXT("BFPlayerMovementSettings"), TEXT("Stop."), EBFTuningTiming::NextAction },
		{ TEXT("BFPlayerMovementSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFCombatSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFWeaponDefinition"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFShieldDefinition"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFLockOnSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFCameraSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("FieldOfViewCameraNode"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BoomArmCameraNode"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("PanningFramingCameraNode"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFInputConfig"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFLockOnPointSet"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFBossCombatSettings"), TEXT("Recover"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossCombatSettings"), TEXT("Reselect"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossCombatSettings"), TEXT("RelocateAfterAwaken"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossCombatSettings"), TEXT("RelocateWalkDistance"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossCombatSettings"), TEXT("RelocateWalkMaxAngle"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossCombatSettings"), TEXT("RelocateWalkWideAngle"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossCombatSettings"), TEXT("RelocateSideDistance"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossCombatSettings"), TEXT("RelocateHeadReach"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossCombatSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFBossLocomotionSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFBossLookAtSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFBossWatchSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFBossCameraFadeSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFBossBodyPushOutSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFBossHitReactionSettings"), TEXT("LightDistance"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossHitReactionSettings"), TEXT("MediumDistance"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossHitReactionSettings"), TEXT("UpwardBias"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossHitReactionSettings"), TEXT("StrengthScale"), EBFTuningTiming::NextAction },
		{ TEXT("BFBossHitReactionSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFBossAttackDefinition"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFAttackDefinition"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFHitFeelSettings"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFBossProjectileDefinition"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFDamageReactionSettings"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFFootstepSettings"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFSlashEffectSettings"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFFlaskDefinition"), TEXT("HealCueHeight"), EBFTuningTiming::NextAction },
		{ TEXT("BFResultSettings"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFMusicSettings"), TEXT("Volume"), EBFTuningTiming::Now },
		{ TEXT("BFMusicSettings"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFMenuSoundSettings"), TEXT(""), EBFTuningTiming::NextAction },
		{ TEXT("BFLockOnReticleSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFHealthBarSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFBossHealthBarSettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFArenaBoundarySettings"), TEXT(""), EBFTuningTiming::Now },
		{ TEXT("BFContactShadeSettings"), TEXT(""), EBFTuningTiming::Now },
	};

	EBFTuningCategory FindCategory(const UObject& Object, const FString& Asset)
	{
		const FString Class = Object.GetClass()->GetName();
		if (Class == TEXT("BFCameraSettings") || Class == TEXT("BFLockOnSettings") || Class == TEXT("BFLockOnPointSet"))
		{
			return EBFTuningCategory::Camera;
		}
		if (Class == TEXT("BFHitFeelSettings") || Class == TEXT("BFSlashEffectSettings"))
		{
			return EBFTuningCategory::HitFeel;
		}
		if (Asset.Contains(TEXT("/UI/")) || Class == TEXT("BFFootstepSettings") || Class == TEXT("BFMusicSettings"))
		{
			return EBFTuningCategory::UIAndSound;
		}
		if (Asset.Contains(TEXT("/Dragon/")))
		{
			return EBFTuningCategory::Dragon;
		}
		return Asset.Contains(TEXT("/Player/")) || Asset.Contains(TEXT("/Input/")) ? EBFTuningCategory::Player : EBFTuningCategory::Other;
	}
}

namespace BFTuningNames
{
	const TCHAR* const ChosenAttackPlayRate = TEXT("ChosenAttack:PlayRate");

	void Describe(const UObject& Object, FBFTuningEntry& Entry)
	{
		const FString Class = Object.GetClass()->GetName();
		const FString AssetName = Entry.GetAssetName();
		Entry.Category = FindCategory(Object, Entry.Asset);
		// The engine puts a space after each bracket and dot of a path.
		Entry.Label = FName::NameToDisplayString(Entry.Property, Entry.Kind == EBFTuningKind::Bool).Replace(TEXT("[ "), TEXT("[")).Replace(TEXT(". "), TEXT("."));
		if (const TPair<const TCHAR*, const TCHAR*>* Name = Algo::FindByPredicate(PropertyNames, [&](const TPair<const TCHAR*, const TCHAR*>& Candidate) { return Entry.Property == Candidate.Key; }))
		{
			Entry.Label = Name->Value;
		}
		Entry.Timing = Entry.Attribute.IsNone() ? EBFTuningTiming::Unknown : EBFTuningTiming::Now;
		if (const FTimingRule* Rule = Algo::FindByPredicate(TimingRules, [&](const FTimingRule& Candidate) { return Class == Candidate.Class && Entry.Property.Contains(Candidate.Property); }))
		{
			Entry.Timing = Rule->Timing;
		}
		if (Entry.Timing == EBFTuningTiming::Never)
		{
			Entry.Note = TEXT("전이 시간은 애님 블루프린트에 구워져 있다");
		}
		if (Class == TEXT("BFBossAttackDefinition") && Entry.Property == TEXT("PlayRate"))
		{
			Entry.Label = FString::Printf(TEXT("재생 속도, %s"), *GetAttackName(AssetName));
			Entry.bDial = true;
		}
		if (const FDial* Dial = Algo::FindByPredicate(Dials, [&](const FDial& Candidate) { return AssetName == Candidate.Asset && Entry.Property == Candidate.Property; }))
		{
			Entry.Label = Dial->Label;
			Entry.Category = Dial->Category;
			Entry.bDial = true;
		}
	}

	FString FindEnumName(FName QualifiedName)
	{
		static const TMap<FName, const TCHAR*> Names = {
			{ TEXT("EBFHitGrade::Stagger"), TEXT("경직") }, { TEXT("EBFHitGrade::SmallBlow"), TEXT("넘어짐") }, { TEXT("EBFHitGrade::LargeBlow"), TEXT("날려감") },
			{ TEXT("EBFHitGrade::Faceplant"), TEXT("쓰러짐") }, { TEXT("EBFDamageType::Physical"), TEXT("물리") }, { TEXT("EBFDamageType::Fire"), TEXT("화염") },
			{ TEXT("EBFGuardHitSize::Small"), TEXT("작음") }, { TEXT("EBFGuardHitSize::Large"), TEXT("큼") }, { TEXT("EBFBossProjectilePath::Straight"), TEXT("직선") },
			{ TEXT("EBFBossProjectilePath::Lob"), TEXT("포물선") }, { TEXT("EBFAttackWeight::Light"), TEXT("약") }, { TEXT("EBFAttackWeight::Medium"), TEXT("중") },
		};
		const TCHAR* const* Name = Names.Find(QualifiedName);
		return Name ? *Name : FString();
	}

	FString GetAttackName(const FString& AssetName)
	{
		static const TMap<FString, const TCHAR*> Names = {
			{ TEXT("RightClawSwipe"), TEXT("오른 앞발 할퀴기") }, { TEXT("LeftClawSwipe"), TEXT("왼 앞발 할퀴기") }, { TEXT("TurnLeftClawSwipe"), TEXT("왼쪽으로 돌며 할퀴기") },
			{ TEXT("TurnRightClawSwipe"), TEXT("오른쪽으로 돌며 할퀴기") }, { TEXT("RightClawAndBiteCombo"), TEXT("할퀴고 물기 연계") }, { TEXT("RightClawSlam"), TEXT("오른 앞발 내려찍기") },
			{ TEXT("LeftClawSlam"), TEXT("왼 앞발 내려찍기") }, { TEXT("RearingFireballs"), TEXT("일어서 화염구") }, { TEXT("FlameSweep"), TEXT("화염 훑기") },
			{ TEXT("LineBreath"), TEXT("직선 화염 브레스") }, { TEXT("Roar"), TEXT("포효") }, { TEXT("TailSwipeDouble"), TEXT("이중 꼬리 휘두르기") }, { TEXT("BackJumpBreath"), TEXT("백점프 브레스") },
			{ TEXT("DiveSlam"), TEXT("고속 낙하") }, { TEXT("RushCombo"), TEXT("돌진 연속 공격") },
		};
		FString Pattern = AssetName;
		Pattern.RemoveFromStart(TEXT("DA_Dragon_Attack_"));
		const TCHAR* const* Name = Names.Find(Pattern);
		return Name ? *Name : Pattern;
	}

	TArray<FString> GetFirstPins(TConstArrayView<FBFTuningEntry> Entries)
	{
		TArray<FString> Pins;
		for (const FDial& Dial : Dials)
		{
			const FBFTuningEntry* Entry = !Dial.bPinnedAtFirst ? nullptr : Entries.FindByPredicate([&Dial](const FBFTuningEntry& Candidate)
			{
				return Candidate.GetAssetName() == Dial.Asset && Candidate.Property == Dial.Property;
			});
			if (Entry)
			{
				Pins.Add(Entry->GetId());
			}
		}
		Pins.Add(ChosenAttackPlayRate);
		return Pins;
	}

	TArray<TPair<FString, FString>> GetDials()
	{
		TArray<TPair<FString, FString>> Out;
		for (const FDial& Dial : Dials)
		{
			Out.Emplace(Dial.Asset, Dial.Property);
		}
		return Out;
	}
}
