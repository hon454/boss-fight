#pragma once

#include "CoreMinimal.h"

class UPackage;

// PIE shares its assets with the editor, so a save during play would write the tuned values. The guard has the originals put back
// before the package is written and the tuned values applied again after it.
class FBFTuningSaveGuard
{
public:
	DECLARE_DELEGATE_RetVal_OneParam(bool, FBFPutOriginalsBack, const UPackage&);
	DECLARE_DELEGATE_OneParam(FBFApplyAgain, const UPackage&);

	FBFTuningSaveGuard(FBFPutOriginalsBack InPutOriginalsBack, FBFApplyAgain InApplyAgain);
	~FBFTuningSaveGuard();

	// A save that fails tells nobody, so whoever owns the guard calls this each frame.
	void Tick();

private:
#if WITH_EDITOR
	void Before(const UPackage* Package);
	void After(const UPackage* Package);

	FBFPutOriginalsBack PutOriginalsBack;
	FBFApplyAgain ApplyAgain;
	TArray<TWeakObjectPtr<const UPackage>> Saving;
	FDelegateHandle PreSavePackageHandle;
	FDelegateHandle PreSaveObjectHandle;
	FDelegateHandle SavedHandle;
#endif
};
