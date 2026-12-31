#include "UI/BFTitleHUD.h"

#include "Audio/BFMusicComponent.h"
#include "BossFight.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "ShaderPipelineCache.h"
#include "UI/BFBlackCoverWidget.h"
#include "UI/BFMenuLayer.h"
#include "UI/BFShaderPrepRules.h"
#include "UI/BFTitleScreenViewModel.h"
#include "UI/BFTitleScreenWidget.h"
#include "UI/BFTitleSettings.h"

ABFTitleHUD::ABFTitleHUD()
{
	TitleMusic = CreateDefaultSubobject<UBFMusicComponent>(TEXT("TitleMusic"));
	TitleMusic->bOnTitle = true;
}

void ABFTitleHUD::BeginPlay()
{
	Super::BeginPlay();

	TitleScreen = NewObject<UBFTitleScreenViewModel>(this);
	TitleScreen->SetTexts(TitleSettings);
	TitleScreen->OnStartRequested.AddUObject(this, &ThisClass::HandleStartRequested);
	TitleScreen->OnQuitRequested.AddUObject(this, &ThisClass::HandleQuitRequested);
	UBFMenuLayer* Layer = GetMenuLayer();
	UBFTitleScreenViewModel* ViewModel = TitleScreen;
	const UBFTitleScreenWidget* Screen = Layer ? Layer->PushMenu<UBFTitleScreenWidget>(TitleScreenClass, [ViewModel](UBFTitleScreenWidget& Widget) { Widget.SetViewModel(ViewModel); }) : nullptr;
	if (TitleSettings && GetMapCover())
	{
		FBFResultBannerTiming Opening;
		Opening.FadeOutSeconds = TitleSettings->OpeningFadeSeconds;
		GetMapCover()->Cover(Opening);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFTitleHUD title screen=%s active=%d menus=%d settings=%s name='%s'"), *GetNameSafe(Screen), Screen && Screen->IsActivated() ? 1 : 0,
		Layer ? Layer->GetMenuCount() : 0, *GetNameSafe(TitleSettings), *TitleScreen->GetGameName().ToString());
}

void ABFTitleHUD::HandleStartRequested()
{
	const TSoftObjectPtr<UWorld> FightMap = TitleSettings ? TitleSettings->FightMap : TSoftObjectPtr<UWorld>();
	UE_LOG(LogBossFight, Log, TEXT("BFTitleHUD start requested map=%s"), *FightMap.ToString());
	if (!FightMap.IsNull() && !ShaderPrep && !IsMapClosing())
	{
		ShaderPrep = FShaderPrep{FPlatformTime::Seconds(), FShaderPipelineCache::NumPrecompilesRemaining()};
		UpdateShaderPrep();
	}
}

void ABFTitleHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ShaderPrep)
	{
		UpdateShaderPrep();
	}
}

void ABFTitleHUD::UpdateShaderPrep()
{
	const uint32 NumRemaining = FShaderPipelineCache::NumPrecompilesRemaining();
	const double Waited = FPlatformTime::Seconds() - ShaderPrep->StartSeconds;
	if (BFShaderPrepRules::ShouldWait(NumRemaining, Waited, TitleSettings->MaxShaderPrepSeconds))
	{
		TitleScreen->SetStartLabel(FText::Format(TitleSettings->ShaderPrepLabel, FText::AsPercent(BFShaderPrepRules::GetDoneShare(ShaderPrep->NumAtStart, NumRemaining))));
		return;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFTitleHUD shader prep waited=%.3f at start=%u left=%u"), Waited, ShaderPrep->NumAtStart, NumRemaining);
	ShaderPrep.Reset();
	TitleScreen->SetStartLabel(TitleSettings->StartLabel);
	OpenFight();
}

void ABFTitleHUD::OpenFight()
{
	TitleMusic->Leave();
	CloseAndOpenMap(TitleSettings->FightMap, TitleSettings->ClosingFadeSeconds);
}

void ABFTitleHUD::HandleQuitRequested()
{
	UE_LOG(LogBossFight, Log, TEXT("BFTitleHUD quit requested"));
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
}
