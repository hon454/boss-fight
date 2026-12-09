#include "UI/BFHUD.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "BossFight.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "MVVMSubsystem.h"
#include "UI/BFHealthBarViewModel.h"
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
	PlayerHUDWidget = CreateWidget<UUserWidget>(PlayerController, PlayerHUDWidgetClass);
	if (!PlayerHUDWidget)
	{
		return;
	}
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(PlayerHUDWidget);
	const bool bSet = View && View->SetViewModelByClass(PlayerHealthBar);
	PlayerHUDWidget->AddToViewport();
	UE_LOG(LogBossFight, Log, TEXT("BFHUD created widget=%s view=%s viewmodel_set=%d"), *GetNameSafe(PlayerHUDWidget), *GetNameSafe(View), bSet ? 1 : 0);
	BindToPawn(PlayerController->GetPawn());
}

void ABFHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PlayerHealthBar)
	{
		PlayerHealthBar->Unbind();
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
}
