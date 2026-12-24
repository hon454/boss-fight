#include "Tests/BFTestCues.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemGlobals.h"
#include "BossFight.h"
#include "GameplayCueManager.h"
#include "GameplayCueSet.h"
#include "UObject/SoftObjectPath.h"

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
}

#endif
