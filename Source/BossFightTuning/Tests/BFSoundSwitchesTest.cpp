#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "ActiveSound.h"
#include "Audio.h"
#include "AudioDevice.h"
#include "AudioThread.h"
#include "Audio/BFMusicSettings.h"
#include "AudioParameter.h"
#include "BFSoundSwitches.h"
#include "BFTuningSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Tests/AutomationCommon.h"
#include "Tests/BFTestPIE.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/IToolTip.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

// A switch that turns off the wrong sounds, or that stays off after the game, shows nowhere on the screen (spec Q-095 AC5 to AC7).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSoundSwitchStateTest, "BossFight.Tuning.Sound.State", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSoundSwitchHeardTest, "BossFight.Tuning.Sound.Heard", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSoundSwitchPanelTest, "BossFight.Tuning.Sound.Panel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace BFSoundSwitchesTestData
{
	constexpr double StepTimeout = 10.0;
	constexpr double OffSeconds = 0.5;

	struct FSwitches
	{
		~FSwitches()
		{
			BFSoundSwitches::Set(EBFSoundSwitch::Speaker, bSpeaker);
			BFSoundSwitches::Set(EBFSoundSwitch::BGM, bBGM);
			BFSoundSwitches::Set(EBFSoundSwitch::SFX, bSFX);
		}

		const bool bSpeaker = BFSoundSwitches::IsOn(EBFSoundSwitch::Speaker);
		const bool bBGM = BFSoundSwitches::IsOn(EBFSoundSwitch::BGM);
		const bool bSFX = BFSoundSwitches::IsOn(EBFSoundSwitch::SFX);
	};

	struct FGame
	{
		FGame()
			: Instance(NewObject<UGameInstance>(GEngine))
		{
			Instance->InitializeStandalone(TEXT("BFSoundSwitches"));
			Instance->GetWorld()->InitializeActorsForPlay(FURL());
		}

		~FGame()
		{
			End();
		}

		void End()
		{
			if (Instance)
			{
				UWorld* World = Instance->GetWorld();
				Instance->Shutdown();
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
				Instance.Reset();
			}
		}

		TStrongObjectPtr<UGameInstance> Instance;
	};

	struct FHeard
	{
		TOptional<float> Music;
		TOptional<float> Other;
	};

	struct FRun
	{
		FSwitches Switches;
		FGame Game;
		TStrongObjectPtr<UAudioComponent> Music;
		TStrongObjectPtr<UAudioComponent> Other;
		double StepStart = 0.0;
	};

	// The volumes of the two sounds in the mix. A sound that is out of the mix has none.
	FHeard Listen(const FRun& Run)
	{
		FHeard Heard;
		FAudioDevice* Device = Run.Game.Instance->GetWorld()->GetAudioDeviceRaw();
		FAudioThread::RunCommandOnAudioThread([Device, &Heard, Music = Run.Music->GetAudioComponentID(), Other = Run.Other->GetAudioComponentID()]()
		{
			for (const TPair<FWaveInstance*, FSoundSource*>& Playing : Device->GetWaveInstanceSourceMap())
			{
				const uint64 Component = Playing.Key->ActiveSound->GetAudioComponentID();
				if (Component == Music)
				{
					Heard.Music = Playing.Key->GetVolume();
				}
				else if (Component == Other)
				{
					Heard.Other = Playing.Key->GetVolume();
				}
			}
		});
		FAudioCommandFence Fence;
		Fence.BeginFence();
		Fence.Wait();
		return Heard;
	}

	// The next step waits until Reached is true. A step that never gets there fails the test, and the run goes on.
	void AddWait(FAutomationTestBase& Test, const TSharedRef<FRun>& Run, const TCHAR* What, TFunction<bool(const FHeard&)> Reached)
	{
		Test.AddCommand(new FFunctionLatentCommand([&Test, Run, What, Reached = MoveTemp(Reached)]()
		{
			const double Now = FPlatformTime::Seconds();
			Run->StepStart = Run->StepStart == 0.0 ? Now : Run->StepStart;
			const FHeard Heard = Listen(*Run);
			const bool bReached = Reached(Heard);
			if (!bReached && Now - Run->StepStart < StepTimeout)
			{
				return false;
			}
			Test.TestTrue(FString::Printf(TEXT("%s (music %s, other %s)"), What, Heard.Music ? *LexToString(*Heard.Music) : TEXT("out"), Heard.Other ? *LexToString(*Heard.Other) : TEXT("out")), bReached);
			Run->StepStart = 0.0;
			return true;
		}));
	}

	void AddSet(FAutomationTestBase& Test, EBFSoundSwitch Switch, bool bOn)
	{
		Test.AddCommand(new FFunctionLatentCommand([Switch, bOn]() { BFSoundSwitches::Set(Switch, bOn); return true; }));
	}

	TSharedPtr<SWidget> FindInside(const TSharedRef<SWidget>& Widget, TFunctionRef<bool(const TSharedRef<SWidget>&)> IsIt)
	{
		if (IsIt(Widget))
		{
			return Widget;
		}
		FChildren* Children = Widget->GetChildren();
		for (int32 Index = 0; Index < Children->Num(); ++Index)
		{
			if (const TSharedPtr<SWidget> Found = FindInside(Children->GetChildAt(Index), IsIt))
			{
				return Found;
			}
		}
		return nullptr;
	}

	// The button of the open panel with this text.
	TSharedPtr<SButton> FindButton(const FString& Label)
	{
		const auto IsLabel = [&Label](const TSharedRef<SWidget>& Widget) { return Widget->GetType() == TEXT("STextBlock") && StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString() == Label; };
		const auto IsButton = [&IsLabel](const TSharedRef<SWidget>& Widget) { return Widget->GetType() == TEXT("SImButton") && FindInside(Widget, IsLabel); };
		for (const TSharedRef<SWindow>& Window : FSlateApplication::Get().GetTopLevelWindows())
		{
			if (const TSharedPtr<SWidget> Found = FindInside(Window, IsButton))
			{
				return StaticCastSharedPtr<SButton>(Found);
			}
		}
		return nullptr;
	}

	FString ReadToolTip(SWidget& Widget)
	{
		const TSharedPtr<IToolTip> ToolTip = Widget.GetToolTip();
		const TSharedPtr<SWidget> Text = !ToolTip ? nullptr : FindInside(ToolTip->AsWidget(), [](const TSharedRef<SWidget>& Inside) { return Inside->GetType() == TEXT("STextBlock"); });
		return Text ? StaticCastSharedPtr<STextBlock>(Text)->GetText().ToString() : FString();
	}

	bool IsFull(const TOptional<float>& Volume) { return Volume && *Volume > 0.9f; }
	bool IsSilent(const TOptional<float>& Volume) { return !Volume || *Volume < 1e-3f; }
}

bool FBFSoundSwitchStateTest::RunTest(const FString& Parameters)
{
	using namespace BFSoundSwitchesTestData;
	const FSwitches Restore;
	IConsoleManager& Console = IConsoleManager::Get();
	const auto Is = [this](const TCHAR* What, bool bSpeaker, bool bBGM, bool bSFX)
	{
		TestEqual(FString::Printf(TEXT("%s: the speaker"), What), BFSoundSwitches::IsOn(EBFSoundSwitch::Speaker), bSpeaker);
		TestEqual(FString::Printf(TEXT("%s: the BGM"), What), BFSoundSwitches::IsOn(EBFSoundSwitch::BGM), bBGM);
		TestEqual(FString::Printf(TEXT("%s: the SFX"), What), BFSoundSwitches::IsOn(EBFSoundSwitch::SFX), bSFX);
	};

	BFSoundSwitches::ReadCommandLine(TEXT("BossFight.uproject -BFSpeaker=1 -BFBGM=1 -BFSFX=1"));
	Is(TEXT("All on by the command line"), true, true, true);
	BFSoundSwitches::ReadCommandLine(TEXT("BossFight.uproject -BFSpeaker=0 -BFBGM=0"));
	Is(TEXT("Two off by the command line"), false, false, true);
	BFSoundSwitches::ReadCommandLine(TEXT("BossFight.uproject"));
	Is(TEXT("A command line without them changes nothing"), false, false, true);

	Console.ProcessUserConsoleInput(TEXT("bf.Sound.Speaker 1"), *GLog, nullptr);
	Console.ProcessUserConsoleInput(TEXT("bf.Sound.BGM 1"), *GLog, nullptr);
	Console.ProcessUserConsoleInput(TEXT("bf.Sound.SFX 0"), *GLog, nullptr);
	Is(TEXT("The console"), true, true, false);
	Console.ProcessUserConsoleInput(TEXT("au.MuteAudio 1"), *GLog, nullptr);
	Is(TEXT("The engine's own variable"), false, true, false);

	FGame Game;
	BFSoundSwitches::Set(EBFSoundSwitch::BGM, false);
	BFSoundSwitches::Set(EBFSoundSwitch::SFX, true);
	BFSoundSwitches::Set(EBFSoundSwitch::Speaker, true);
	Game.End();
	Is(TEXT("The end of the game puts back what it makes and leaves the speaker"), true, true, false);
	return true;
}

bool FBFSoundSwitchHeardTest::RunTest(const FString& Parameters)
{
	using namespace BFSoundSwitchesTestData;
	const UBFMusicSettings* Settings = LoadObject<UBFMusicSettings>(nullptr, TEXT("/Game/_BossFight/Shared/Music/DA_BattleMusic.DA_BattleMusic"));
	USoundWave* Wave = LoadObject<USoundWave>(nullptr, TEXT("/Game/_BossFight/Dragon/Audio/Fire/SW_Dragon_Breath.SW_Dragon_Breath"));
	if (!TestNotNull(TEXT("The battle music's data asset loads"), Settings) || !TestNotNull(TEXT("The breath's sound loads"), Wave))
	{
		return false;
	}
	// It never ends by itself, so only the switch can take it out.
	Wave = DuplicateObject<USoundWave>(Wave, GetTransientPackage());
	Wave->bLooping = true;
	const TSharedRef<FRun> Run = MakeShared<FRun>();
	UWorld* World = Run->Game.Instance->GetWorld();
	if (!TestTrue(TEXT("The game has an audio device"), World->GetAudioDeviceRaw() != nullptr))
	{
		return false;
	}
	// The sounds of earlier tests wait in this device, because no game runs. More of them than the device has voices push out the quietest
	// sound, which is the music that is turned off.
	World->GetAudioDeviceRaw()->StopAllSounds(true);
	BFSoundSwitches::Set(EBFSoundSwitch::BGM, true);
	BFSoundSwitches::Set(EBFSoundSwitch::SFX, true);
	Run->Music.Reset(UGameplayStatics::CreateSound2D(World, Settings->Sound, 1.f, 1.f, 0.f, nullptr, true, false));
	Run->Other.Reset(UGameplayStatics::CreateSound2D(World, Wave, 1.f, 1.f, 0.f, nullptr, true, false));
	Run->Music->SetParameters({ FAudioParameter(TEXT("Wave"), Settings->Wave.Get()), FAudioParameter(TEXT("LoopStart"), Settings->LoopStartSeconds), FAudioParameter(TEXT("LoopLength"), Settings->LoopSeconds) });
	Run->Music->Play();
	Run->Other->Play();

	AddWait(*this, Run, TEXT("Both sounds play"), [](const FHeard& Heard) { return IsFull(Heard.Music) && IsFull(Heard.Other); });
	AddSet(*this, EBFSoundSwitch::BGM, false);
	AddWait(*this, Run, TEXT("Without the BGM only the other sound is heard"), [](const FHeard& Heard) { return IsSilent(Heard.Music) && IsFull(Heard.Other); });
	const TSharedRef<bool> bMusicLeft = MakeShared<bool>(false);
	AddWait(*this, Run, TEXT("Half a second passes"), [Run, bMusicLeft](const FHeard& Heard)
	{
		*bMusicLeft |= !Heard.Music.IsSet();
		return FPlatformTime::Seconds() - Run->StepStart > OffSeconds;
	});
	AddSet(*this, EBFSoundSwitch::BGM, true);
	AddWait(*this, Run, TEXT("The BGM is heard again"), [](const FHeard& Heard) { return IsFull(Heard.Music); });
	AddCommand(new FFunctionLatentCommand([this, bMusicLeft]()
	{
		TestFalse(TEXT("The music left the mix while it was off, so it began anew"), *bMusicLeft);
		return true;
	}));
	AddSet(*this, EBFSoundSwitch::SFX, false);
	AddWait(*this, Run, TEXT("Without the SFX only the music is heard"), [](const FHeard& Heard) { return IsFull(Heard.Music) && IsSilent(Heard.Other); });
	AddSet(*this, EBFSoundSwitch::SFX, true);
	// The engine ended the sound as it was turned off, and one that starts before the switch is through ends at once.
	AddWait(*this, Run, TEXT("With both on again both are heard"), [Run](const FHeard& Heard)
	{
		if (!Heard.Other)
		{
			Run->Other->Play();
		}
		return IsFull(Heard.Music) && IsFull(Heard.Other);
	});
	AddCommand(new FFunctionLatentCommand([Run]() { Run->Music->Stop(); Run->Other->Stop(); return true; }));
	return true;
}

bool FBFSoundSwitchPanelTest::RunTest(const FString& Parameters)
{
	using namespace BFSoundSwitchesTestData;
	const TSharedRef<FSwitches> Restore = MakeShared<FSwitches>();
	BFSoundSwitches::Set(EBFSoundSwitch::Speaker, false);
	BFSoundSwitches::Set(EBFSoundSwitch::BGM, true);
	BFSoundSwitches::Set(EBFSoundSwitch::SFX, true);
	// Without a renderer Slate draws no widget, and the panel is made as Slate draws.
	IConsoleVariable* SkipHeadlessDrawing = IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.SkipWidgetDrawingInHeadlessMode"));
	if (!TestNotNull(TEXT("Slate has the headless drawing switch"), SkipHeadlessDrawing) || !TestTrue(TEXT("The Title map opens"), BFTestPIE::OpenMap(TEXT("/Game/_BossFight/Maps/Title/Title"))))
	{
		return false;
	}
	const int32 SkipBefore = SkipHeadlessDrawing->GetInt();
	SkipHeadlessDrawing->Set(0, ECVF_SetByCode);

	const TSharedRef<double> StepStart = MakeShared<double>(0.0);
	const auto Wait = [this, StepStart](const TCHAR* What, TFunction<bool()> Reached)
	{
		AddCommand(new FFunctionLatentCommand([this, StepStart, What, Reached = MoveTemp(Reached)]()
		{
			*StepStart = *StepStart == 0.0 ? FPlatformTime::Seconds() : *StepStart;
			const bool bReached = Reached();
			if (!bReached && FPlatformTime::Seconds() - *StepStart < StepTimeout)
			{
				return false;
			}
			TestTrue(What, bReached);
			*StepStart = 0.0;
			return true;
		}));
	};
	// The button says in words how its switch is, and it is the switch of the console.
	const auto WaitShown = [&Wait](const TCHAR* What, const TCHAR* Label, EBFSoundSwitch Switch, bool bOn)
	{
		Wait(What, [Label, Switch, bOn]
		{
			const TSharedPtr<SButton> Button = FindButton(Label);
			return Button && ReadToolTip(*Button).StartsWith(FString::Printf(TEXT("%s: %s"), Label, bOn ? TEXT("켜짐") : TEXT("꺼짐"))) && BFSoundSwitches::IsOn(Switch) == bOn;
		});
	};
	const auto Click = [this](const TCHAR* Label)
	{
		AddCommand(new FFunctionLatentCommand([this, Label]()
		{
			const TSharedPtr<SButton> Button = FindButton(Label);
			// The PC stays quiet: the speaker comes on only while the game is silent.
			const bool bSilent = !BFSoundSwitches::IsOn(EBFSoundSwitch::BGM) && !BFSoundSwitches::IsOn(EBFSoundSwitch::SFX);
			if (TestTrue(FString::Printf(TEXT("The panel has the button %s"), Label), Button.IsValid()) && (bSilent || FCString::Strcmp(Label, TEXT("스피커")) != 0))
			{
				Button->SimulateClick();
			}
			return true;
		}));
	};

	Wait(TEXT("The game starts"), [] { const UWorld* World = BFTestPIE::FindPIEWorld(); return World && World->HasBegunPlay() && World->GetFirstPlayerController(); });
	AddCommand(new FFunctionLatentCommand([this]()
	{
		UWorld* World = BFTestPIE::FindPIEWorld();
		UBFTuningSubsystem* Tuning = World ? World->GetSubsystem<UBFTuningSubsystem>() : nullptr;
		if (TestNotNull(TEXT("The game has the panel"), Tuning))
		{
			Tuning->SetOpen(true);
		}
		return true;
	}));
	WaitShown(TEXT("The speaker starts off"), TEXT("스피커"), EBFSoundSwitch::Speaker, false);
	WaitShown(TEXT("The BGM starts on"), TEXT("BGM"), EBFSoundSwitch::BGM, true);
	WaitShown(TEXT("The SFX starts on"), TEXT("SFX"), EBFSoundSwitch::SFX, true);
	Click(TEXT("BGM"));
	WaitShown(TEXT("A click turns the BGM off"), TEXT("BGM"), EBFSoundSwitch::BGM, false);
	WaitShown(TEXT("The click on the BGM leaves the SFX"), TEXT("SFX"), EBFSoundSwitch::SFX, true);
	Click(TEXT("SFX"));
	WaitShown(TEXT("A click turns the SFX off"), TEXT("SFX"), EBFSoundSwitch::SFX, false);
	Click(TEXT("스피커"));
	WaitShown(TEXT("A click turns the speaker on"), TEXT("스피커"), EBFSoundSwitch::Speaker, true);
	Click(TEXT("스피커"));
	WaitShown(TEXT("A second click turns the speaker off"), TEXT("스피커"), EBFSoundSwitch::Speaker, false);
	AddCommand(new FFunctionLatentCommand([]() { IConsoleManager::Get().ProcessUserConsoleInput(TEXT("bf.Sound.SFX 1"), *GLog, nullptr); return true; }));
	WaitShown(TEXT("The open panel shows what the console changed"), TEXT("SFX"), EBFSoundSwitch::SFX, true);

	AddCommand(new FFunctionLatentCommand([this]()
	{
		FString Error;
		TestTrue(TEXT("The game's window closes"), BFTestPIE::RequestClosePIEWindow(Error));
		return true;
	}));
	Wait(TEXT("The game ends"), [] { return BFTestPIE::FindPIEWorld() == nullptr; });
	AddCommand(new FFunctionLatentCommand([this, Restore, SkipHeadlessDrawing, SkipBefore]()
	{
		TestTrue(TEXT("The end of the game turns the BGM on again"), BFSoundSwitches::IsOn(EBFSoundSwitch::BGM));
		SkipHeadlessDrawing->Set(SkipBefore, ECVF_SetByCode);
		return true;
	}));
	return true;
}

#endif
