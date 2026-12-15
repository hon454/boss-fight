#include "UI/BFHUD.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "BossFight.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Character/BFBossCharacter.h"
#include "Combat/BFLockOnComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "MVVMSubsystem.h"
#include "UI/BFBossHealthBarSettings.h"
#include "UI/BFBossHealthBarViewModel.h"
#include "UI/BFFlaskViewModel.h"
#include "UI/BFHealthBarViewModel.h"
#include "UI/BFLockOnReticleViewModel.h"
#include "UI/BFStaminaBarViewModel.h"
#include "View/MVVMView.h"

ABFHUD::ABFHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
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
	LockOnReticle = NewObject<UBFLockOnReticleViewModel>(this);
	LockOnReticle->Initialize(LockOnReticleSettings);
	BossHealthBar = NewObject<UBFBossHealthBarViewModel>(this);
	PlayerHUDWidget = CreateWidget<UUserWidget>(PlayerController, PlayerHUDWidgetClass);
	if (!PlayerHUDWidget)
	{
		return;
	}
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(PlayerHUDWidget);
	const bool bSet = View && View->SetViewModelByClass(PlayerHealthBar);
	const bool bStaminaSet = View && View->SetViewModelByClass(PlayerStaminaBar);
	const bool bFlaskSet = View && View->SetViewModelByClass(PlayerFlask);
	const bool bReticleSet = View && View->SetViewModelByClass(LockOnReticle);
	const bool bBossSet = View && View->SetViewModelByClass(BossHealthBar);
	PlayerHUDWidget->AddToViewport();
	UE_LOG(LogBossFight, Log, TEXT("BFHUD created widget=%s view=%s viewmodel_set=%d stamina_set=%d flask_set=%d reticle_set=%d boss_set=%d"), *GetNameSafe(PlayerHUDWidget), *GetNameSafe(View), bSet ? 1 : 0,
		bStaminaSet ? 1 : 0, bFlaskSet ? 1 : 0, bReticleSet ? 1 : 0, bBossSet ? 1 : 0);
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
	if (BossHealthBar)
	{
		BossHealthBar->Unbind();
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
	if (PlayerController && LockOnReticle)
	{
		UpdateLockOnReticle(*PlayerController, DeltaSeconds);
	}
	if (BossHealthBar)
	{
		UpdateBossHealthBar(DeltaSeconds);
	}
}

void ABFHUD::UpdateBossHealthBar(float DeltaSeconds)
{
	if (!BoundBoss.IsValid())
	{
		TActorIterator<ABFBossCharacter> It(GetWorld());
		ABFBossCharacter* Boss = It ? *It : nullptr;
		if (Boss || BoundBoss.IsStale())
		{
			BindToBoss(Boss);
		}
	}
	const ABFBossCharacter* Boss = BoundBoss.Get();
	const UBFBossCombatComponent* Combat = Boss ? Boss->GetCombat() : nullptr;
	const bool bWasVisible = BossHealthBar->IsVisible();
	BossHealthBar->Tick(DeltaSeconds);
	BossHealthBar->AdvancePresence(DeltaSeconds, Combat && Combat->IsEngaged(), Combat && Combat->IsDead());
	if (bWasVisible != BossHealthBar->IsVisible())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFHUD boss bar visible=%d fill=%.4f delayed=%.4f time=%.3f"), BossHealthBar->IsVisible() ? 1 : 0, BossHealthBar->GetFillPercent(),
			BossHealthBar->GetDelayedFillPercent(), GetWorld()->GetTimeSeconds());
	}
}

void ABFHUD::BindToBoss(ABFBossCharacter* Boss)
{
	BoundBoss = Boss;
	const UBFBossCombatComponent* Combat = Boss ? Boss->GetCombat() : nullptr;
	const UBFBossCombatSettings* CombatSettings = Combat ? Combat->GetSettings() : nullptr;
	BossHealthBar->BindBoss(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss), BossHealthBarSettings, CombatSettings ? CombatSettings->DisplayName : FText::GetEmpty());
	UE_LOG(LogBossFight, Log, TEXT("BFHUD bound boss=%s name=%s fill=%.4f height=%.2f"), *GetNameSafe(Boss), *BossHealthBar->GetBossName().ToString(), BossHealthBar->GetFillPercent(), BossHealthBar->GetBarHeight());
}

void ABFHUD::UpdateLockOnReticle(const APlayerController& PlayerController, float DeltaSeconds)
{
	const UBFLockOnComponent* LockOn = BoundLockOn.Get();
	LockOnReticle->Advance(DeltaSeconds, LockOn ? LockOn->GetPointLocation() : TOptional<FVector>());

	int32 ViewportX = 0;
	int32 ViewportY = 0;
	PlayerController.GetViewportSize(ViewportX, ViewportY);
	FVector2D ScreenPixels;
	const bool bProjected = PlayerController.ProjectWorldLocationToScreen(LockOnReticle->GetPointLocation(), ScreenPixels);
	LockOnReticle->Place(bProjected ? TOptional<FVector2D>(ScreenPixels) : TOptional<FVector2D>(), FVector2D(ViewportX, ViewportY), UWidgetLayoutLibrary::GetViewportScale(this));
}

void ABFHUD::BindToPawn(APawn* Pawn)
{
	BoundPawn = Pawn;
	BoundLockOn = Pawn ? Pawn->FindComponentByClass<UBFLockOnComponent>() : nullptr;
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
		PlayerFlask->Bind(ASC, UBFPlayerAttributeSet::GetFlaskChargesAttribute(), UBFPlayerAttributeSet::GetMaxFlaskChargesAttribute(), FlaskIconSettings);
		UE_LOG(LogBossFight, Log, TEXT("BFHUD flask charges=%d icon=%s"), PlayerFlask->GetCharges(), *GetNameSafe(PlayerFlask->GetIcon()));
	}
}
