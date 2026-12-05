#include "Character/BFPlayerCharacter.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Input/BFInputBinding.h"

ABFPlayerCharacter::ABFPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	CombatAttributes = CreateDefaultSubobject<UBFCombatAttributeSet>(TEXT("CombatAttributes"));
	PlayerAttributes = CreateDefaultSubobject<UBFPlayerAttributeSet>(TEXT("PlayerAttributes"));
}

void ABFPlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	const APlayerController* PlayerController = Cast<APlayerController>(Controller);
	if (!PlayerController || !DefaultMappingContext)
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void ABFPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput || !InputConfig)
	{
		return;
	}

	BFInputBinding::BindAbilityInputTags(*EnhancedInput, *InputConfig, this, &ThisClass::InputTagPressed, &ThisClass::InputTagReleased);
}

void ABFPlayerCharacter::InputTagPressed(FGameplayTag InputTag)
{
	GetBFAbilitySystemComponent()->AbilityInputTagPressed(InputTag);
}

void ABFPlayerCharacter::InputTagReleased(FGameplayTag InputTag)
{
	GetBFAbilitySystemComponent()->AbilityInputTagReleased(InputTag);
}
