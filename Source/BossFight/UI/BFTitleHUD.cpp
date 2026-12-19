#include "UI/BFTitleHUD.h"

#include "BossFight.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/BFMenuLayer.h"
#include "UI/BFTitleScreenViewModel.h"
#include "UI/BFTitleScreenWidget.h"
#include "UI/BFTitleSettings.h"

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
	UE_LOG(LogBossFight, Log, TEXT("BFTitleHUD title screen=%s active=%d menus=%d settings=%s name='%s'"), *GetNameSafe(Screen), Screen && Screen->IsActivated() ? 1 : 0,
		Layer ? Layer->GetMenuCount() : 0, *GetNameSafe(TitleSettings), *TitleScreen->GetGameName().ToString());
}

void ABFTitleHUD::HandleStartRequested()
{
	const TSoftObjectPtr<UWorld> FightMap = TitleSettings ? TitleSettings->FightMap : TSoftObjectPtr<UWorld>();
	UE_LOG(LogBossFight, Log, TEXT("BFTitleHUD start requested map=%s"), *FightMap.ToString());
	if (!FightMap.IsNull())
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, FightMap);
	}
}

void ABFTitleHUD::HandleQuitRequested()
{
	UE_LOG(LogBossFight, Log, TEXT("BFTitleHUD quit requested"));
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
}
