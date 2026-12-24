#include "Debug/BFDebugOverlaySubsystem.h"

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystemGlobals.h"
#include "Boss/BFBossProjectileComponent.h"
#include "Combat/BFHitSweepComponent.h"
#include "Combat/BFTargetable.h"
#include "Debug/DebugDrawService.h"
#include "DrawDebugHelpers.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffectExtension.h"
#include "HAL/IConsoleManager.h"

#if ENABLE_DRAW_DEBUG
namespace BFDebugOverlay
{
	TAutoConsoleVariable<bool> CVarSweeps(TEXT("bf.Overlay.Sweeps"), false,
		TEXT("Draws the sweeps of the player's last Hit Window: the capsule of each sweep and the points it hit. Sweeps that hit are green, the others red."));
	TAutoConsoleVariable<float> CVarSweepThickness(TEXT("bf.Overlay.SweepThickness"), 0.5f,
		TEXT("Line thickness of the sweep capsules and lines drawn by bf.Overlay.Sweeps."));
	TAutoConsoleVariable<float> CVarHitSweepThicknessScale(TEXT("bf.Overlay.HitSweepThicknessScale"), 2.f,
		TEXT("Multiplier of bf.Overlay.SweepThickness for the sweeps that hit, so they stand out from the others."));
	TAutoConsoleVariable<bool> CVarInputBuffer(TEXT("bf.Overlay.InputBuffer"), false,
		TEXT("Shows the buffered input of the player and its time left, or that it waits for its Cancel Window."));
	TAutoConsoleVariable<bool> CVarWindows(TEXT("bf.Overlay.Windows"), false,
		TEXT("Shows which Cancel Windows and input windows of the player are open."));
	TAutoConsoleVariable<bool> CVarDamage(TEXT("bf.Overlay.Damage"), false,
		TEXT("Shows the HP of each Lock-On target and the last damage it took."));
	TAutoConsoleVariable<bool> CVarBossProjectiles(TEXT("bf.Overlay.BossProjectiles"), false,
		TEXT("Draws the sphere sweeps of boss projectiles (breath spheres, fireballs, explosions) of the last half second. Sweeps that hit are green, the others red."));
	TAutoConsoleVariable<bool> CVarEnemySweeps(TEXT("bf.Overlay.EnemySweeps"), false,
		TEXT("Draws in yellow where each enemy's attacks hit this frame: the capsules of an open Hit Window on its bones and the spheres of its projectiles (breath spheres, fireballs, explosions)."));
	TAutoConsoleVariable<bool> CVarIFrames(TEXT("bf.Overlay.IFrames"), false,
		TEXT("Draws a yellow sphere around the player while State.IFrames is on."));

	constexpr float TextLeft = 40.f;
	constexpr float TextTopFraction = 0.2f;
	constexpr float SectionGap = 8.f;
	constexpr float HitPointSize = 14.f;
	const FColor SweepColor = FColor::Red;
	const FColor HitSweepColor = FColor::Green;
	const FColor SubstepSweepColor = FColor::Magenta;
	const FColor HitPointColor = FColor::Yellow;
	const FColor EnemySweepColor = FColor::Yellow;
	const FColor IFramesColor = FColor::Yellow;
	constexpr int32 IFramesSphereSegments = 16;
	constexpr int32 ProjectileSphereSegments = 16;
	constexpr double CurrentProjectileSweepSeconds = 0.1;
	constexpr float IFramesSphereThickness = 0.5f;
	constexpr float EnemySweepThickness = 1.f;
	const FLinearColor HeadingColor = FLinearColor::White;
	const FLinearColor OpenColor = FLinearColor::Green;
	const FLinearColor ClosedColor = FLinearColor::Gray;
	const FLinearColor ValueColor = FLinearColor::Yellow;

	bool IsAnyOn()
	{
		return CVarSweeps.GetValueOnGameThread() || CVarEnemySweeps.GetValueOnGameThread() || CVarBossProjectiles.GetValueOnGameThread() || CVarIFrames.GetValueOnGameThread() || CVarInputBuffer.GetValueOnGameThread() || CVarWindows.GetValueOnGameThread() || CVarDamage.GetValueOnGameThread();
	}

	bool IsTextOn()
	{
		return CVarInputBuffer.GetValueOnGameThread() || CVarWindows.GetValueOnGameThread() || CVarDamage.GetValueOnGameThread();
	}

	void DrawLine(UCanvas& Canvas, float X, float& Y, const FString& Text, const FLinearColor& Color)
	{
		FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), GEngine->GetMediumFont(), Color);
		Item.EnableShadow(FLinearColor::Black);
		Canvas.DrawItem(Item);
		Y += Item.DrawnSize.Y;
	}

	TArray<FBFHitSweepRecord> GetCurrentSweeps(TConstArrayView<FBFHitSweepRecord> Sweeps)
	{
		TArray<FBFHitSweepRecord> Current;
		if (Sweeps.IsEmpty())
		{
			return Current;
		}
		const int64 LastFrame = Sweeps.Last().Frame;
		float LastPosition = -UE_BIG_NUMBER;
		for (const FBFHitSweepRecord& Record : Sweeps)
		{
			if (Record.Frame == LastFrame)
			{
				LastPosition = FMath::Max(LastPosition, Record.EndPosition);
			}
		}
		for (const FBFHitSweepRecord& Record : Sweeps)
		{
			if (Record.Frame == LastFrame && FMath::IsNearlyEqual(Record.EndPosition, LastPosition))
			{
				Current.Add(Record);
			}
		}
		return Current;
	}

	TArray<FBFBossProjectileSweepRecord> GetCurrentProjectileSweeps(TConstArrayView<FBFBossProjectileSweepRecord> Sweeps, double Now)
	{
		if (Sweeps.IsEmpty() || Now - Sweeps.Last().Time > CurrentProjectileSweepSeconds)
		{
			return {};
		}
		const double LastTime = Sweeps.Last().Time;
		return Sweeps.FilterByPredicate([LastTime](const FBFBossProjectileSweepRecord& Record) { return Record.Time == LastTime; });
	}

	const UBFAbilitySystemComponent* GetBFAbilitySystem(const AActor* Actor)
	{
		return Cast<UBFAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor));
	}
}
#endif

void UBFDebugOverlaySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if ENABLE_DRAW_DEBUG
	DebugDrawHandle = UDebugDrawService::Register(TEXT("Game"), FDebugDrawDelegate::CreateUObject(this, &ThisClass::DrawText));
#endif
}

void UBFDebugOverlaySubsystem::Deinitialize()
{
#if ENABLE_DRAW_DEBUG
	UDebugDrawService::Unregister(DebugDrawHandle);
	DebugDrawHandle.Reset();
	UntrackTargets();
#endif
	Super::Deinitialize();
}

bool UBFDebugOverlaySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
#if ENABLE_DRAW_DEBUG
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
#else
	return false;
#endif
}

TStatId UBFDebugOverlaySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBFDebugOverlaySubsystem, STATGROUP_Tickables);
}

bool UBFDebugOverlaySubsystem::IsTickable() const
{
#if ENABLE_DRAW_DEBUG
	return BFDebugOverlay::IsAnyOn() || !Targets.IsEmpty();
#else
	return false;
#endif
}

void UBFDebugOverlaySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
#if ENABLE_DRAW_DEBUG
	if (BFDebugOverlay::CVarSweeps.GetValueOnGameThread())
	{
		DrawSweeps();
	}
	if (BFDebugOverlay::CVarEnemySweeps.GetValueOnGameThread())
	{
		DrawEnemySweeps();
	}
	if (BFDebugOverlay::CVarBossProjectiles.GetValueOnGameThread())
	{
		DrawBossProjectiles();
	}
	if (BFDebugOverlay::CVarIFrames.GetValueOnGameThread())
	{
		DrawIFrames();
	}
	if (BFDebugOverlay::CVarDamage.GetValueOnGameThread())
	{
		TrackTargets();
	}
	else
	{
		UntrackTargets();
	}
#endif
}

APawn* UBFDebugOverlaySubsystem::GetPlayerPawn() const
{
	const APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return PlayerController ? PlayerController->GetPawn() : nullptr;
}

void UBFDebugOverlaySubsystem::DrawSweeps() const
{
#if ENABLE_DRAW_DEBUG
	const APawn* Pawn = GetPlayerPawn();
	const UBFHitSweepComponent* HitSweep = Pawn ? Pawn->FindComponentByClass<UBFHitSweepComponent>() : nullptr;
	if (!HitSweep)
	{
		return;
	}
	UWorld* World = GetWorld();
	const float SweepThickness = BFDebugOverlay::CVarSweepThickness.GetValueOnGameThread();
	const float HitSweepThickness = SweepThickness * BFDebugOverlay::CVarHitSweepThicknessScale.GetValueOnGameThread();
	const TConstArrayView<FBFHitSweepRecord> Sweeps = HitSweep->GetLastHitWindowSweeps();
	for (const bool bDrawHitSweeps : { false, true })
	{
		for (int32 Index = 0; Index < Sweeps.Num(); ++Index)
		{
			const FBFHitSweepRecord& Record = Sweeps[Index];
			if (Record.HitActors.IsEmpty() == bDrawHitSweeps)
			{
				continue;
			}
			const bool bLastOfFrame = !Sweeps.IsValidIndex(Index + 1) || Sweeps[Index + 1].Frame != Record.Frame;
			const float Thickness = bDrawHitSweeps ? HitSweepThickness : SweepThickness;
			const FColor Color = bDrawHitSweeps ? BFDebugOverlay::HitSweepColor
				: bLastOfFrame ? BFDebugOverlay::SweepColor
				: BFDebugOverlay::SubstepSweepColor;
			DrawDebugCapsule(World, Record.End, Record.HalfHeight, Record.Radius, Record.Rotation.Quaternion(), Color, false, -1.f, SDPG_World, Thickness);
			DrawDebugLine(World, Record.Start, Record.End, Color, false, -1.f, SDPG_World, Thickness);
			for (const FVector& Point : Record.HitPoints)
			{
				DrawDebugPoint(World, Point, BFDebugOverlay::HitPointSize, BFDebugOverlay::HitPointColor, false, -1.f, SDPG_Foreground);
			}
		}
	}
#endif
}

void UBFDebugOverlaySubsystem::DrawEnemySweeps() const
{
#if ENABLE_DRAW_DEBUG
	UWorld* World = GetWorld();
	const APawn* PlayerPawn = GetPlayerPawn();
	const float Thickness = BFDebugOverlay::EnemySweepThickness;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (*It == PlayerPawn)
		{
			continue;
		}
		const UBFHitSweepComponent* HitSweep = It->FindComponentByClass<UBFHitSweepComponent>();
		if (HitSweep && HitSweep->IsHitWindowActive())
		{
			for (const FBFHitSweepRecord& Record : BFDebugOverlay::GetCurrentSweeps(HitSweep->GetLastHitWindowSweeps()))
			{
				DrawDebugCapsule(World, Record.End, Record.HalfHeight, Record.Radius, Record.Rotation.Quaternion(), BFDebugOverlay::EnemySweepColor, false, -1.f, SDPG_World, Thickness);
			}
		}
		if (const UBFBossProjectileComponent* Projectiles = It->FindComponentByClass<UBFBossProjectileComponent>())
		{
			for (const FBFBossProjectileSweepRecord& Record : BFDebugOverlay::GetCurrentProjectileSweeps(Projectiles->GetRecentSweeps(), World->GetTimeSeconds()))
			{
				DrawDebugSphere(World, Record.To, Record.Radius, BFDebugOverlay::ProjectileSphereSegments, BFDebugOverlay::EnemySweepColor, false, -1.f, SDPG_World, Thickness);
			}
		}
	}
#endif
}

void UBFDebugOverlaySubsystem::DrawBossProjectiles() const
{
#if ENABLE_DRAW_DEBUG
	UWorld* World = GetWorld();
	const float Thickness = BFDebugOverlay::CVarSweepThickness.GetValueOnGameThread();
	const float HitThickness = Thickness * BFDebugOverlay::CVarHitSweepThicknessScale.GetValueOnGameThread();
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const UBFBossProjectileComponent* Projectiles = It->FindComponentByClass<UBFBossProjectileComponent>();
		if (!Projectiles)
		{
			continue;
		}
		for (const FBFBossProjectileSweepRecord& Record : Projectiles->GetRecentSweeps())
		{
			const FColor Color = Record.bHit ? BFDebugOverlay::HitSweepColor : BFDebugOverlay::SweepColor;
			const float LineThickness = Record.bHit ? HitThickness : Thickness;
			DrawDebugSphere(World, Record.To, Record.Radius, BFDebugOverlay::ProjectileSphereSegments, Color, false, -1.f, SDPG_World, LineThickness);
			DrawDebugLine(World, Record.From, Record.To, Color, false, -1.f, SDPG_World, LineThickness);
		}
	}
#endif
}

void UBFDebugOverlaySubsystem::DrawIFrames() const
{
#if ENABLE_DRAW_DEBUG
	const APawn* Pawn = GetPlayerPawn();
	const UBFAbilitySystemComponent* AbilitySystem = BFDebugOverlay::GetBFAbilitySystem(Pawn);
	if (!AbilitySystem || !AbilitySystem->HasMatchingGameplayTag(BFGameplayTags::State_IFrames))
	{
		return;
	}
	float CollisionRadius = 0.f;
	float CollisionHalfHeight = 0.f;
	Pawn->GetSimpleCollisionCylinder(CollisionRadius, CollisionHalfHeight);
	DrawDebugSphere(GetWorld(), Pawn->GetActorLocation(), FMath::Max(CollisionRadius, CollisionHalfHeight), BFDebugOverlay::IFramesSphereSegments,
		BFDebugOverlay::IFramesColor, false, -1.f, SDPG_World, BFDebugOverlay::IFramesSphereThickness);
#endif
}

void UBFDebugOverlaySubsystem::TrackTargets()
{
#if ENABLE_DRAW_DEBUG
	Targets.RemoveAll([](const FBFDebugOverlayTarget& Target) { return !Target.AbilitySystem.IsValid(); });
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!It->Implements<UBFTargetable>())
		{
			continue;
		}
		UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(*It);
		if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(UBFCombatAttributeSet::GetHPAttribute())
			|| Targets.ContainsByPredicate([AbilitySystem](const FBFDebugOverlayTarget& Target) { return Target.AbilitySystem == AbilitySystem; }))
		{
			continue;
		}
		FBFDebugOverlayTarget& Target = Targets.AddDefaulted_GetRef();
		Target.AbilitySystem = AbilitySystem;
		Target.HPChangedHandle = AbilitySystem->GetGameplayAttributeValueChangeDelegate(UBFCombatAttributeSet::GetHPAttribute())
			.AddUObject(this, &ThisClass::OnTargetHPChanged, TWeakObjectPtr<UAbilitySystemComponent>(AbilitySystem));
	}
#endif
}

void UBFDebugOverlaySubsystem::UntrackTargets()
{
	for (const FBFDebugOverlayTarget& Target : Targets)
	{
		if (UAbilitySystemComponent* AbilitySystem = Target.AbilitySystem.Get())
		{
			AbilitySystem->GetGameplayAttributeValueChangeDelegate(UBFCombatAttributeSet::GetHPAttribute()).Remove(Target.HPChangedHandle);
		}
	}
	Targets.Reset();
}

void UBFDebugOverlaySubsystem::OnTargetHPChanged(const FOnAttributeChangeData& Data, TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem)
{
	const float Damage = Data.GEModData ? -Data.GEModData->EvaluatedData.Magnitude : Data.OldValue - Data.NewValue;
	if (Damage <= 0.f)
	{
		return;
	}
	if (FBFDebugOverlayTarget* Target = Targets.FindByPredicate([&AbilitySystem](const FBFDebugOverlayTarget& Candidate) { return Candidate.AbilitySystem == AbilitySystem; }))
	{
		Target->LastDamage = Damage;
	}
}

void UBFDebugOverlaySubsystem::DrawText(UCanvas* Canvas, APlayerController* PlayerController)
{
#if ENABLE_DRAW_DEBUG
	if (!Canvas || !PlayerController || PlayerController->GetWorld() != GetWorld() || !BFDebugOverlay::IsTextOn())
	{
		return;
	}
	const float X = BFDebugOverlay::TextLeft;
	float Y = Canvas->ClipY * BFDebugOverlay::TextTopFraction;
	if (BFDebugOverlay::CVarInputBuffer.GetValueOnGameThread())
	{
		DrawInputBuffer(*Canvas, X, Y);
		Y += BFDebugOverlay::SectionGap;
	}
	if (BFDebugOverlay::CVarWindows.GetValueOnGameThread())
	{
		DrawWindows(*Canvas, X, Y);
		Y += BFDebugOverlay::SectionGap;
	}
	if (BFDebugOverlay::CVarDamage.GetValueOnGameThread())
	{
		DrawDamage(*Canvas, X, Y);
	}
#endif
}

void UBFDebugOverlaySubsystem::DrawInputBuffer(UCanvas& Canvas, float X, float& Y) const
{
#if ENABLE_DRAW_DEBUG
	BFDebugOverlay::DrawLine(Canvas, X, Y, TEXT("선입력"), BFDebugOverlay::HeadingColor);
	const UBFAbilitySystemComponent* AbilitySystem = BFDebugOverlay::GetBFAbilitySystem(GetPlayerPawn());
	const TOptional<FBFBufferedInput>* Stored = AbilitySystem ? &AbilitySystem->GetBufferedInput() : nullptr;
	if (!Stored || !Stored->IsSet())
	{
		BFDebugOverlay::DrawLine(Canvas, X, Y, TEXT("  없음"), BFDebugOverlay::ClosedColor);
		return;
	}
	const FString Left = (*Stored)->WaitsForCancelWindow()
		? FString(TEXT("캔슬까지"))
		: FString::Printf(TEXT("남은 시간 %.2f초"), FMath::Max(0.0, AbilitySystem->GetBufferedInputSecondsLeft()));
	BFDebugOverlay::DrawLine(Canvas, X, Y, FString::Printf(TEXT("  %s  %s"), *(*Stored)->InputTag.ToString(), *Left), BFDebugOverlay::ValueColor);
#endif
}

void UBFDebugOverlaySubsystem::DrawWindows(UCanvas& Canvas, float X, float& Y) const
{
#if ENABLE_DRAW_DEBUG
	struct FBFDebugOverlayWindow
	{
		FGameplayTag Tag;
		const TCHAR* Label;
	};
	const FBFDebugOverlayWindow Windows[] = {
		{ BFGameplayTags::State_CancelWindow_Attack, TEXT("공격 캔슬 타이밍") },
		{ BFGameplayTags::State_CancelWindow_Dodge, TEXT("회피 캔슬 타이밍") },
		{ BFGameplayTags::State_CancelWindow_Move, TEXT("이동 캔슬 타이밍") },
		{ BFGameplayTags::State_CancelWindow_Guard, TEXT("가드 캔슬 타이밍") },
		{ BFGameplayTags::State_CancelWindow_Flask, TEXT("Flask 캔슬 타이밍") },
		{ BFGameplayTags::State_InputWindow_Dodge, TEXT("회피 입력 접수 구간") },
		{ BFGameplayTags::State_InputWindow_Flask, TEXT("Flask 입력 접수 구간") },
	};

	BFDebugOverlay::DrawLine(Canvas, X, Y, TEXT("구간"), BFDebugOverlay::HeadingColor);
	const UBFAbilitySystemComponent* AbilitySystem = BFDebugOverlay::GetBFAbilitySystem(GetPlayerPawn());
	for (const FBFDebugOverlayWindow& Window : Windows)
	{
		const bool bOpen = AbilitySystem && AbilitySystem->HasMatchingGameplayTag(Window.Tag);
		BFDebugOverlay::DrawLine(Canvas, X, Y, FString::Printf(TEXT("  %s  %s"), Window.Label, bOpen ? TEXT("열림") : TEXT("닫힘")),
			bOpen ? BFDebugOverlay::OpenColor : BFDebugOverlay::ClosedColor);
	}
#endif
}

void UBFDebugOverlaySubsystem::DrawDamage(UCanvas& Canvas, float X, float& Y) const
{
#if ENABLE_DRAW_DEBUG
	BFDebugOverlay::DrawLine(Canvas, X, Y, TEXT("피해"), BFDebugOverlay::HeadingColor);
	for (const FBFDebugOverlayTarget& Target : Targets)
	{
		const UAbilitySystemComponent* AbilitySystem = Target.AbilitySystem.Get();
		if (!AbilitySystem)
		{
			continue;
		}
		const FString LastDamage = Target.LastDamage.IsSet() ? FString::Printf(TEXT("%.1f"), Target.LastDamage.GetValue()) : FString(TEXT("-"));
		BFDebugOverlay::DrawLine(Canvas, X, Y, FString::Printf(TEXT("  %s  HP %.1f / %.1f  마지막 피해 %s"), *GetNameSafe(AbilitySystem->GetAvatarActor()),
			AbilitySystem->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), AbilitySystem->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()), *LastDamage),
			BFDebugOverlay::ValueColor);
	}
#endif
}
