#include "Tests/BFTestCues.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemGlobals.h"
#include "BossFight.h"
#include "GameplayCueManager.h"
#include "GameplayCueNotifyTypes.h"
#include "GameplayCueSet.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "UObject/SoftObjectPath.h"

namespace
{
	const TArray<FGameplayCueNotify_SoundInfo>& GetSoundInfos(const UScriptStruct* Struct, const TCHAR* ArrayName, const void* Effects)
	{
		const FArrayProperty* Property = FindFProperty<FArrayProperty>(Struct, ArrayName);
		check(Property);
		return *Property->ContainerPtrToValuePtr<TArray<FGameplayCueNotify_SoundInfo>>(Effects);
	}

	TArray<const USoundBase*> ReadSoundInfos(const UScriptStruct* Struct, const TCHAR* ArrayName, const void* Effects)
	{
		TArray<const USoundBase*> Sounds;
		for (const FGameplayCueNotify_SoundInfo& Info : GetSoundInfos(Struct, ArrayName, Effects))
		{
			Sounds.Add(Info.Sound);
		}
		return Sounds;
	}

	const UClass* LoadCueClass(const FGameplayTag& CueTag)
	{
		UGameplayCueManager* Manager = UAbilitySystemGlobals::Get().GetGameplayCueManager();
		const UGameplayCueSet* CueSet = Manager ? Manager->GetRuntimeCueSet() : nullptr;
		const FGameplayCueNotifyData* Data = CueSet ? CueSet->GameplayCueData.FindByPredicate([&CueTag](const FGameplayCueNotifyData& Cue) { return Cue.GameplayCueTag == CueTag; }) : nullptr;
		return Data ? Cast<UClass>(Data->GameplayCueNotifyObj.TryLoad()) : nullptr;
	}
}

namespace BFTestCues
{
	void FinishLoading()
	{
		UGameplayCueManager* Manager = UAbilitySystemGlobals::Get().GetGameplayCueManager();
		const UGameplayCueSet* CueSet = Manager ? Manager->GetRuntimeCueSet() : nullptr;
		TArray<FSoftObjectPath> CueClasses;
		if (CueSet)
		{
			CueSet->GetSoftObjectPaths(CueClasses);
		}
		if (CueClasses.IsEmpty())
		{
			UE_LOG(LogBossFight, Error, TEXT("BFTestCues found no gameplay cue in the cue manager's runtime set"));
			return;
		}
		for (const FSoftObjectPath& CueClass : CueClasses)
		{
			if (!CueClass.ResolveObject() && !CueClass.TryLoad())
			{
				UE_LOG(LogBossFight, Error, TEXT("BFTestCues could not load the cue class %s"), *CueClass.ToString());
			}
			// A cue that came before this call waits for the manager's own load, and holds back the later ones of its class.
			if (Manager->IsAsyncLoadingGameplayCueNotifyClass(CueClass))
			{
				UE_LOG(LogBossFight, Error, TEXT("BFTestCues came too late: a cue already waits for the class %s"), *CueClass.ToString());
			}
		}
	}

	TArray<const USoundBase*> ReadSounds(const FGameplayCueNotify_BurstEffects& Effects)
	{
		return ReadSoundInfos(FGameplayCueNotify_BurstEffects::StaticStruct(), TEXT("BurstSounds"), &Effects);
	}

	TArray<const USoundBase*> ReadSounds(const FGameplayTag& CueTag)
	{
		const UClass* CueClass = LoadCueClass(CueTag);
		TArray<const USoundBase*> Sounds;
		if (!CueClass)
		{
			return Sounds;
		}
		for (const TCHAR* const Name : { TEXT("BurstEffects"), TEXT("ApplicationEffects"), TEXT("LoopingEffects") })
		{
			if (const FStructProperty* Property = FindFProperty<FStructProperty>(CueClass, Name))
			{
				const bool bLooping = Property->Struct == FGameplayCueNotify_LoopingEffects::StaticStruct();
				Sounds.Append(ReadSoundInfos(Property->Struct, bLooping ? TEXT("LoopingSounds") : TEXT("BurstSounds"), Property->ContainerPtrToValuePtr<void>(CueClass->GetDefaultObject())));
			}
		}
		return Sounds;
	}

	TArray<const USoundBase*> ReadEndSounds(const FGameplayTag& CueTag)
	{
		const UClass* CueClass = LoadCueClass(CueTag);
		const FStructProperty* Property = CueClass ? FindFProperty<FStructProperty>(CueClass, TEXT("RemovalEffects")) : nullptr;
		return Property ? ReadSounds(*Property->ContainerPtrToValuePtr<FGameplayCueNotify_BurstEffects>(CueClass->GetDefaultObject())) : TArray<const USoundBase*>();
	}

	TArray<FGameplayCueNotify_ParticleInfo> ReadBurstParticles(const FGameplayTag& CueTag)
	{
		const UClass* CueClass = LoadCueClass(CueTag);
		const FStructProperty* Property = CueClass ? FindFProperty<FStructProperty>(CueClass, TEXT("BurstEffects")) : nullptr;
		const FArrayProperty* Particles = Property ? FindFProperty<FArrayProperty>(Property->Struct, TEXT("BurstParticles")) : nullptr;
		return Particles ? *Particles->ContainerPtrToValuePtr<TArray<FGameplayCueNotify_ParticleInfo>>(Property->ContainerPtrToValuePtr<void>(CueClass->GetDefaultObject()))
			: TArray<FGameplayCueNotify_ParticleInfo>();
	}

	float ReadWaveSeconds(const FGameplayTag& CueTag)
	{
		const TArray<const USoundBase*> Sounds = ReadSounds(CueTag);
		if (Sounds.Num() != 1 || !Sounds[0])
		{
			return 0.f;
		}
		const USoundWave* Wave = LoadObject<USoundWave>(nullptr, *Sounds[0]->GetPathName().Replace(TEXT("MS_"), TEXT("SW_"), ESearchCase::CaseSensitive));
		return Wave ? Wave->Duration : 0.f;
	}

	float ReadLoopingFadeOutSeconds(const FGameplayTag& CueTag)
	{
		const UClass* CueClass = LoadCueClass(CueTag);
		const FStructProperty* Property = CueClass ? FindFProperty<FStructProperty>(CueClass, TEXT("LoopingEffects")) : nullptr;
		float Seconds = 0.f;
		if (Property)
		{
			for (const FGameplayCueNotify_SoundInfo& Info : GetSoundInfos(Property->Struct, TEXT("LoopingSounds"), Property->ContainerPtrToValuePtr<void>(CueClass->GetDefaultObject())))
			{
				Seconds = FMath::Max(Seconds, Info.LoopingFadeOutDuration);
			}
		}
		return Seconds;
	}

	FRecorder::FRecorder(const AActor& InTarget)
	{
		Handle = UAbilitySystemGlobals::Get().GetGameplayCueManager()->OnGameplayCueRouted().AddLambda(
			[this, Recorded = &InTarget](AActor* Target, FGameplayTag Tag, EGameplayCueEvent::Type Event, const FGameplayCueParameters& Parameters, EGameplayCueExecutionOptions)
			{
				if (Target == Recorded && Event == EGameplayCueEvent::Executed)
				{
					Cues.Add({ Tag, Parameters, GFrameCounter });
				}
			});
	}

	FRecorder::~FRecorder()
	{
		UAbilitySystemGlobals::Get().GetGameplayCueManager()->OnGameplayCueRouted().Remove(Handle);
	}

	TArray<FRecorder::FCue> FRecorder::Find(const FGameplayTag& Tag) const
	{
		return Cues.FilterByPredicate([&Tag](const FCue& Cue) { return Cue.Tag.MatchesTag(Tag); });
	}
}

#endif
