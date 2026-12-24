#pragma once

#include "BFTuningCatalog.h"
#include "BFTuningSaveGuard.h"
#include "UObject/StrongObjectPtr.h"

struct FBFTuningChange
{
	FBFTuningEntry Entry;
	FBFTuningValue From;
	FBFTuningValue To;
	// A changed asset stays loaded: loaded again it would have lost the change.
	TStrongObjectPtr<UObject> Object;
};

struct FBFTuningExportInfo
{
	FString Commit;
	FString ExportedAt;
	FString Memo;
	TArray<FString> Cheats;
};

// The values changed in this play. The assets are changed in memory only, and every change goes back when the session ends.
class BOSSFIGHTTUNING_API FBFTuningSession
{
public:
	DECLARE_MULTICAST_DELEGATE_OneParam(FBFTuningValueChanged, const FBFTuningEntry&);

	FBFTuningSession();
	~FBFTuningSession();
	FBFTuningSession(const FBFTuningSession&) = delete;
	FBFTuningSession& operator=(const FBFTuningSession&) = delete;

	// Keeps the asset's own minimum. A value set back to the original is no change.
	bool Set(const FBFTuningEntry& Entry, FBFTuningValue Value);
	bool Revert(const FString& Id);
	void RevertAll();
	void Tick() { SaveGuard.Tick(); }

	const FBFTuningChange* Find(const FString& Id) const;
	const TArray<FBFTuningChange>& GetChanges() const { return Changes; }
	FBFTuningValue GetOriginal(const FBFTuningEntry& Entry) const;

	// Empty when nothing changed.
	FString ToJson(const FBFTuningExportInfo& Info) const;

	FBFTuningValueChanged OnValueChanged;

private:
	bool PutOriginalsBack(const UPackage& Package) const;
	void ApplyAgain(const UPackage& Package) const;

	TArray<FBFTuningChange> Changes;
	FBFTuningSaveGuard SaveGuard;
};

namespace BFTuningRules
{
	// 1, 2 or 5 times a power of ten, near 1 % of the original value. 0 for an original of 0. A whole number steps by 1 at least.
	BOSSFIGHTTUNING_API double GetStep(double Original, bool bInteger);
	// Where the slider ends: the asset's own limits, or 0 to twice the original. Nothing without a limit when the original is 0.
	BOSSFIGHTTUNING_API TOptional<FVector2d> GetSliderRange(TOptional<double> Min, TOptional<double> Max, double Original);
	BOSSFIGHTTUNING_API FString FormatNumber(double Number);
	// The shortest text, of 7 digits or more, that reads back as the same float or double.
	BOSSFIGHTTUNING_API FString FormatExactly(double Number, bool bFloat);
	BOSSFIGHTTUNING_API FString FormatValue(const FBFTuningEntry& Entry, const FBFTuningValue& Value);
}
