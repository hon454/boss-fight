#include "BFTuningSaveGuard.h"

#include "BossFightTuning.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/Package.h"

#if WITH_EDITOR
FBFTuningSaveGuard::FBFTuningSaveGuard(FBFPutOriginalsBack InPutOriginalsBack, FBFApplyAgain InApplyAgain)
	: PutOriginalsBack(MoveTemp(InPutOriginalsBack))
	, ApplyAgain(MoveTemp(InApplyAgain))
{
	PreSavePackageHandle = UPackage::PreSavePackageWithContextEvent.AddLambda([this](UPackage* Package, FObjectPreSaveContext) { Before(Package); });
	PreSaveObjectHandle = FCoreUObjectDelegates::OnObjectPreSave.AddLambda([this](UObject* Object, FObjectPreSaveContext) { Before(Object->GetPackage()); });
	SavedHandle = UPackage::PackageSavedWithContextEvent.AddLambda([this](const FString&, UPackage* Package, FObjectPostSaveContext) { After(Package); });
}

FBFTuningSaveGuard::~FBFTuningSaveGuard()
{
	UPackage::PreSavePackageWithContextEvent.Remove(PreSavePackageHandle);
	FCoreUObjectDelegates::OnObjectPreSave.Remove(PreSaveObjectHandle);
	UPackage::PackageSavedWithContextEvent.Remove(SavedHandle);
}

void FBFTuningSaveGuard::Tick()
{
	for (int32 Index = Saving.Num() - 1; Index >= 0; --Index)
	{
		After(Saving[Index].Get());
	}
	Saving.Reset();
}

void FBFTuningSaveGuard::Before(const UPackage* Package)
{
	if (Package && !Saving.Contains(Package) && PutOriginalsBack.Execute(*Package))
	{
		Saving.Add(Package);
		UE_LOG(LogBFTuning, Log, TEXT("BFTuning save begins, originals back package=%s"), *Package->GetName());
	}
}

void FBFTuningSaveGuard::After(const UPackage* Package)
{
	if (Package && Saving.Remove(Package) > 0)
	{
		ApplyAgain.Execute(*Package);
		UE_LOG(LogBFTuning, Log, TEXT("BFTuning save ended, tuned values again package=%s"), *Package->GetName());
	}
}
#else
FBFTuningSaveGuard::FBFTuningSaveGuard(FBFPutOriginalsBack, FBFApplyAgain)
{
}

FBFTuningSaveGuard::~FBFTuningSaveGuard()
{
}

void FBFTuningSaveGuard::Tick()
{
}
#endif
