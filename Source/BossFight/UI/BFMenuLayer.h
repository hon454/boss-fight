#pragma once

#include "CommonActivatableWidget.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "BFMenuLayer.generated.h"

// The layer menu screens go on (ADR 0011). It stays active under the game and asks for game input; a menu pushed on its stack
// is the leaf of the activatable tree, so the menu's own input config wins while it is open and the game's comes back when it
// closes. The layer has no asset: its only child is the stack.
UCLASS()
class BOSSFIGHT_API UBFMenuLayer : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UBFMenuLayer(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	// Creates the menu (or takes it from the stack's pool), runs Init on it before it activates, and shows it on top.
	template <typename MenuT = UCommonActivatableWidget>
	MenuT* PushMenu(TSubclassOf<MenuT> MenuClass, TFunctionRef<void(MenuT&)> Init = [](MenuT&) {})
	{
		return Stack && MenuClass ? Stack->AddWidget<MenuT>(MenuClass, Init) : nullptr;
	}

	UCommonActivatableWidget* GetTopMenu() const;
	int32 GetMenuCount() const;
	void CloseAllMenus();

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UCommonActivatableWidgetStack> Stack;
};
