#include "UI/BFMenuHUD.h"

#include "BossFight.h"
#include "GameFramework/PlayerController.h"
#include "UI/BFMenuLayer.h"

namespace BFMenuHUDData
{
	constexpr int32 MenuLayerZOrder = 20;
}

void ABFMenuHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController)
	{
		return;
	}
	MenuLayer = CreateWidget<UBFMenuLayer>(PlayerController, UBFMenuLayer::StaticClass());
	if (MenuLayer)
	{
		MenuLayer->AddToViewport(BFMenuHUDData::MenuLayerZOrder);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFMenuHUD hud=%s menu layer=%s active=%d"), *GetClass()->GetName(), *GetNameSafe(MenuLayer), MenuLayer && MenuLayer->IsActivated() ? 1 : 0);
}

UBFMenuLayer* ABFMenuHUD::FindMenuLayer(const APlayerController* PlayerController)
{
	const ABFMenuHUD* HUD = PlayerController ? Cast<ABFMenuHUD>(PlayerController->GetHUD()) : nullptr;
	return HUD ? HUD->GetMenuLayer() : nullptr;
}
