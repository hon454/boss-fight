#include "UI/BFHUD.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "BossFight.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "MVVMSubsystem.h"
#include "UI/BFFlaskViewModel.h"
#include "UI/BFHealthBarViewModel.h"
#include "UI/BFStaminaBarViewModel.h"
#include "View/MVVMView.h"

ABFHUD::ABFHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
}

void ABFHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController || !PlayerHUDWidgetClass)
	{
		return;
	}
	PlayerHealthBar = NewObject<UBFHealthBarViewModel>(this);
	PlayerStaminaBar = NewObject<UBFStaminaBarViewModel>(this);
	PlayerFlask = NewObject<UBFFlaskViewModel>(this);
	PlayerHUDWidget = CreateWidget<UUserWidget>(PlayerController, PlayerHUDWidgetClass);
	if (!PlayerHUDWidget)
	{
		return;
	}
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(PlayerHUDWidget);
	const bool bSet = View && View->SetViewModelByClass(PlayerHealthBar);
	const bool bStaminaSet = View && View->SetViewModelByClass(PlayerStaminaBar);
	const bool bFlaskSet = View && View->SetViewModelByClass(PlayerFlask);
	PlayerHUDWidget->AddToViewport();
	UE_LOG(LogBossFight, Log, TEXT("BFHUD created widget=%s view=%s viewmodel_set=%d stamina_set=%d flask_set=%d"), *GetNameSafe(PlayerHUDWidget), *GetNameSafe(View), bSet ? 1 : 0,
		bStaminaSet ? 1 : 0, bFlaskSet ? 1 : 0);
	BindToPawn(PlayerController->GetPawn());
}

void ABFHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PlayerHealthBar)
	{
		PlayerHealthBar->Unbind();
	}
	if (PlayerStaminaBar)
	{
		PlayerStaminaBar->Unbind();
	}
	if (PlayerFlask)
	{
		PlayerFlask->Unbind();
	}
	Super::EndPlay(EndPlayReason);
}

void ABFHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!PlayerHealthBar)
	{
		return;
	}
	const APlayerController* PlayerController = GetOwningPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (Pawn != BoundPawn.Get())
	{
		BindToPawn(Pawn);
	}
	PlayerHealthBar->Tick(DeltaSeconds);
	if (PlayerStaminaBar)
	{
		PlayerStaminaBar->Tick(DeltaSeconds);
	}
}

void ABFHUD::BindToPawn(APawn* Pawn)
{
	BoundPawn = Pawn;
	if (!PlayerHealthBar)
	{
		return;
	}
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	PlayerHealthBar->Bind(ASC, UBFCombatAttributeSet::GetHPAttribute(), UBFCombatAttributeSet::GetMaxHPAttribute(), PlayerHealthBarSettings);
	UE_LOG(LogBossFight, Log, TEXT("BFHUD bound pawn=%s fill=%.4f length=%.2f height=%.2f"), *GetNameSafe(Pawn), PlayerHealthBar->GetFillPercent(), PlayerHealthBar->GetBarLength(),
		PlayerHealthBar->GetBarHeight());
	if (PlayerStaminaBar)
	{
		PlayerStaminaBar->Bind(ASC, UBFPlayerAttributeSet::GetStaminaAttribute(), UBFPlayerAttributeSet::GetMaxStaminaAttribute(), PlayerStaminaBarSettings);
		UE_LOG(LogBossFight, Log, TEXT("BFHUD stamina fill=%.4f length=%.2f height=%.2f"), PlayerStaminaBar->GetFillPercent(), PlayerStaminaBar->GetBarLength(), PlayerStaminaBar->GetBarHeight());
	}
	if (PlayerFlask)
	{
		PlayerFlask->Bind(ASC, UBFPlayerAttributeSet::GetFlaskChargesAttribute());
		UE_LOG(LogBossFight, Log, TEXT("BFHUD flask charges=%d"), PlayerFlask->GetCharges());
	}
}
