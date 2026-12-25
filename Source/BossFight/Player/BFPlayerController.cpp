#include "Player/BFPlayerController.h"

#include "AbilitySystem/BFGameplayTags.h"
#include "BossFight.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFPlayerMovementRules.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/BFCursorHolder.h"
#include "Input/BFCursorMoveFilter.h"
#include "Input/BFHeldKeyInputProcessor.h"
#include "Input/BFHeldKeyRules.h"
#include "Input/BFInputConfig.h"

ABFPlayerController::ABFPlayerController()
{
	bAutoManageActiveCameraTarget = false;
}

void ABFPlayerController::BeginPlay()
{
	Super::BeginPlay();
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (LocalPlayer && LocalPlayer->GetSlateUser() && FSlateApplication::IsInitialized())
	{
		HeldKeys = MakeShared<FBFHeldKeyInputProcessor>(LocalPlayer->GetSlateUser()->GetUserIndex());
		FSlateApplication::Get().RegisterInputPreProcessor(HeldKeys, 0);
		ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddSP(HeldKeys.ToSharedRef(), &FBFHeldKeyInputProcessor::HandleApplicationActivationChanged);
		CursorMoves = MakeShared<FBFCursorMoveFilter>();
		FSlateApplication::Get().RegisterInputPreProcessor(CursorMoves);
		// The editor gives the cursor back with Shift+F1 and takes it again on a click.
		if (!GIsEditor)
		{
			CursorHolder = MakeShared<FBFCursorHolder>(*LocalPlayer);
			FSlateApplication::Get().RegisterInputPreProcessor(CursorHolder);
		}
	}
}

void ABFPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HeldKeys && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(HeldKeys);
		FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
	}
	if (CursorMoves && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(CursorMoves);
	}
	if (CursorHolder && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(CursorHolder);
	}
	HeldKeys.Reset();
	CursorMoves.Reset();
	CursorHolder.Reset();
	Super::EndPlay(EndPlayReason);
}

void ABFPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	LogMoveSources();
}

void ABFPlayerController::LogMoveSources()
{
	const ABFPlayerCharacter* PlayerCharacter = Cast<ABFPlayerCharacter>(GetPawn());
	const UEnhancedPlayerInput* Input = Cast<UEnhancedPlayerInput>(PlayerInput);
	const UInputAction* MoveAction = PlayerCharacter && PlayerCharacter->InputConfig ? PlayerCharacter->InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Move) : nullptr;
	const bool bMoving = MoveAction && Input && BFPlayerMovementRules::HasMoveInput(PlayerCharacter->GetMoveInput());
	if (!bMoving && LastMoveSources.IsEmpty())
	{
		return;
	}
	const TArray<FKey> Sources = bMoving ? BFHeldKeyRules::FindMoveSources(Input->GetEnhancedActionMappingsView(), *MoveAction, [Input](const FKey& Key) { return Input->IsPressed(Key); }) : TArray<FKey>();
	if (Sources == LastMoveSources)
	{
		return;
	}
	LastMoveSources = Sources;
	const auto NameOf = [](const FKey& Key) { return Key.ToString(); };
	UE_LOG(LogBossFight, Log, TEXT("BFMove by=[%s] keys_down=[%s] frame=%llu"), *FString::JoinBy(Sources, TEXT(", "), NameOf),
		HeldKeys ? *FString::JoinBy(HeldKeys->GetKeys().GetHeldKeys(), TEXT(", "), NameOf) : TEXT("?"), GFrameCounter);
}

// Why not the player input alone (UE 5.9):
// - A paused world drops the trigger state of every action (UEnhancedPlayerInput::PrepareInputDelegatesForEvaluation), so a key still down
//   in the player input starts its action anew when the world runs again.
// - The player input holds stale key states: CommonUI keeps every event from it while the menu takes the input, releases included.
// - After a flush, the next repeat of a held key comes back as a press (UE::Input::bAutoReconcilePressedEventsOnFirstRepeat). The ignored
//   keys of UEnhancedPlayerInput::FlushPressedKeys do not stop it: the flush's own simulated releases go through
//   UEnhancedPlayerInput::InputKey, which takes the keys off the ignored list again. CommonUI flushes once more on the first frame the
//   world runs (its next-tick timer does not run while the world is paused), with the same result.
// So the held keys come from FBFHeldKeyInputProcessor, which sees the raw events, and it drops their repeats until they come back up.
//
// A menu flushed the held keys of LiveAction as it opened, and a held key sends no repeat once another key was pressed after it. So they
// are pressed on the player input again, which also lets their release end the action.
void ABFPlayerController::KeepHeldButtonsInert(const UInputAction* LiveAction)
{
	const UEnhancedPlayerInput* Input = Cast<UEnhancedPlayerInput>(PlayerInput);
	if (!HeldKeys || !Input)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFHeldKeys %s cannot keep the held buttons inert keys=%d input=%s"), *GetName(), HeldKeys ? 1 : 0, *GetNameSafe(PlayerInput));
		FlushPressedKeys();
		return;
	}
	const TArray<FKey> ButtonKeys = BFHeldKeyRules::FindButtonKeys(Input->GetEnhancedActionMappingsView(), LiveAction);
	HeldKeys->GetKeys().KeepHeldInert(ButtonKeys);
	const TArray<FKey> LiveKeys = LiveAction ? BFHeldKeyRules::FindActionKeys(Input->GetEnhancedActionMappingsView(), *LiveAction) : TArray<FKey>();
	FlushPressedKeys();
	TArray<FKey> PressedAgain;
	for (const FKey& Key : LiveKeys)
	{
		if (HeldKeys->GetKeys().IsHeld(Key))
		{
			InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
			PressedAgain.Add(Key);
		}
	}
	const auto NameOf = [](const FKey& Key) { return Key.ToString(); };
	UE_LOG(LogBossFight, Log, TEXT("BFHeldKeys %s kept inert [%s] of %d button keys, pressed again [%s]"), *GetName(),
		*FString::JoinBy(HeldKeys->GetKeys().GetInertKeys(), TEXT(", "), NameOf), ButtonKeys.Num(), *FString::JoinBy(PressedAgain, TEXT(", "), NameOf));
}

void ABFPlayerController::SetPawnInputHeld(EBFInputHoldReason Reason, bool bHeld)
{
	ABFPlayerCharacter* PlayerCharacter = Cast<ABFPlayerCharacter>(GetPawn());
	if (!PlayerCharacter)
	{
		return;
	}
	const bool bWasHeld = !InputHoldReasons.IsEmpty();
	if (bHeld)
	{
		InputHoldReasons.Add(Reason);
	}
	else
	{
		InputHoldReasons.Remove(Reason);
	}
	if (bWasHeld == !InputHoldReasons.IsEmpty())
	{
		return;
	}
	if (bHeld)
	{
		PlayerCharacter->DisableInput(this);
		PlayerCharacter->LetGoOfInput();
		return;
	}
	PlayerCharacter->EnableInput(this);
	KeepHeldButtonsInert(PlayerCharacter->InputConfig ? PlayerCharacter->InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Walk) : nullptr);
}

bool ABFPlayerController::IsKeyKeptInert(const FKey& Key) const
{
	return HeldKeys && HeldKeys->GetKeys().IsInert(Key);
}
