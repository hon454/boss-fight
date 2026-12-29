#pragma once

#include "BFFightBotRecord.h"
#include "BFFightBotRules.h"
#include "GameplayTagContainer.h"
#include "Math/RandomStream.h"
#include "Subsystems/WorldSubsystem.h"
#include "BFFightBotSubsystem.generated.h"

class ABFBossCharacter;
class ABFHUD;
class ABFPlayerCharacter;
class ABFPlayerController;
class UBFCheatSubsystem;
class UBFFightFlowSubsystem;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
struct FInputActionValue;

enum class EBFFightBotPhase : uint8
{
	// On the way to the boss, through the intro and the awakening.
	Meeting,
	Fighting,
	// The result screen, up to its retry.
	Result,
	Done
};

struct FBFFightBotOptions
{
	// -BFFightBot or -BFFightBot=<fights>. Unset without it.
	static TOptional<FBFFightBotOptions> Read(const TCHAR* CommandLine);

	int32 NumFights = 5;
	int32 Seed = 1;
	FString RecordFile;
	FString Commit;
	FString Note;
	// The engine's own CSV of each fight, next to the record.
	bool bCsv = false;
	// The bot never attacks: a check of the stall.
	bool bHoldsAttacks = false;
};

// Fights the boss by itself through the player's own input, writes what happened and ends the game (Tools/Run-FightBot.ps1). It is only
// there when the command line asks for it.
UCLASS()
class BOSSFIGHTTUNING_API UBFFightBotSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	enum class EExitCode : uint8
	{
		Finished = 0,
		Stuck = 2,
		NeverLost = 4,
		NoRecord = 5
	};

	// What the bot looks at. Without all of it the bot waits, and the stall ends the wait.
	struct FScene
	{
		bool IsComplete() const { return ListMissing().IsEmpty(); }
		FString ListMissing() const;

		ABFPlayerController* Controller = nullptr;
		ABFPlayerCharacter* Player = nullptr;
		ABFBossCharacter* Boss = nullptr;
		ABFHUD* HUD = nullptr;
		UBFFightFlowSubsystem* Flow = nullptr;
		UBFCheatSubsystem* Cheats = nullptr;
		UEnhancedInputLocalPlayerSubsystem* Input = nullptr;
	};

	FScene FindScene() const;
	double GetNow() const;
	void StartRound(const FScene& Scene);
	void StartFight(const FScene& Scene);
	void RecordFrame();
	void LookAtFight(const FScene& Scene);
	void EndFight(const TCHAR* Result);
	void UpdateResult(const FScene& Scene);
	void CheckStall(const FScene& Scene);
	void Finish(const TCHAR* Result, EExitCode ExitCode);
	void ExitGame();
	bool Save();
	void ReadSettings();
	void FindUnusedAttacks();

	void WriteCsv(const FScene& Scene) const;

	void Act(const FScene& Scene, float DeltaSeconds);
	void LookToward(const FScene& Scene, float YawOff, bool bLockOn, float DeltaSeconds);
	void LetGo(const FScene& Scene);
	void HoldButton(const FScene& Scene, const FGameplayTag& InputTag, bool bHold);
	void HoldStick(const FScene& Scene, const FGameplayTag& InputTag, const FVector2D& Value);
	const UInputAction* FindAction(const FScene& Scene, const FGameplayTag& InputTag) const;
	FBFFightBotView MakeView(const FScene& Scene) const;

	FBFFightBotOptions Options;
	FBFFightBotRecord Record;
	FBFFightBotPlan Plan;
	FRandomStream Random;
	EBFFightBotPhase Phase = EBFFightBotPhase::Meeting;
	EExitCode Code = EExitCode::Finished;
	bool bRoundStarted = false;
	bool bHasLost = false;
	bool bSettingsRead = false;
	double RoundStart = 0.0;
	double BossHPFellAt = 0.0;
	double NextLockOn = 0.0;
	float LookTilt = 0.f;
	// Unset while the opening or the intro covers the screen.
	TOptional<double> ScreenClearSince;
	bool bHasMoved = false;
	double LastFrameStart = 0.0;
	TSet<FGameplayTag> HeldButtons;

	// From the frame before.
	FBFFightBotLook Look;
	double AttackStart = 0.0;
};
