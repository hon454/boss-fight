#include "Authoring/BFAnimationAuthoringLibrary.h"

#if WITH_EDITOR

#include "Animation/AnimationAsset.h"
#include "Animation/Skeleton.h"
#include "BossFight.h"

bool UBFAnimationAuthoringLibrary::ReplaceSkeleton(UAnimationAsset* Asset, USkeleton* NewSkeleton)
{
	if (!Asset || !NewSkeleton)
	{
		return false;
	}

	Asset->Modify();
	const bool bReplaced = Asset->ReplaceSkeleton(NewSkeleton);
	if (bReplaced)
	{
		Asset->MarkPackageDirty();
	}
	UE_LOG(LogBossFight, Log, TEXT("ReplaceSkeleton %s -> %s: %s"), *Asset->GetPathName(), *NewSkeleton->GetPathName(), bReplaced ? TEXT("replaced") : TEXT("failed"));
	return bReplaced;
}

#endif
