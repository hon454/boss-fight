#include "BFSoundSwitches.h"

#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "BossFightTuning.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Parse.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

namespace
{
	const TCHAR* const MuteVariable = TEXT("au.MuteAudio");
	const TCHAR* const MusicClassPath = TEXT("/Game/_BossFight/Shared/Music/SC_Music.SC_Music");
	// -74 dB. The engine takes a sound of au.WaveInstanceMinVolume (-80 dB) or less out of the mix, and the music would start from its beginning
	// when it comes back.
	constexpr float BGMOffVolume = 2e-4f;
	constexpr float SFXOffVolume = 0.f;
	constexpr float FadeSeconds = 0.05f;

	TAutoConsoleVariable<int32> BGMVariable(TEXT("bf.Sound.BGM"), 1, TEXT("bf.Sound.BGM 0|1. The game's music. Goes back to its value at the start when the game ends."));
	TAutoConsoleVariable<int32> SFXVariable(TEXT("bf.Sound.SFX"), 1, TEXT("bf.Sound.SFX 0|1. The game's sounds other than the music. Goes back to its value at the start when the game ends."));

	IConsoleVariable* FindVariable(EBFSoundSwitch Switch)
	{
		switch (Switch)
		{
		case EBFSoundSwitch::Speaker:
			return IConsoleManager::Get().FindConsoleVariable(MuteVariable);
		case EBFSoundSwitch::BGM:
			return BGMVariable.AsVariable();
		case EBFSoundSwitch::SFX:
			return SFXVariable.AsVariable();
		}
		checkNoEntry();
		return nullptr;
	}

	FAutoConsoleCommand SpeakerCommand(
		TEXT("bf.Sound.Speaker"),
		TEXT("bf.Sound.Speaker [0|1]. What the PC plays. A recording of the output has the sound either way. Without a number it says how it is."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			const bool bAsks = Args.IsEmpty();
			const bool bSets = Args.Num() == 1 && (Args[0] == TEXT("0") || Args[0] == TEXT("1"));
			if (bSets)
			{
				BFSoundSwitches::Set(EBFSoundSwitch::Speaker, Args[0] == TEXT("1"));
			}
			UE_CLOG(!bAsks && !bSets, LogBFTuning, Warning, TEXT("BFSound did nothing. bf.Sound.Speaker [0|1]"));
			UE_LOG(LogBFTuning, Display, TEXT("bf.Sound.Speaker = \"%d\""), BFSoundSwitches::IsOn(EBFSoundSwitch::Speaker) ? 1 : 0);
		}));
}

bool BFSoundSwitches::IsOn(EBFSoundSwitch Switch)
{
	const IConsoleVariable* Variable = FindVariable(Switch);
	const bool bValue = Variable && Variable->GetInt() != 0;
	return Switch == EBFSoundSwitch::Speaker ? !bValue : bValue;
}

void BFSoundSwitches::Set(EBFSoundSwitch Switch, bool bOn)
{
	if (IConsoleVariable* Variable = FindVariable(Switch); Variable && IsOn(Switch) != bOn)
	{
		Variable->Set(bOn != (Switch == EBFSoundSwitch::Speaker) ? 1 : 0, ECVF_SetByConsole);
	}
}

void BFSoundSwitches::ReadCommandLine(const TCHAR* CommandLine)
{
	for (const TPair<const TCHAR*, EBFSoundSwitch>& Option : { TPair<const TCHAR*, EBFSoundSwitch>(TEXT("-BFSpeaker="), EBFSoundSwitch::Speaker),
		TPair<const TCHAR*, EBFSoundSwitch>(TEXT("-BFBGM="), EBFSoundSwitch::BGM), TPair<const TCHAR*, EBFSoundSwitch>(TEXT("-BFSFX="), EBFSoundSwitch::SFX) })
	{
		int32 Value = 0;
		if (FParse::Value(CommandLine, Option.Key, Value))
		{
			Set(Option.Value, Value != 0);
		}
	}
	UE_LOG(LogBFTuning, Log, TEXT("BFSound starts speaker=%d bgm=%d sfx=%d"), IsOn(EBFSoundSwitch::Speaker) ? 1 : 0, IsOn(EBFSoundSwitch::BGM) ? 1 : 0, IsOn(EBFSoundSwitch::SFX) ? 1 : 0);
}

void UBFSoundSwitchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	for (const EBFSoundSwitch Switch : { EBFSoundSwitch::BGM, EBFSoundSwitch::SFX })
	{
		AtStart.Add(Switch, BFSoundSwitches::IsOn(Switch));
		ChangedHandles.Add(Switch, FindVariable(Switch)->OnChangedDelegate().AddWeakLambda(this, [this](IConsoleVariable*) { Apply(GetGameInstance()->GetWorld()); }));
	}
	// Before the first sound of each map.
	WorldHandle = FWorldDelegates::OnWorldInitializedActors.AddWeakLambda(this, [this](const FActorsInitializedParams& Params)
	{
		if (Params.World && Params.World->GetGameInstance() == GetGameInstance())
		{
			Apply(Params.World);
		}
	});
}

void UBFSoundSwitchSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldInitializedActors.Remove(WorldHandle);
	for (const TPair<EBFSoundSwitch, FDelegateHandle>& Changed : ChangedHandles)
	{
		FindVariable(Changed.Key)->OnChangedDelegate().Remove(Changed.Value);
	}
	// PIE can share its audio device with the editor.
	FAudioDeviceManager* Devices = GEngine ? GEngine->GetAudioDeviceManager() : nullptr;
	if (FAudioDevice* Device = Devices && Mix ? Devices->GetAudioDeviceRaw(MixedDevice) : nullptr)
	{
		Device->PopSoundMixModifier(Mix);
	}
	for (const TPair<EBFSoundSwitch, bool>& Start : AtStart)
	{
		BFSoundSwitches::Set(Start.Key, Start.Value);
	}
	Super::Deinitialize();
}

void UBFSoundSwitchSubsystem::Apply(UWorld* World)
{
	FAudioDevice* Device = World ? World->GetAudioDeviceRaw() : nullptr;
	const bool bBGM = BFSoundSwitches::IsOn(EBFSoundSwitch::BGM);
	const bool bSFX = BFSoundSwitches::IsOn(EBFSoundSwitch::SFX);
	// A game that never turns a switch off plays without the mix.
	if (!Device || (!Mix && bBGM && bSFX))
	{
		return;
	}
	USoundClass* Music = LoadObject<USoundClass>(nullptr, MusicClassPath);
	// Every sound without a class of its own is in it.
	USoundClass* Rest = GetDefault<UAudioSettings>()->GetDefaultSoundClass();
	if (!Music || !Rest)
	{
		UE_LOG(LogBFTuning, Error, TEXT("BFSound has no sound class: music=%s rest=%s"), *GetNameSafe(Music), *GetNameSafe(Rest));
		return;
	}
	if (!Mix)
	{
		Mix = NewObject<USoundMix>(this, TEXT("BFSoundSwitches"));
		Mix->FadeInTime = 0.f;
		Mix->FadeOutTime = 0.f;
	}
	const bool bNewDevice = MixedDevice != Device->DeviceID;
	const float Fade = bNewDevice ? 0.f : FadeSeconds;
	Device->SetSoundMixClassOverride(Mix, Music, bBGM ? 1.f : BGMOffVolume, 1.f, Fade, true);
	Device->SetSoundMixClassOverride(Mix, Rest, bSFX ? 1.f : SFXOffVolume, 1.f, Fade, true);
	if (bNewDevice)
	{
		Device->PushSoundMixModifier(Mix);
		MixedDevice = Device->DeviceID;
	}
	UE_LOG(LogBFTuning, Log, TEXT("BFSound bgm=%d sfx=%d world=%s"), bBGM ? 1 : 0, bSFX ? 1 : 0, *World->GetName());
}
