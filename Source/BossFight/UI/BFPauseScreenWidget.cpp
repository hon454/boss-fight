#include "UI/BFPauseScreenWidget.h"

#include "BossFight.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Input/CommonUIInputTypes.h"
#include "Input/UIActionBindingHandle.h"
#include "MVVMSubsystem.h"
#include "UI/BFMenuSoundSettings.h"
#include "UI/BFPauseMenuViewModel.h"
#include "View/MVVMView.h"

void UBFPauseScreenWidget::SetViewModel(UBFPauseMenuViewModel* InViewModel)
{
	PauseViewModel = InViewModel;
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	const bool bSet = View && InViewModel && View->SetViewModelByClass(InViewModel);
	UE_LOG(LogBossFight, Log, TEXT("BFPauseScreen %s view model=%s set=%d"), *GetName(), *GetNameSafe(InViewModel), bSet ? 1 : 0);
}

TOptional<FUIInputConfig> UBFPauseScreenWidget::GetDesiredInputConfig() const
{
	FUIInputConfig Config(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, false);
	Config.bIgnoreMoveInput = true;
	Config.bIgnoreLookInput = true;
	return Config;
}

void UBFPauseScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	const auto Bind = [this](const FGameplayTag& Tag, EInputEvent KeyEvent, void (UBFPauseScreenWidget::*Handler)())
	{
		FBindUIActionArgs Args(FUIActionTag::ConvertChecked(Tag), false, FSimpleDelegate::CreateUObject(this, Handler));
		Args.KeyEvent = KeyEvent;
		const FUIActionBindingHandle Handle = RegisterUIActionBinding(Args);
		UE_CLOG(!Handle.IsValid(), LogBossFight, Error, TEXT("BFPauseScreen %s cannot bind %s on key event %d"), *GetName(), *Tag.ToString(), static_cast<int32>(KeyEvent));
		ScreenActionHandles.Add(Handle);
	};
	Bind(BFGameplayTags::UIAction_Pause, IE_Pressed, &ThisClass::HandlePausePressed);
	Bind(BFGameplayTags::UIAction_Pause, IE_Released, &ThisClass::HandlePauseReleased);
	Bind(BFGameplayTags::UIAction_Back, IE_Pressed, &ThisClass::HandleBackActionPressed);
	Bind(BFGameplayTags::UIAction_Back, IE_Released, &ThisClass::HandleBackActionReleased);
}

bool UBFPauseScreenWidget::HasActionBindings() const
{
	return ScreenActionHandles.Num() == 4 && !ScreenActionHandles.ContainsByPredicate([](const FUIActionBindingHandle& Handle) { return !Handle.IsValid(); });
}

void UBFPauseScreenWidget::NativeOnDeactivated()
{
	DisarmActions();
	Super::NativeOnDeactivated();
}

void UBFPauseScreenWidget::DisarmActions()
{
	bPauseArmed = false;
	bBackArmed = false;
}

void UBFPauseScreenWidget::HandlePausePressed()
{
	bPauseArmed = true;
}

void UBFPauseScreenWidget::HandlePauseReleased()
{
	if (!bPauseArmed || !PauseViewModel)
	{
		return;
	}
	bPauseArmed = false;
	UE_LOG(LogBossFight, Log, TEXT("BFPauseScreen %s pause key resumes"), *GetName());
	PlayMenuSound(EBFMenuSound::Cancel);
	PauseViewModel->RequestContinue();
}

void UBFPauseScreenWidget::HandleBackActionPressed()
{
	bBackArmed = true;
}

void UBFPauseScreenWidget::HandleBackActionReleased()
{
	if (!bBackArmed || !PauseViewModel)
	{
		return;
	}
	bBackArmed = false;
	UE_LOG(LogBossFight, Log, TEXT("BFPauseScreen %s back key"), *GetName());
	PlayMenuSound(EBFMenuSound::Cancel);
	HandleBackPressed();
}
