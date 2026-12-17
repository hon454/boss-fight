#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "BFDebugOverlaySubsystem.generated.h"

class APlayerController;
class UAbilitySystemComponent;
class UCanvas;
struct FOnAttributeChangeData;

struct FBFDebugOverlayTarget
{
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
	FDelegateHandle HPChangedHandle;
	TOptional<float> LastDamage;
};

UCLASS()
class BOSSFIGHT_API UBFDebugOverlaySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	APawn* GetPlayerPawn() const;
	void DrawSweeps() const;
	void DrawEnemySweeps() const;
	void DrawBossProjectiles() const;
	void DrawIFrames() const;
	void TrackTargets();
	void UntrackTargets();
	void OnTargetHPChanged(const FOnAttributeChangeData& Data, TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem);
	void DrawText(UCanvas* Canvas, APlayerController* PlayerController);
	void DrawInputBuffer(UCanvas& Canvas, float X, float& Y) const;
	void DrawWindows(UCanvas& Canvas, float X, float& Y) const;
	void DrawDamage(UCanvas& Canvas, float X, float& Y) const;

	TArray<FBFDebugOverlayTarget> Targets;
	FDelegateHandle DebugDrawHandle;
};
