#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BFCheatSubsystem.generated.h"

class ABFBossCharacter;
class ABFPlayerCharacter;
class UAbilitySystemComponent;
class UBFBossAttackDefinition;

enum class EBFInvulnerability : uint8
{
	Off,
	// The hits land, with their reactions and sounds, and take no HP.
	NoDamage,
	// The hits pass through, as in the dodge.
	NoHit
};

// Everything the cheats of the tuning panel and of the console do. The cheats that stay on outlive a retry and end with the world.
UCLASS()
class BOSSFIGHTTUNING_API UBFCheatSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// The cheats that are console variables of the game.
	static const TCHAR* const WaiveStaminaCost;
	static const TCHAR* const StepTurn;
	static const TArray<const TCHAR*> HitOverlays;

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	bool SetPlayerHP(float HP);
	bool SetPlayerStamina(float Stamina);
	bool FillPlayer();
	bool KillPlayer();
	void SetInvulnerability(EBFInvulnerability NewInvulnerability);
	EBFInvulnerability GetInvulnerability() const { return Invulnerability; }
	void SetStaminaUnlimited(bool bUnlimited);
	bool IsStaminaUnlimited() const;
	void SetFlaskUnlimited(bool bUnlimited);
	bool IsFlaskUnlimited() const { return bFlaskUnlimited; }

	bool SetBossHP(float HP);
	bool FillBoss();
	bool KillBoss();
	void SetBossUndying(bool bUndying);
	bool IsBossUndying() const { return bBossUndying; }
	bool SetBossHeldStill(bool bHeldStill);
	bool IsBossHeldStill() const { return bBossHeldStill; }

	void SetGameSpeed(float Speed);
	float GetGameSpeed() const { return GameSpeed; }
	void SetHitsShown(bool bShown);
	bool AreHitsShown() const;
	// Off, the locked-on knight turns with the lock-on point all the time.
	void SetStepTurnOn(bool bOn);
	bool IsStepTurnOn() const;
	bool SkipIntro();

	// The boss then does only this attack, with its usual rest between two. Null lets it fight again.
	void RepeatAttack(const UBFBossAttackDefinition* Attack);
	const UBFBossAttackDefinition* GetRepeatedAttack() const { return RepeatedAttack; }
	bool BackToStart();

	// The names for the panel and for the exported JSON.
	TArray<FString> GetActiveNames() const;
	// Empty while no attack repeats.
	FString GetRepeatName() const;

	ABFPlayerCharacter* FindPlayer() const;
	ABFBossCharacter* FindBoss() const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UAbilitySystemComponent* FindPlayerASC() const;
	UAbilitySystemComponent* FindBossASC() const;
	void ApplyToCharacters();
	void UpdateBossTree();
	void StopBossTree(ABFBossCharacter& Boss);
	void StartBossTree(ABFBossCharacter& Boss);
	void UpdateRepeat();

	UPROPERTY(Transient)
	TObjectPtr<const UBFBossAttackDefinition> RepeatedAttack;

	EBFInvulnerability Invulnerability = EBFInvulnerability::Off;
	bool bFlaskUnlimited = false;
	bool bBossUndying = false;
	bool bBossHeldStill = false;
	bool bTreeStoppedByCheat = false;
	bool bSkipsAwakening = false;
	float GameSpeed = 1.f;
	float NextRepeatTime = 0.f;
	bool bRepeatedAttackRan = false;
	TWeakObjectPtr<UAbilitySystemComponent> UntouchableASC;
	TMap<FString, FString> VariablesAtStart;
};
