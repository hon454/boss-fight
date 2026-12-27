#pragma once

#include "CoreMinimal.h"
#include "UObject/UnrealType.h"

class UBFAttributeSet;
class UGameplayEffect;
class UWorld;

enum class EBFTuningKind : uint8
{
	Number,
	Integer,
	Bool,
	Enum,
	// Several number boxes: a vector, a rotator or a color.
	Numbers,
	ReadOnly
};

enum class EBFTuningCategory : uint8
{
	Dragon,
	Player,
	Camera,
	HitFeel,
	UIAndSound,
	Other
};

enum class EBFTuningTiming : uint8
{
	Now,
	NextAction,
	Never,
	Unknown
};

// One number for a number, a bool (0 or 1) and an enum (its value). One per component for a vector or a color.
struct FBFTuningValue
{
	TArray<double, TInlineAllocator<4>> Numbers;

	FBFTuningValue() = default;
	explicit FBFTuningValue(double Number) { Numbers.Add(Number); }
	double Get(int32 Index = 0) const { return Numbers.IsValidIndex(Index) ? Numbers[Index] : 0.0; }
	bool operator==(const FBFTuningValue& Other) const = default;
};

// The way from an object to one of its values. A step into an array or a map also has the index of the element.
struct FBFTuningStep
{
	const FProperty* Property = nullptr;
	int32 Index = INDEX_NONE;
};

struct BOSSFIGHTTUNING_API FBFTuningEntry
{
	TWeakObjectPtr<UObject> Object;
	FString Asset;
	FString Property;
	FString Label;
	FString Unit;
	// Why the value cannot be tuned, or what stands in its way now.
	FString Note;
	FString ReadOnlyText;
	EBFTuningKind Kind = EBFTuningKind::ReadOnly;
	EBFTuningCategory Category = EBFTuningCategory::Other;
	EBFTuningTiming Timing = EBFTuningTiming::Unknown;
	TOptional<double> Min;
	TOptional<double> Max;
	const UEnum* Enum = nullptr;
	TArray<const FNumericProperty*> Components;
	TArray<FBFTuningStep> Path;
	bool bDial = false;
	// The attribute the characters get from this gameplay effect. Its new value goes to the characters that are in play.
	FName Attribute;

	FString GetId() const { return Asset + TEXT(":") + Property; }
	FString GetAssetName() const { return FPaths::GetBaseFilename(Asset); }
	bool CanTune() const { return Kind != EBFTuningKind::ReadOnly && Timing != EBFTuningTiming::Never; }
	bool IsFloat(int32 Component) const;
	bool Read(FBFTuningValue& OutValue) const;
	bool Write(const FBFTuningValue& Value) const;

private:
	void* FindMemory() const;
};

namespace BFTuningCatalog
{
	// The settings the fight in this world uses: the UBF* data assets its actors, abilities, trees and cues reach, without the trial assets.
	BOSSFIGHTTUNING_API TArray<UObject*> FindAssets(UWorld& World);
	BOSSFIGHTTUNING_API void AddAsset(UObject& Asset, TArray<FBFTuningEntry>& OutEntries);
	// The values of a node of a camera rig. Other objects add nothing.
	BOSSFIGHTTUNING_API void AddRigValues(UObject& Node, TArray<FBFTuningEntry>& OutEntries);
	BOSSFIGHTTUNING_API void AddAttributes(const TSubclassOf<UGameplayEffect>& EffectClass, TArray<FBFTuningEntry>& OutEntries);
	BOSSFIGHTTUNING_API TArray<FBFTuningEntry> Build(UWorld& World);

	// Every word of the search is a part of the label, the asset or the property.
	BOSSFIGHTTUNING_API bool Matches(const FBFTuningEntry& Entry, const FString& Search);
	BOSSFIGHTTUNING_API const TCHAR* GetName(EBFTuningCategory Category);
	BOSSFIGHTTUNING_API const TCHAR* GetName(EBFTuningTiming Timing);
	BOSSFIGHTTUNING_API FString GetEnumName(const UEnum& Enum, int64 Value);
}
