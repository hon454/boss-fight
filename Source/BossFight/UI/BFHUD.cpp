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
#include "AbilitySystem/BFGameplayTags.h"
#include "Player/BFFightFlowSubsystem.h"
#include "UI/BFBossHealthBarSettings.h"
#include "UI/BFBossHealthBarViewModel.h"
#include "UI/BFFlaskViewModel.h"
#include "UI/BFHealthBarViewModel.h"
#include "UI/BFLockOnReticleViewModel.h"
#include "UI/BFMenuLayer.h"
#include "UI/BFResultBannerRules.h"
#include "UI/BFResultBannerViewModel.h"
#include "UI/BFResultMenuViewModel.h"
#include "UI/BFResultMenuWidget.h"
#include "UI/BFResultSettings.h"
#include "UI/BFStaminaBarViewModel.h"
#include "View/MVVMView.h"

namespace BFHUDData
{
	constexpr int32 PlayerHUDZOrder = 0;
	constexpr int32 ResultBannerZOrder = 10;
	constexpr int32 MenuLayerZOrder = 20;
}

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
	if (!PlayerController)
	{
		return;
	}
	CreateMenuLayer(*PlayerController);
	CreateResultScreen(*PlayerController);
	if (!PlayerHUDWidgetClass)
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
	PlayerHUDWidget->AddToViewport(BFHUDData::PlayerHUDZOrder);
	UE_LOG(LogBossFight, Log, TEXT("BFHUD created widget=%s view=%s viewmodel_set=%d stamina_set=%d flask_set=%d reticle_set=%d boss_set=%d"), *GetNameSafe(PlayerHUDWidget), *GetNameSafe(View), bSet ? 1 : 0,
		bStaminaSet ? 1 : 0, bFlaskSet ? 1 : 0, bReticleSet ? 1 : 0, bBossSet ? 1 : 0);
	BindToPawn(PlayerController->GetPawn());
}

void ABFHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	BindPlayerDeath(nullptr);
	if (UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>())
	{
		FightFlow->OnBossDefeated.RemoveAll(this);
		FightFlow->OnRetryStarted.RemoveAll(this);
	}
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

	const APlayerController* PlayerController = GetOwningPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (Pawn != BoundPawn.Get())
	{
		BindToPawn(Pawn);
	}
	UpdateResult(DeltaSeconds);
	if (!PlayerHealthBar)
	{
		return;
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
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	BindPlayerDeath(ASC);
	if (!PlayerHealthBar)
	{
		return;
	}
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

UBFMenuLayer* ABFHUD::FindMenuLayer(const APlayerController* PlayerController)
{
	const ABFHUD* HUD = PlayerController ? Cast<ABFHUD>(PlayerController->GetHUD()) : nullptr;
	return HUD ? HUD->GetMenuLayer() : nullptr;
}

void ABFHUD::CreateMenuLayer(APlayerController& PlayerController)
{
	MenuLayer = CreateWidget<UBFMenuLayer>(&PlayerController, UBFMenuLayer::StaticClass());
	if (MenuLayer)
	{
		MenuLayer->AddToViewport(BFHUDData::MenuLayerZOrder);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFHUD menu layer=%s active=%d"), *GetNameSafe(MenuLayer), MenuLayer && MenuLayer->IsActivated() ? 1 : 0);
}

void ABFHUD::CreateResultScreen(APlayerController& PlayerController)
{
	ResultBanner = NewObject<UBFResultBannerViewModel>(this);
	ResultMenu = NewObject<UBFResultMenuViewModel>(this);
	ResultMenu->SetRetryLabel(ResultSettings ? ResultSettings->RetryLabel : FText::GetEmpty());
	ResultMenu->OnRetryRequested.AddUObject(this, &ThisClass::HandleRetryRequested);
	if (ResultBannerWidgetClass)
	{
		ResultBannerWidget = CreateWidget<UUserWidget>(&PlayerController, ResultBannerWidgetClass);
	}
	UMVVMView* View = ResultBannerWidget ? UMVVMSubsystem::GetViewFromUserWidget(ResultBannerWidget) : nullptr;
	const bool bSet = View && View->SetViewModelByClass(ResultBanner);
	if (ResultBannerWidget)
	{
		ResultBannerWidget->AddToViewport(BFHUDData::ResultBannerZOrder);
	}
	if (UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>())
	{
		FightFlow->OnBossDefeated.AddUObject(this, &ThisClass::HandleBossDefeated);
		FightFlow->OnRetryStarted.AddUObject(this, &ThisClass::HandleRetryStarted);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFHUD result banner widget=%s viewmodel_set=%d menu_class=%s settings=%s"), *GetNameSafe(ResultBannerWidget), bSet ? 1 : 0,
		*GetNameSafe(ResultMenuClass.Get()), *GetNameSafe(ResultSettings));
}

void ABFHUD::BindPlayerDeath(UAbilitySystemComponent* ASC)
{
	if (UAbilitySystemComponent* Old = DeathWatchedASC.Get())
	{
		Old->RegisterGameplayTagEvent(BFGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).Remove(DeathWatchHandle);
	}
	DeathWatchedASC = ASC;
	DeathWatchHandle.Reset();
	if (ASC)
	{
		DeathWatchHandle = ASC->RegisterGameplayTagEvent(BFGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &ThisClass::HandlePlayerDeadTagChanged);
	}
}

void ABFHUD::HandlePlayerDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0)
	{
		StartResult(BFResultBannerRules::GetPhaseAfterPlayerDeath(ResultPhase));
	}
}

void ABFHUD::HandleBossDefeated(ABFBossCharacter& Boss)
{
	const UAbilitySystemComponent* PlayerASC = DeathWatchedASC.Get();
	if (!BFResultBannerRules::ShouldStartVictory(ResultPhase, PlayerASC && PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead)))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFResult victory skipped: the player is dead boss=%s"), *Boss.GetName());
		return;
	}
	StartResult(EBFResultPhase::Victory);
}

void ABFHUD::HandleRetryStarted(int32 RetryCount)
{
	if (ResultPhase == EBFResultPhase::Death && ResultBanner && ResultBanner->IsVisible())
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFResult death banner still on screen at the retry elapsed=%.3f total=%.3f: the banner must end before the respawn"),
			ResultBanner->GetElapsedSeconds(), BFResultBannerRules::GetTotalSeconds(ResultBanner->GetTiming()));
	}
	if (ResultBanner)
	{
		ResultBanner->Stop();
	}
	if (MenuLayer)
	{
		MenuLayer->CloseAllMenus();
	}
	UE_LOG(LogBossFight, Log, TEXT("BFResult cleared at retry=%d phase=%d"), RetryCount, static_cast<int32>(ResultPhase));
	ResultPhase = EBFResultPhase::None;
	ResultPhaseSeconds = 0.f;
}

void ABFHUD::HandleRetryRequested()
{
	UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>();
	UE_LOG(LogBossFight, Log, TEXT("BFResult retry requested flow=%s phase=%d"), *GetNameSafe(FightFlow), static_cast<int32>(ResultPhase));
	if (FightFlow)
	{
		FightFlow->StartRetry();
	}
}

void ABFHUD::StartResult(EBFResultPhase NewPhase)
{
	if (MenuLayer)
	{
		MenuLayer->CloseAllMenus();
	}
	ResultPhase = NewPhase;
	ResultPhaseSeconds = 0.f;
	const FBFResultBannerStyle* Style = !ResultSettings ? nullptr : NewPhase == EBFResultPhase::Death ? &ResultSettings->DeathBanner : &ResultSettings->VictoryBanner;
	if (ResultBanner && Style)
	{
		ResultBanner->Play(*Style);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFResult start phase=%d text='%s' total=%.3f time=%.4f frame=%llu"), static_cast<int32>(NewPhase), Style ? *Style->Text.ToString() : TEXT(""),
		Style ? BFResultBannerRules::GetTotalSeconds(Style->GetTiming()) : 0.f, GetWorld()->GetTimeSeconds(), GFrameCounter);
}

void ABFHUD::UpdateResult(float DeltaSeconds)
{
	if (ResultPhase == EBFResultPhase::None || !ResultBanner)
	{
		return;
	}
	ResultPhaseSeconds += DeltaSeconds;
	const bool bWasVisible = ResultBanner->IsVisible();
	ResultBanner->Advance(DeltaSeconds);
	if (bWasVisible != ResultBanner->IsVisible())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFResult banner visible=%d phase=%d elapsed=%.3f time=%.4f"), ResultBanner->IsVisible() ? 1 : 0, static_cast<int32>(ResultPhase),
			ResultPhaseSeconds, GetWorld()->GetTimeSeconds());
	}
	if (ResultSettings && BFResultBannerRules::ShouldOpenMenu(ResultPhase, ResultBanner->GetTiming(), ResultSettings->MenuDelaySeconds, ResultPhaseSeconds))
	{
		OpenResultMenu();
	}
}

void ABFHUD::OpenResultMenu()
{
	ResultPhase = EBFResultPhase::VictoryMenu;
	UBFResultMenuViewModel* ViewModel = ResultMenu;
	UBFResultMenuWidget* Menu = MenuLayer ? MenuLayer->PushMenu<UBFResultMenuWidget>(ResultMenuClass, [ViewModel](UBFResultMenuWidget& Widget) { Widget.SetViewModel(ViewModel); }) : nullptr;
	UE_LOG(LogBossFight, Log, TEXT("BFResult menu opened menu=%s active=%d menus=%d time=%.4f"), *GetNameSafe(Menu), Menu && Menu->IsActivated() ? 1 : 0,
		MenuLayer ? MenuLayer->GetMenuCount() : 0, GetWorld()->GetTimeSeconds());
}
