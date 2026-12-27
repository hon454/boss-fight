#include "BFTuningSubsystem.h"

#include "BFCheatSubsystem.h"
#include "BFTuningApply.h"
#include "BFTuningNames.h"
#include "BFTuningPanel.h"
#include "Boss/BFBossAttackDefinition.h"
#include "BossFightTuning.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Widgets/SViewport.h"

// The keys of the panel work wherever the focus is: in a number box, in a dropdown or in the game.
class FBFTuningKeys : public IInputProcessor
{
public:
	explicit FBFTuningKeys(UBFTuningSubsystem& InOwner) : Owner(&InOwner) {}

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
	{
		UBFTuningSubsystem* Tuning = Owner.Get();
		return Tuning && !Event.IsRepeat() && Tuning->HandleKeyDown(Event.GetKey());
	}
	virtual const TCHAR* GetDebugName() const override { return TEXT("BFTuningKeys"); }

private:
	TWeakObjectPtr<UBFTuningSubsystem> Owner;
};

namespace
{
	UBFTuningSubsystem* FindTuning(UWorld* World)
	{
		UWorld* GameWorld = UBFTuningSubsystem::FindGameWorld(World);
		UBFTuningSubsystem* Tuning = GameWorld ? GameWorld->GetSubsystem<UBFTuningSubsystem>() : nullptr;
		UE_CLOG(!Tuning, LogBFTuning, Warning, TEXT("BFTuning did nothing. It needs a running game world."));
		return Tuning;
	}

	FAutoConsoleCommandWithWorldAndArgs TuningCommand(
		TEXT("bf.Tuning"),
		TEXT("bf.Tuning [on|off]. Opens and closes the tuning panel, as F6 does."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UBFTuningSubsystem* Tuning = FindTuning(World))
			{
				Tuning->SetOpen(Args.IsEmpty() ? !Tuning->IsOpen() : Args[0] == TEXT("on"));
			}
		}));

	// For the checks in a package, where no script reaches the assets.
	FAutoConsoleCommandWithWorldAndArgs SetCommand(
		TEXT("bf.Tuning.Set"),
		TEXT("bf.Tuning.Set <asset name> <property> <number> [more numbers of a vector or a color]. Changes a value as the panel does. The name and the property are those of the exported JSON."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UBFTuningSubsystem* Tuning = FindTuning(World);
			const FBFTuningEntry* Entry = !Tuning || Args.Num() < 3 ? nullptr : Tuning->GetEntries().FindByPredicate([&Args](const FBFTuningEntry& Candidate)
			{
				return Candidate.GetAssetName() == Args[0] && Candidate.Property == Args[1];
			});
			FBFTuningValue Value;
			for (int32 Index = 2; Index < Args.Num(); ++Index)
			{
				Value.Numbers.Add(FCString::Atod(*Args[Index]));
			}
			const bool bChanged = Entry && Tuning->GetSession().Set(*Entry, Value);
			UE_LOG(LogBFTuning, Log, TEXT("BFTuning set %s found=%d changed=%d changes=%d"), *FString::Join(Args, TEXT(" ")), Entry ? 1 : 0, bChanged ? 1 : 0,
				Tuning ? Tuning->GetSession().GetChanges().Num() : 0);
		}));

	FAutoConsoleCommandWithWorldAndArgs ViewCommand(
		TEXT("bf.Tuning.View"),
		TEXT("bf.Tuning.View 63|75|90. The view of the free and the lock-on camera, as the panel sets it. 63 is the saved one. 75 and 90 also put the lock-on camera where it stood before."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UBFTuningSubsystem* Tuning = FindTuning(World);
			const TOptional<EBFCameraView> View = Args.Num() == 1 ? BFCameraViewRules::FindView(Args[0]) : TOptional<EBFCameraView>();
			if (Tuning)
			{
				Tuning->GetEntries();
			}
			const bool bChosen = Tuning && View && Tuning->GetCameraViews().Choose(Tuning->GetSession(), *View);
			UE_LOG(LogBFTuning, Log, TEXT("BFTuning view %s chosen=%d"), *FString::Join(Args, TEXT(" ")), bChosen ? 1 : 0);
		}));

	FAutoConsoleCommandWithWorldAndArgs ExportCommand(
		TEXT("bf.Tuning.Export"),
		TEXT("bf.Tuning.Export [memo]. Copies the changes as JSON and writes them to Saved/Tuning, as the panel does."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UBFTuningSubsystem* Tuning = FindTuning(World))
			{
				Tuning->Export(FString::Join(Args, TEXT(" ")));
			}
		}));

	FAutoConsoleCommandWithWorld RevertCommand(
		TEXT("bf.Tuning.Revert"),
		TEXT("bf.Tuning.Revert. Puts every changed value back."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UBFTuningSubsystem* Tuning = FindTuning(World))
			{
				Tuning->GetSession().RevertAll();
			}
		}));

	FString GetTuningFolder()
	{
		return FPaths::ProjectSavedDir() / TEXT("Tuning");
	}

	FString GetPinsFile()
	{
		return GetTuningFolder() / TEXT("Pins.txt");
	}

	// Empty in a package, which does not know its commit.
	FString FindCommit()
	{
		FString Commit;
#if WITH_EDITOR
		int32 Result = 0;
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
		if (!FPlatformProcess::ExecProcess(TEXT("git.exe"), TEXT("rev-parse --short HEAD"), &Result, &Commit, nullptr, *Folder) || Result != 0)
		{
			Commit.Reset();
		}
#endif
		return Commit.TrimStartAndEnd();
	}
}

UWorld* UBFTuningSubsystem::FindGameWorld(UWorld* World)
{
	if (World && World->IsGameWorld())
	{
		return World;
	}
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.World() && Context.World()->IsGameWorld())
		{
			return Context.World();
		}
	}
	return nullptr;
}

bool UBFTuningSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBFTuningSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Session.OnValueChanged.AddUObject(this, &ThisClass::HandleValueChanged);
	if (FSlateApplication::IsInitialized())
	{
		Keys = MakeShared<FBFTuningKeys>(*this);
		FSlateApplication::Get().RegisterInputPreProcessor(Keys, 0);
	}
}

void UBFTuningSubsystem::Deinitialize()
{
	Panel.Reset();
	// The parts that keep a copy end with the world. Only the assets live on.
	Session.OnValueChanged.Clear();
	Session.RevertAll();
	if (Keys && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Keys);
	}
	Keys.Reset();
	Super::Deinitialize();
}

TStatId UBFTuningSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBFTuningSubsystem, STATGROUP_Tickables);
}

void UBFTuningSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Session.Tick();
	CameraViews.Tick(Session, DeltaTime);
	ApplyChanges();
	Input.Update(*GetWorld(), bOpen && bPanelInControl);
}

void UBFTuningSubsystem::SetOpen(bool bNewOpen)
{
	if (bOpen == bNewOpen)
	{
		return;
	}
	bOpen = bNewOpen;
	bPanelInControl = bNewOpen;
	if (bOpen)
	{
		// The fight may have loaded more since the last time.
		CollectEntries();
		if (!Panel)
		{
			Panel = MakeShared<FBFTuningPanel>(*this);
		}
		Panel->ForgetEntries();
		Panel->EnableWidget();
	}
	else
	{
		Panel->DisableWidget();
	}
	Input.Update(*GetWorld(), bOpen);
	UE_LOG(LogBFTuning, Log, TEXT("BFTuning panel open=%d frame=%llu"), bOpen ? 1 : 0, GFrameCounter);
}

void UBFTuningSubsystem::SetPanelInControl(bool bNewInControl)
{
	bPanelInControl = bNewInControl;
	Input.Update(*GetWorld(), bOpen && bPanelInControl);
}

bool UBFTuningSubsystem::HandleKeyDown(const FKey& Key)
{
	if (!IsGameInFront())
	{
		return false;
	}
	if (Key == EKeys::F6)
	{
		SetOpen(!bOpen);
		return true;
	}
	if (Key == EKeys::F7 && bOpen)
	{
		SetPanelInControl(!bPanelInControl);
		return true;
	}
	// An open dropdown takes Esc for itself.
	if (Key == EKeys::Escape && bOpen && bPanelInControl && Panel->IsSearchOpen() && !FSlateApplication::Get().AnyMenusVisible())
	{
		Panel->CloseSearch();
		return true;
	}
	return false;
}

bool UBFTuningSubsystem::IsGameInFront() const
{
	const UGameViewportClient* Client = GetWorld()->GetGameViewport();
	const TSharedPtr<SViewport> Viewport = Client ? Client->GetGameViewportWidget() : nullptr;
	return Viewport && (Input.HasControl() || Viewport->HasAnyUserFocus().IsSet() || Viewport->HasFocusedDescendants());
}

void UBFTuningSubsystem::CollectEntries()
{
	const double Start = FPlatformTime::Seconds();
	Entries = BFTuningCatalog::Build(*GetWorld());
	Attacks.Reset();
	HeldAssets.Reset();
	for (const FBFTuningEntry& Entry : Entries)
	{
		HeldAssets.Add(Entry.Object.Get());
		if (const UBFBossAttackDefinition* Attack = Cast<UBFBossAttackDefinition>(Entry.Object.Get()))
		{
			Attacks.AddUnique(Attack);
		}
	}
	CameraViews.SetEntries(Entries);
	bCollected = true;
	UE_LOG(LogBFTuning, Log, TEXT("BFTuning collected values=%d attacks=%d ms=%.1f"), Entries.Num(), Attacks.Num(), (FPlatformTime::Seconds() - Start) * 1000.0);
}

const TArray<FBFTuningEntry>& UBFTuningSubsystem::GetEntries()
{
	if (!bCollected)
	{
		CollectEntries();
	}
	return Entries;
}

const TArray<TWeakObjectPtr<const UBFBossAttackDefinition>>& UBFTuningSubsystem::GetAttacks()
{
	GetEntries();
	return Attacks;
}

const FBFTuningEntry* UBFTuningSubsystem::FindEntry(const FString& Id)
{
	return GetEntries().FindByPredicate([&Id](const FBFTuningEntry& Entry) { return Entry.GetId() == Id; });
}

const TArray<FString>& UBFTuningSubsystem::GetPins()
{
	if (!Pins)
	{
		TArray<FString> Saved;
		const bool bHasFile = FFileHelper::LoadFileToStringArray(Saved, *GetPinsFile());
		Saved.Remove(FString());
		Pins = bHasFile ? Saved : BFTuningNames::GetFirstPins(GetEntries());
	}
	return *Pins;
}

bool UBFTuningSubsystem::IsPinned(const FString& Id)
{
	return GetPins().Contains(Id);
}

void UBFTuningSubsystem::SetPinned(const FString& Id, bool bPinned)
{
	GetPins();
	if (bPinned)
	{
		Pins->AddUnique(Id);
	}
	else
	{
		Pins->Remove(Id);
	}
	FFileHelper::SaveStringArrayToFile(*Pins, *GetPinsFile(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

FString UBFTuningSubsystem::Export(const FString& Memo)
{
	if (Session.GetChanges().IsEmpty())
	{
		UE_LOG(LogBFTuning, Log, TEXT("BFTuning export: nothing changed"));
		return TEXT("바꾼 값이 없어 내보내지 않았다");
	}
	const FDateTime Now = FDateTime::Now();
	const int32 OffsetMinutes = FMath::RoundToInt((Now - FDateTime::UtcNow()).GetTotalMinutes());
	const UBFCheatSubsystem* Cheats = GetWorld()->GetSubsystem<UBFCheatSubsystem>();
	FBFTuningExportInfo Info;
	Info.Commit = FindCommit();
	Info.ExportedAt = Now.ToFormattedString(TEXT("%Y-%m-%dT%H:%M:%S")) + FString::Printf(TEXT("%s%02d:%02d"), OffsetMinutes < 0 ? TEXT("-") : TEXT("+"), FMath::Abs(OffsetMinutes) / 60, FMath::Abs(OffsetMinutes) % 60);
	Info.Memo = Memo;
	Info.Cheats = Cheats ? Cheats->GetActiveNames() : TArray<FString>();

	const FString Text = Session.ToJson(Info);
	const FString File = GetTuningFolder() / Now.ToFormattedString(TEXT("%Y%m%d-%H%M%S")) + TEXT(".json");
	FPlatformApplicationMisc::ClipboardCopy(*Text);
	const bool bSaved = FFileHelper::SaveStringToFile(Text, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogBFTuning, Log, TEXT("BFTuning exported changes=%d saved=%d file=%s"), Session.GetChanges().Num(), bSaved ? 1 : 0, *FPaths::ConvertRelativePathToFull(File));
	return bSaved ? FString::Printf(TEXT("%d개를 복사했다. 파일은 Saved/Tuning/%s"), Session.GetChanges().Num(), *FPaths::GetCleanFilename(File))
		: FString::Printf(TEXT("%d개를 복사했다. 파일은 쓰지 못했다"), Session.GetChanges().Num());
}

void UBFTuningSubsystem::HandleValueChanged(const FBFTuningEntry& Entry)
{
	// One entry for each asset is enough, except for the attributes: each of those goes to the characters by itself.
	if (!ToApply.ContainsByPredicate([&Entry](const FBFTuningEntry& Waiting) { return Waiting.Object == Entry.Object && Waiting.Attribute == Entry.Attribute; }))
	{
		ToApply.Add(Entry);
	}
}

void UBFTuningSubsystem::ApplyChanges()
{
	UWorld& World = *GetWorld();
	ToApply.RemoveAll([&World](const FBFTuningEntry& Entry) { return BFTuningApply::Apply(World, Entry); });
}
