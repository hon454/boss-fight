#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "BFFloorMarkSubsystem.generated.h"

class UBFFloorMarkSettings;
class UDecalComponent;
class UFXSystemComponent;
class USkeletalMeshComponent;
struct FBFFloorMarkShape;
struct FBFFloorMarkSlide;
struct FBFFloorMarkStream;
struct FGameplayCueParameters;
struct FGameplayTag;

// Holds the marks of the fight on the floor, oldest first. They belong to the world, so they outlast the boss, and a retry takes them away.
UCLASS()
class BOSSFIGHT_API UBFFloorMarkSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// A cue happened on Target. Leaves its spots and watches the paw that landed with it.
	void HandleCue(const UBFFloorMarkSettings& Settings, const FGameplayTag& Cue, const AActor& Target, const FGameplayCueParameters& Parameters);
	// From here on the effects of the cue leave marks, until EndStream with the same source.
	void BeginStream(const UBFFloorMarkSettings& Settings, const FGameplayTag& Cue, const AActor& Target, const UObject& Source, TConstArrayView<TObjectPtr<UFXSystemComponent>> Effects);
	void EndStream(const UObject& Source);

	// Floor is a place on the floor. The length runs along Yaw, in degrees.
	void AddMark(const UBFFloorMarkSettings& Settings, const FBFFloorMarkShape& Shape, const FVector& Floor, float Yaw);
	void Clear();

	// The marks that stay, oldest first. One that fades is not among them.
	TConstArrayView<TObjectPtr<UDecalComponent>> GetMarks() const { return Marks; }
	TConstArrayView<TObjectPtr<UDecalComponent>> GetFadingMarks() const { return FadingMarks; }

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return !Streams.IsEmpty() || !Slides.IsEmpty(); }
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FStream
	{
		TWeakObjectPtr<const UBFFloorMarkSettings> Settings;
		int32 Index = INDEX_NONE;
		TWeakObjectPtr<const AActor> Target;
		TWeakObjectPtr<const UObject> Source;
		TArray<TWeakObjectPtr<UFXSystemComponent>> Effects;
		TArray<FVector2D> Places;
	};

	struct FSlide
	{
		TWeakObjectPtr<const UBFFloorMarkSettings> Settings;
		int32 Index = INDEX_NONE;
		TWeakObjectPtr<const USkeletalMeshComponent> Mesh;
		int32 Paw = INDEX_NONE;
		FVector Start = FVector::ZeroVector;
		FVector Last = FVector::ZeroVector;
		// The middle of the claws' tips.
		FVector StartTips = FVector::ZeroVector;
		FVector LastTips = FVector::ZeroVector;
		double LastTime = 0.0;
	};

	void AdvanceStream(FStream& Stream);
	// False once the paw has stopped or left the floor. The mark is made then.
	bool AdvanceSlide(FSlide& Slide);
	void BeginSlides(const UBFFloorMarkSettings& Settings, const FGameplayTag& Cue, const AActor& Target, const FVector& Landing);
	static FVector FindTips(const FBFFloorMarkSlide& Row, const USkeletalMeshComponent& Mesh, int32 Paw);
	// The floor that the actor stands on, at the place. Unset when something stands between From and it, or when there is none.
	TOptional<FVector> FindFloor(const AActor& Target, const FVector& From, const FVector2D& Place) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> Marks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> FadingMarks;

	TArray<FStream> Streams;
	TArray<FSlide> Slides;
};
