#include "UI/BFMenuScreenWidget.h"

#include "BossFight.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Input/UIActionBindingHandle.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UI/BFMenuSelectionRules.h"
#include "UI/BFMenuSoundSettings.h"
#include "UI/BFTextButton.h"

FBFOnMenuSound UBFMenuScreenWidget::OnMenuSound;

void UBFMenuScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// A user widget takes no pointer of its own by default, so a press beside the buttons would go past the menu to the viewport.
	SetVisibility(ESlateVisibility::Visible);
	WidgetTree->ForEachWidget([this](UWidget* Widget)
	{
		if (UBFTextButton* Button = Cast<UBFTextButton>(Widget))
		{
			Buttons.Add(Button);
			Button->OnFocusReceived().AddUObject(this, &ThisClass::HandleButtonFocused, MakeWeakObjectPtr(Button));
			Button->OnReleased().AddUObject(this, &ThisClass::HandleButtonReleased, MakeWeakObjectPtr(Button));
			Button->OnClicked().AddUObject(this, &ThisClass::HandleButtonClicked, MakeWeakObjectPtr(Button));
		}
	});
}

void UBFMenuScreenWidget::NativeOnActivated()
{
	LastSelectedButton.Reset();
	CursorPosition.Reset();
	bMoveSoundWaits = false;
	StopWatching();
	FSlateApplication::Get().OnFocusChanging().AddUObject(this, &ThisClass::HandleFocusChanging);
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer))
	{
		Input->OnInputMethodChangedNative.AddUObject(this, &ThisClass::HandleInputMethodChanged);
	}
	if (const UCommonUIActionRouterBase* Router = ULocalPlayer::GetSubsystem<UCommonUIActionRouterBase>(LocalPlayer))
	{
		Router->OnActiveInputConfigChanged().AddUObject(this, &ThisClass::HandleInputConfigChanged);
	}
	Super::NativeOnActivated();
}

void UBFMenuScreenWidget::NativeOnDeactivated()
{
	StopWatching();
	Super::NativeOnDeactivated();
}

void UBFMenuScreenWidget::NativeDestruct()
{
	StopWatching();
	Super::NativeDestruct();
}

void UBFMenuScreenWidget::StopWatching()
{
	FTSTicker::RemoveTicker(RestoreHandle);
	RestoreHandle.Reset();
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnFocusChanging().RemoveAll(this);
	}
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer))
	{
		Input->OnInputMethodChangedNative.RemoveAll(this);
	}
	if (const UCommonUIActionRouterBase* Router = ULocalPlayer::GetSubsystem<UCommonUIActionRouterBase>(LocalPlayer))
	{
		Router->OnActiveInputConfigChanged().RemoveAll(this);
	}
}

UWidget* UBFMenuScreenWidget::NativeGetDesiredFocusTarget() const
{
	return FindButtonToSelect();
}

UBFTextButton* UBFMenuScreenWidget::FindButtonToSelect() const
{
	for (UBFTextButton* Button : { LastSelectedButton.Get(), GetFirstButton() })
	{
		if (Button && Button->IsFocusable() && Button->GetIsEnabled())
		{
			return Button;
		}
	}
	return nullptr;
}

bool UBFMenuScreenWidget::HasButtonFocus(const UBFTextButton& Button) const
{
	APlayerController* Player = GetOwningPlayer();
	return Button.HasUserFocus(Player) || Button.HasUserFocusedDescendants(Player);
}

void UBFMenuScreenWidget::HandleButtonFocused(TWeakObjectPtr<UBFTextButton> Button)
{
	const bool bMoved = IsActivated() && BFMenuSelectionRules::IsSelectionMove(LastSelectedButton.Get(), Button.Get());
	LastSelectedButton = Button;
	if (bMoved)
	{
		bMoveSoundWaits = Button->IsPressed();
		if (!bMoveSoundWaits)
		{
			PlayMenuSound(EBFMenuSound::Move);
		}
	}
}

// Slate lets the button go before it handles the click, and a click is a release over the button.
void UBFMenuScreenWidget::HandleButtonReleased(TWeakObjectPtr<UBFTextButton> Button)
{
	if (bMoveSoundWaits && IsActivated() && !Button->IsHovered())
	{
		PlayMenuSound(EBFMenuSound::Move);
	}
	bMoveSoundWaits = false;
}

// The derived menus bind their own handlers after this one and a delegate calls the last bound first, so the menu may already be closing.
void UBFMenuScreenWidget::HandleButtonClicked(TWeakObjectPtr<UBFTextButton> Button)
{
	PlayMenuSound(Button == GetCancelButton() ? EBFMenuSound::Cancel : EBFMenuSound::Confirm);
}

void UBFMenuScreenWidget::PlayMenuSound(EBFMenuSound Which) const
{
	const FBFMenuSoundStyle* Style = MenuSounds ? &MenuSounds->GetStyle(Which) : nullptr;
	if (!Style || !Style->Sound)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFMenuSound %s has no sound %d settings=%s"), *GetName(), static_cast<int32>(Which), *GetNameSafe(MenuSounds));
		return;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFMenuSound %s plays %s volume=%.2f seconds=%.3f paused=%d"), *GetName(), *Style->Sound->GetName(), Style->Volume, Style->Sound->GetDuration(),
		UGameplayStatics::IsGamePaused(this) ? 1 : 0);
	OnMenuSound.Broadcast(*this, Which);
	// A UI sound also plays in a paused game. One that persists plays on through the map change that Start and Return to Title begin.
	constexpr bool bPersistAcrossLevelTransition = true;
	UGameplayStatics::SpawnSound2D(this, Style->Sound, Style->Volume, 1.f, 0.f, nullptr, bPersistAcrossLevelTransition);
}

FReply UBFMenuScreenWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const FVector2D Position = FVector2D(InMouseEvent.GetScreenSpacePosition());
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	const bool bMoved = Input && BFMenuSelectionRules::IsMouseMove(CursorPosition, Position, Input->GetCurrentInputType());
	CursorPosition = Position;
	if (bMoved && IsActivated())
	{
		for (UBFTextButton* Button : Buttons)
		{
			if (Button->IsHovered() && Button->IsFocusable() && !HasButtonFocus(*Button))
			{
				Button->SetFocus();
			}
		}
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UBFMenuScreenWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const UBFTextButton* Button = IsActivated() ? FindButtonToSelect() : nullptr;
	const TSharedPtr<SWidget> ButtonWidget = Button ? Button->GetCachedWidget() : nullptr;
	if (!ButtonWidget)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	// The reply has to name who gets the focus: Slate gives the focus of a press that names nobody to the widget under the cursor. The focus
	// lies on a widget inside the button, and naming that one leaves it untouched.
	const TSharedPtr<SWidget> Focused = HasButtonFocus(*Button) ? FSlateApplication::Get().GetUserFocusedWidget(InMouseEvent.GetUserIndex()) : nullptr;
	return FReply::Handled().SetUserFocus(Focused ? Focused.ToSharedRef() : ButtonWidget.ToSharedRef(), EFocusCause::Mouse);
}

void UBFMenuScreenWidget::HandleInputMethodChanged(ECommonInputType InputType)
{
	// Between the pad and the mouse CommonUI swaps the cursor, and the new one can lie anywhere.
	CursorPosition.Reset();
}

void UBFMenuScreenWidget::HandleInputConfigChanged(const FUIInputConfig InputConfig)
{
	// CommonUI puts the cursor in the middle of the screen when it shows it again.
	CursorPosition.Reset();
}

void UBFMenuScreenWidget::HandleFocusChanging(const FFocusEvent& FocusEvent, const FWeakWidgetPath& OldPath, const TSharedPtr<SWidget>& OldWidget, const FWidgetPath& NewPath,
	const TSharedPtr<SWidget>& NewWidget)
{
	// Slate is in the middle of the change, so the menu looks at the result on the next tick. The core ticker also runs in a paused world.
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<const FSlateUser> User = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
	if (User && User->GetUserIndex() == static_cast<int32>(FocusEvent.GetUser()) && !RestoreHandle.IsValid())
	{
		RestoreHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::RestoreFocus));
	}
}

bool UBFMenuScreenWidget::HasLostFocus() const
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<const FSlateUser> User = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
	if (!User || Buttons.ContainsByPredicate([this](const UBFTextButton* Button) { return HasButtonFocus(*Button); }))
	{
		return false;
	}
	const TSharedPtr<SWidget> Focused = User->GetFocusedWidget();
	TSharedPtr<SWidget> Widget = Focused ? GetCachedWidget() : nullptr;
	while (Widget && Widget != Focused)
	{
		Widget = Widget->GetParentWidget();
	}
	return !Focused || Widget;
}

bool UBFMenuScreenWidget::RestoreFocus(float DeltaSeconds)
{
	RestoreHandle.Reset();
	if (IsActivated() && FindButtonToSelect() && HasLostFocus())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFMenuScreen %s takes the focus back to %s"), *GetName(), *FindButtonToSelect()->GetName());
		RequestRefreshFocus();
	}
	return false;
}
