#include "UI/BFMenuLayer.h"

#include "Blueprint/WidgetTree.h"
#include "Input/UIActionBindingHandle.h"

UBFMenuLayer::UBFMenuLayer(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bAutoActivate = true;
	// Activation focus stays on (the default): CommonUI looks for the leaf of the activatable tree only through widgets that support it, so
	// without it neither the layer's game input nor a menu's input would apply. With no menu open, the game input config puts the focus on
	// the game viewport.
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UBFMenuLayer::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!Stack)
	{
		Stack = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>(UCommonActivatableWidgetStack::StaticClass(), TEXT("MenuStack"));
		WidgetTree->RootWidget = Stack;
	}
}

UCommonActivatableWidget* UBFMenuLayer::GetTopMenu() const
{
	return Stack ? Stack->GetActiveWidget() : nullptr;
}

int32 UBFMenuLayer::GetMenuCount() const
{
	return Stack ? Stack->GetNumWidgets() : 0;
}

int32 UBFMenuLayer::GetActiveMenuCount() const
{
	return Stack ? Stack->GetWidgetList().FilterByPredicate([](const UCommonActivatableWidget* Menu) { return Menu && Menu->IsActivated(); }).Num() : 0;
}

bool UBFMenuLayer::HasMenu(const UCommonActivatableWidget* Menu) const
{
	return Stack && Menu && Stack->GetWidgetList().Contains(Menu);
}

void UBFMenuLayer::RemoveMenu(UCommonActivatableWidget& Menu)
{
	if (Stack)
	{
		Stack->RemoveWidget(Menu);
	}
}

void UBFMenuLayer::CloseAllMenus()
{
	if (Stack)
	{
		Stack->ClearWidgets();
	}
}

TOptional<FUIInputConfig> UBFMenuLayer::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Game, EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown);
}
