#pragma once

#include "Combat/BFHitGrade.h"
#include "Engine/DataAsset.h"
#include "BFAttackDefinition.generated.h"

class UAnimMontage;

UENUM(BlueprintType)
enum class EBFAttackInput : uint8
{
	Light,
	Heavy
};

UENUM(BlueprintType)
enum class EBFAttackWeight : uint8
{
	Light,
	Medium
};

UENUM(BlueprintType)
enum class EBFDamageType : uint8
{
	Physical,
	Fire
};

UENUM(BlueprintType)
enum class EBFAttackContact : uint8
{
	Strike,
	Slash
};

UENUM(BlueprintType)
enum class EBFGuardHitSize : uint8
{
	Small,
	Large
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFAttackDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	const UBFAttackDefinition* GetNextAttack(EBFAttackInput Input) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = 0.0, Units = "s"))
	float MontageStartSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = 0.01))
	float PlayRate = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = 0.0))
	float AttackMultiplier = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage")
	EBFDamageType DamageType = EBFDamageType::Physical;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = 0.0))
	float StaminaCost = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Feel")
	EBFAttackWeight Weight = EBFAttackWeight::Light;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Feel")
	EBFAttackContact Contact = EBFAttackContact::Strike;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction")
	EBFHitGrade HitGrade = EBFHitGrade::Stagger;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guard", meta = (ClampMin = 0.0))
	float GuardStaminaCost = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guard")
	EBFGuardHitSize GuardHitSize = EBFGuardHitSize::Small;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combo")
	TObjectPtr<const UBFAttackDefinition> NextLightAttack;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combo")
	TObjectPtr<const UBFAttackDefinition> NextHeavyAttack;
};
