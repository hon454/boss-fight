#pragma once

#include "Player/BFIntroRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "BFIntroSubsystem.generated.h"

class ABFBossCharacter;
class ABFPlayerCharacter;
class APlayerController;
class UBFBossIntroSettings;
class UBFIntroCameraPlayer;
struct FGameplayTag;

// The boss intro of the first meeting in a level (spec Q-008): notices the player, plays the take, and gives the fight back behind a black
// screen. Its end and a skip are one path. A retry ends it, and the level that opens next has a new one. The HUD reads it every frame.
UCLASS()
class BOSSFIGHT_API UBFIntroSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// The mark of a take's sequence where the boss wakes. Every take has it.
	static const TCHAR* const WakeMark;
	// The other marks (FBFBossIntroTake). A take may go without them.
	static const TCHAR* const EyeCutMark;
	static const TCHAR* const EyesOpenMark;
	static const TCHAR* const FullSpeedMark;

	// The boss waits for its intro from now on, if it has one. The start of a level with a local player does this by itself.
	bool Arm(ABFBossCharacter& Boss);
	// The boss took damage and lives. The intro looks at it at its next tick, when a blow that also killed the player has done both.
	void HandleBossDamaged(const ABFBossCharacter& Boss);
	// Darkens the screen and goes to the end. False when there is nothing to skip.
	bool TrySkip();
	// The intro is over, wherever it is: the player has control and view back at once. A retry calls it. The boss goes on with what it does,
	// at its own speed and with its own eyes.
	void EndForGood();

	EBFIntroPhase GetPhase() const { return Phase; }
	bool IsRunning() const { return BFIntroRules::IsRunning(Phase); }
	bool HoldsTheFight() const { return BFIntroRules::HoldsTheFight(Phase); }
	float GetDarkness() const { return Darkness; }
	const UBFIntroCameraPlayer* GetCamera() const { return Camera; }

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void OnWorldEndPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void UpdateWaiting();
	void Start(EBFIntroStart NewStart);
	void PlayTake();
	void FollowTake(float DeltaTime);
	void EnterBlack();
	void MoveEyes(float TakeSeconds) const;
	void PlayCues();
	void EndCues();
	void SettleBoss();
	void LetGoOfBoss();
	void Reveal();
	void GiveBackView();
	void Finish();
	void WakeBossWithoutIntro();
	void HoldPlayer(bool bHold);
	void SetPhase(EBFIntroPhase NewPhase);
	void SetBossTag(const FGameplayTag& Tag, bool bOn) const;
	bool IsPlayerDead() const;
	bool IsBossDead() const;
	ABFPlayerCharacter* GetPlayer() const;
	APlayerController* GetPlayerController() const;

	UPROPERTY()
	TObjectPtr<const UBFBossIntroSettings> Settings;

	UPROPERTY()
	TObjectPtr<UBFIntroCameraPlayer> Camera;

	TWeakObjectPtr<ABFBossCharacter> Boss;
	TWeakObjectPtr<ABFPlayerCharacter> HeldPlayer;
	EBFIntroPhase Phase = EBFIntroPhase::Done;
	EBFIntroStart StartKind = EBFIntroStart::None;
	float PhaseSeconds = 0.f;
	float Darkness = 0.f;
	float WakeSeconds = 0.f;
	float FullSpeedSeconds = 0.f;
	TOptional<float> EyeCutSeconds;
	TOptional<float> EyesOpenSeconds;
	double StartTime = 0.0;
	int32 NumCuesPlayed = 0;
	bool bBossDamaged = false;
	bool bSleepTimed = false;
	bool bWakeAsked = false;
	bool bAwakenTimed = false;
	bool bAtFullSpeed = false;
	bool bResumed = false;
	bool bAwakenSkipped = false;
};
