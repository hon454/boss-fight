#include "UI/BFMenuHUD.h"

#include "BossFight.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UI/BFMenuLayer.h"

namespace BFMenuHUDData
{
	constexpr int32 MenuLayerZOrder = 20;
	// A sound starts two or three audio updates after the call that plays it, and a map load holds the updates back. Without this wait the
	// confirm sound started only when the load was over, 1.2 s after the first press on Start.
	constexpr double OpenMapDelaySeconds = 0.1;

	// Takes every press and move before a widget or the game sees it. The releases go on, so no key stays held across the map change.
	class FBFMenuInputBlock : public IInputProcessor
	{
	public:
		virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
		virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent&) override { return true; }
		virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent&) override { return true; }
		virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent&) override { return true; }
		virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override { return true; }
		virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication&, const FPointerEvent&) override { return true; }
		virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication&, const FPointerEvent&, const FPointerEvent*) override { return true; }
		virtual const TCHAR* GetDebugName() const override { return TEXT("BFMenuInputBlock"); }
	};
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

void ABFMenuHUD::OpenMapAfterSound(const TSoftObjectPtr<UWorld>& Map)
{
	if (OpenMapTicker.IsValid())
	{
		return;
	}
	InputBlock = MakeShared<BFMenuHUDData::FBFMenuInputBlock>();
	FSlateApplication::Get().RegisterInputPreProcessor(InputBlock, EInputPreProcessorType::Overlay);
	// The ticker's own delay counts the frame before the call too, and after a long frame it would end at once.
	const double StartSeconds = FPlatformTime::Seconds();
	OpenMapTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Map, StartSeconds](float)
	{
		if (FPlatformTime::Seconds() - StartSeconds < BFMenuHUDData::OpenMapDelaySeconds)
		{
			return true;
		}
		StopWaitingForMap();
		HandleMapOpening();
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, Map);
		return false;
	}));
}

void ABFMenuHUD::StopWaitingForMap()
{
	FTSTicker::RemoveTicker(OpenMapTicker);
	OpenMapTicker.Reset();
	if (InputBlock && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputBlock);
	}
	InputBlock.Reset();
}

void ABFMenuHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopWaitingForMap();
	Super::EndPlay(EndPlayReason);
}

UBFMenuLayer* ABFMenuHUD::FindMenuLayer(const APlayerController* PlayerController)
{
	const ABFMenuHUD* HUD = PlayerController ? Cast<ABFMenuHUD>(PlayerController->GetHUD()) : nullptr;
	return HUD ? HUD->GetMenuLayer() : nullptr;
}
