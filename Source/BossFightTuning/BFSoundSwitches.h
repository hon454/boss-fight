#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BFSoundSwitches.generated.h"

class FAudioDevice;
class USoundMix;

enum class EBFSoundSwitch : uint8
{
	// What the PC plays. A recording of the output has the sound either way.
	Speaker,
	// The music, and the sounds that are not music: what the game makes.
	BGM,
	SFX
};

// The state is in console variables, so the console and the tuning panel always show the same.
namespace BFSoundSwitches
{
	BOSSFIGHTTUNING_API bool IsOn(EBFSoundSwitch Switch);
	BOSSFIGHTTUNING_API void Set(EBFSoundSwitch Switch, bool bOn);

	// -BFSpeaker=0, -BFBGM=0 and -BFSFX=0, from Tools/Editor.ps1 and Tools/Run-Tests.ps1. The engine's own -muteaudio cannot be undone.
	void ReadCommandLine(const TCHAR* CommandLine);
}

// Turns the music and the other sounds of one game off and on, and puts both switches back as that game ends.
UCLASS()
class BOSSFIGHTTUNING_API UBFSoundSwitchSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void Apply(UWorld* World);

	UPROPERTY(Transient)
	TObjectPtr<USoundMix> Mix;

	TMap<EBFSoundSwitch, bool> AtStart;
	TMap<EBFSoundSwitch, FDelegateHandle> ChangedHandles;
	FDelegateHandle WorldHandle;
	uint32 MixedDevice = INDEX_NONE;
};
