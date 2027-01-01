#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "GameplayEffectTypes.h"

struct FGameplayCueNotify_BurstEffects;
struct FGameplayCueNotify_ParticleInfo;
class USoundBase;

namespace BFTestCues
{
	// Loads every cue class of the cue manager's runtime set. The manager loads them in the background from the start of the editor and
	// holds a cue back until its class is in. A test ticks its world inside one engine frame, so a cue held back never comes on in it.
	// An error in the log fails the test.
	BOSSFIGHT_API void FinishLoading();

	BOSSFIGHT_API TArray<const USoundBase*> ReadSounds(const FGameplayCueNotify_BurstEffects& Effects);

	// The sounds that the cue of the tag plays as it comes on, once and in a loop. Empty when no cue has the tag.
	BOSSFIGHT_API TArray<const USoundBase*> ReadSounds(const FGameplayTag& CueTag);

	// The sounds that the looping cue of the tag plays once as it goes off. Empty when no cue has the tag.
	BOSSFIGHT_API TArray<const USoundBase*> ReadEndSounds(const FGameplayTag& CueTag);

	// The particles of the cue of the tag that is executed once. Empty when no such cue has the tag.
	BOSSFIGHT_API TArray<FGameplayCueNotify_ParticleInfo> ReadBurstParticles(const FGameplayTag& CueTag);

	// How long the wave of a cue is that plays one sound with one wave. The MetaSound and its wave have the same name but for the first two letters. 0
	// when it has none.
	BOSSFIGHT_API float ReadWaveSeconds(const FGameplayTag& CueTag);

	// How long the looping sounds of the cue of the tag take to die away once it is off, the longest of them. 0 when it has none.
	BOSSFIGHT_API float ReadLoopingFadeOutSeconds(const FGameplayTag& CueTag);

	// The cues executed on one actor while this lives.
	class BOSSFIGHT_API FRecorder
	{
	public:
		explicit FRecorder(const AActor& InTarget);
		~FRecorder();
		FRecorder(const FRecorder&) = delete;
		FRecorder& operator=(const FRecorder&) = delete;

		struct FCue
		{
			FGameplayTag Tag;
			FGameplayCueParameters Parameters;
			uint64 Frame = 0;
		};

		TArray<FCue> Find(const FGameplayTag& Tag) const;

	private:
		TArray<FCue> Cues;
		FDelegateHandle Handle;
	};
}

#endif
