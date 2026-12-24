#include "BFTuningInput.h"

#include "BossFightTuning.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Player/BFPlayerController.h"
#include "UI/BFMenuHUD.h"
#include "UI/BFMenuLayer.h"

bool FBFTuningInput::IsMenuOpen(const UWorld& World)
{
	const UBFMenuLayer* Layer = ABFMenuHUD::FindMenuLayer(World.GetFirstPlayerController());
	return Layer && Layer->GetActiveMenuCount() > 0;
}

// CommonUI applies the leaf widget's config again each time a menu opens or closes, so the panel looks each frame and not once.
void FBFTuningInput::Update(const UWorld& World, bool bPanelWantsControl)
{
	ABFPlayerController* Controller = Cast<ABFPlayerController>(World.GetFirstPlayerController());
	ULocalPlayer* LocalPlayer = Controller ? Controller->GetLocalPlayer() : nullptr;
	UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
	if (!Router || !LocalPlayer->ViewportClient)
	{
		bHasControl = false;
		return;
	}
	const bool bChanged = bHasControl != bPanelWantsControl;
	bHasControl = bPanelWantsControl;
	if (bChanged)
	{
		Controller->SetPawnInputHeld(EBFInputHoldReason::Tuning, bHasControl);
		UE_LOG(LogBFTuning, Log, TEXT("BFTuning control=%s menu=%d frame=%llu"), bHasControl ? TEXT("panel") : TEXT("game"), IsMenuOpen(World) ? 1 : 0, GFrameCounter);
	}
	if (IsMenuOpen(World))
	{
		return;
	}
	if (bHasControl && LocalPlayer->ViewportClient->GetMouseCaptureMode() != EMouseCaptureMode::NoCapture)
	{
		Router->SetActiveUIInputConfig(FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::NoCapture));
	}
	else if (bChanged && !bHasControl)
	{
		const UBFMenuLayer* Layer = ABFMenuHUD::FindMenuLayer(Controller);
		const TOptional<FUIInputConfig> GameConfig = Layer ? Layer->GetDesiredInputConfig() : TOptional<FUIInputConfig>();
		Router->SetActiveUIInputConfig(GameConfig.Get(FUIInputConfig(ECommonInputMode::Game, EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown)));
	}
}
