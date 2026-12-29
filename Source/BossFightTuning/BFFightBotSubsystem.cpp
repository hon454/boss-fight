#include "BFFightBotSubsystem.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BFCheatSubsystem.h"
#include "BFSoundSwitches.h"
#include "BFTuningCatalog.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "BossFightTuning.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFLockOnComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HardwareInfo.h"
#include "Input/BFInputConfig.h"
#include "InputActionValue.h"
#include "LegacyScreenPercentageDriver.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Player/BFIntroSubsystem.h"
#include "Player/BFPlayerController.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Scalability.h"
#include "UI/BFBlackCoverWidget.h"
#include "UI/BFHUD.h"
#include "UI/BFResultMenuViewModel.h"

CSV_DEFINE_CATEGORY(BFFightBot, true);

namespace
{
	constexpr double LockOnPressSeconds = 0.5;
	constexpr float LookDegrees = 8.f;
	constexpr float SwordHeight = 100.f;

	const TCHAR* const AttackPrefix = TEXT("DA_Dragon_Attack_");

	FString GetAttackName(const UBFBossAttackDefinition* Attack)
	{
		FString Name = Attack ? Attack->GetName() : FString();
		Name.RemoveFromStart(AttackPrefix);
		return Name;
	}

	FString DescribeTags(const UAbilitySystemComponent& ASC)
	{
		FGameplayTagContainer Tags;
		ASC.GetOwnedGameplayTags(Tags);
		return Tags.ToStringSimple();
	}

	FVector GetWayToBoss(const ABFPlayerCharacter& Player, const ABFBossCharacter& Boss)
	{
		const TOptional<float> LockOnYaw = Player.GetLockOn()->GetFacingYaw();
		return LockOnYaw.IsSet() ? FRotator(0.0, *LockOnYaw, 0.0).Vector() : (Boss.GetActorLocation() - Player.GetActorLocation()).GetSafeNormal2D();
	}

	TOptional<FVector> FindPartInReach(const USkeletalMeshComponent& Mesh, const FVector& Place)
	{
		TOptional<FVector> Nearest;
		const UPhysicsAsset* Bodies = Mesh.GetPhysicsAsset();
		if (!Bodies)
		{
			return Nearest;
		}
		for (const USkeletalBodySetup* Body : Bodies->SkeletalBodySetups)
		{
			FVector Point;
			FVector Normal;
			// It leaves the point unset for a body without a sphere, a capsule or a box.
			if (Body->GetClosestPointAndNormal(Place, Mesh.GetSocketTransform(Body->BoneName), Point, Normal) == FLT_MAX)
			{
				continue;
			}
			if (FMath::Abs(Point.Z - Place.Z) <= SwordHeight && (!Nearest || FVector::DistSquared2D(Point, Place) < FVector::DistSquared2D(*Nearest, Place)))
			{
				Nearest = Point;
			}
		}
		return Nearest;
	}

	const TCHAR* GetPhaseName(EBFFightBotPhase Phase)
	{
		switch (Phase)
		{
		case EBFFightBotPhase::Meeting: return TEXT("meeting");
		case EBFFightBotPhase::Fighting: return TEXT("fighting");
		case EBFFightBotPhase::Result: return TEXT("result");
		case EBFFightBotPhase::Done: return TEXT("done");
		}
		return TEXT("");
	}
}

TOptional<FBFFightBotOptions> FBFFightBotOptions::Read(const TCHAR* CommandLine)
{
	FBFFightBotOptions Options;
	const bool bHasNumber = FParse::Value(CommandLine, TEXT("-BFFightBot="), Options.NumFights);
	if (!bHasNumber && !FParse::Param(CommandLine, TEXT("BFFightBot")))
	{
		return TOptional<FBFFightBotOptions>();
	}
	Options.NumFights = FMath::Max(Options.NumFights, 1);
	FParse::Value(CommandLine, TEXT("-BFBotSeed="), Options.Seed);
	FParse::Value(CommandLine, TEXT("-BFBotCommit="), Options.Commit);
	FParse::Value(CommandLine, TEXT("-BFBotNote="), Options.Note);
	if (!FParse::Value(CommandLine, TEXT("-BFBotRecord="), Options.RecordFile))
	{
		Options.RecordFile = FPaths::ProjectSavedDir() / TEXT("FightBot") / TEXT("record.json");
	}
	Options.bCsv = FParse::Param(CommandLine, TEXT("BFBotCsv"));
	Options.bHoldsAttacks = FParse::Param(CommandLine, TEXT("BFBotHoldAttacks"));
	return Options;
}

bool UBFFightBotSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return Super::ShouldCreateSubsystem(Outer) && FBFFightBotOptions::Read(FCommandLine::Get()).IsSet();
}

bool UBFFightBotSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game;
}

TStatId UBFFightBotSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBFFightBotSubsystem, STATGROUP_Tickables);
}

void UBFFightBotSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Options = FBFFightBotOptions::Read(FCommandLine::Get()).Get(FBFFightBotOptions());
	Random.Initialize(Options.Seed);
	Record.Commit = Options.Commit;
	Record.Note = Options.Note;
	Record.StartedAt = FDateTime::UtcNow().ToIso8601();
	RoundStart = GetNow();
	BossHPFellAt = RoundStart;
	UE_LOG(LogBFTuning, Display, TEXT("BFFightBot starts fights=%d seed=%d record=%s"), Options.NumFights, Options.Seed, *Options.RecordFile);
}

// The start of this frame, after the wait for the frame rate. The engine's CSV measures its frames at the same place.
double UBFFightBotSubsystem::GetNow() const
{
	return FApp::GetCurrentTime();
}

FString UBFFightBotSubsystem::FScene::ListMissing() const
{
	const TPair<const TCHAR*, const UObject*> Parts[] = { { TEXT("controller"), Controller }, { TEXT("player"), Player }, { TEXT("boss"), Boss }, { TEXT("HUD"), HUD }, { TEXT("flow"), Flow },
		{ TEXT("cheats"), Cheats }, { TEXT("input"), Input } };
	FString Names;
	for (const TPair<const TCHAR*, const UObject*>& Part : Parts)
	{
		if (!Part.Value)
		{
			Names += Names.IsEmpty() ? Part.Key : FString(TEXT(", ")) + Part.Key;
		}
	}
	return Names;
}

UBFFightBotSubsystem::FScene UBFFightBotSubsystem::FindScene() const
{
	FScene Scene;
	UWorld* World = GetWorld();
	Scene.Controller = Cast<ABFPlayerController>(World->GetFirstPlayerController());
	Scene.Player = Scene.Controller ? Cast<ABFPlayerCharacter>(Scene.Controller->GetPawn()) : nullptr;
	Scene.HUD = Scene.Controller ? Scene.Controller->GetHUD<ABFHUD>() : nullptr;
	Scene.Input = Scene.Controller ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Scene.Controller->GetLocalPlayer()) : nullptr;
	Scene.Flow = World->GetSubsystem<UBFFightFlowSubsystem>();
	Scene.Cheats = World->GetSubsystem<UBFCheatSubsystem>();
	Scene.Boss = Scene.Cheats ? Scene.Cheats->FindBoss() : nullptr;
	return Scene;
}

void UBFFightBotSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Phase == EBFFightBotPhase::Done)
	{
		ExitGame();
		return;
	}
	const FScene Scene = FindScene();
	if (Phase == EBFFightBotPhase::Fighting)
	{
		RecordFrame();
	}
	LastFrameStart = GetNow();
	if (Scene.IsComplete())
	{
		if (!bRoundStarted)
		{
			StartRound(Scene);
		}
		LookAtFight(Scene);
		WriteCsv(Scene);
		if (Phase == EBFFightBotPhase::Meeting && Scene.Flow->HasFightBegun(*Scene.Boss))
		{
			StartFight(Scene);
		}
		if (Phase == EBFFightBotPhase::Fighting)
		{
			const bool bLost = Scene.Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
			if (bLost || Scene.Flow->IsBossDefeated())
			{
				bHasLost |= bLost;
				EndFight(bLost ? TEXT("loss") : TEXT("win"));
			}
		}
		if (Phase == EBFFightBotPhase::Result)
		{
			LetGo(Scene);
			UpdateResult(Scene);
		}
		else
		{
			Act(Scene, DeltaTime);
		}
	}
	if (Phase != EBFFightBotPhase::Done)
	{
		CheckStall(Scene);
	}
}

void UBFFightBotSubsystem::StartRound(const FScene& Scene)
{
	bRoundStarted = true;
	Phase = EBFFightBotPhase::Meeting;
	Plan = FBFFightBotPlan();
	RoundStart = GetNow();
	BossHPFellAt = RoundStart;
	Look.BossHP = Scene.Boss->GetAbilitySystemComponent()->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
	NextLockOn = 0.0;
	ScreenClearSince.Reset();
	FBFFightBotFight& Fight = Record.Fights.AddDefaulted_GetRef();
	Fight.bMortal = BFFightBotRules::IsMortalFight(Record.Fights.Num() - 1, Options.NumFights, bHasLost);
	Fight.LowestPlayerHP = Scene.Player->GetAbilitySystemComponent()->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
	// A longer array in the middle of the fight would be a hitch of the bot's own.
	Fight.FrameMs.Reserve(FMath::CeilToInt32(BFFightBotRules::LongestFightSeconds * 60.0));
	Fight.Hitches.Reserve(1024);
	LookTilt = 0.f;
	Scene.Cheats->SetInvulnerability(Fight.bMortal ? EBFInvulnerability::Off : EBFInvulnerability::NoDamage);
	UE_LOG(LogBFTuning, Display, TEXT("BFFightBot round=%d mortal=%d"), Record.Fights.Num(), Fight.bMortal ? 1 : 0);
}

void UBFFightBotSubsystem::StartFight(const FScene& Scene)
{
	Phase = EBFFightBotPhase::Fighting;
	BossHPFellAt = GetNow();
	if (!bSettingsRead)
	{
		ReadSettings();
		bSettingsRead = true;
	}
#if CSV_PROFILER
	if (Options.bCsv)
	{
		FCsvProfiler::Get()->BeginCapture(-1, FPaths::GetPath(Options.RecordFile), FString::Printf(TEXT("fight%d.csv"), Record.Fights.Num()));
	}
#endif
	UE_LOG(LogBFTuning, Display, TEXT("BFFightBot fight=%d begins frame=%llu"), Record.Fights.Num(), GFrameCounter);
}

void UBFFightBotSubsystem::RecordFrame()
{
	const double Now = GetNow();
	Record.Fights.Last().AddFrame(GFrameCounter - 1, static_cast<float>((Now - LastFrameStart) * 1000.0), Look.BossAttack, Look.BossAttack.IsEmpty() ? 0.0 : LastFrameStart - AttackStart);
}

void UBFFightBotSubsystem::LookAtFight(const FScene& Scene)
{
	const UAbilitySystemComponent& PlayerASC = *Scene.Player->GetAbilitySystemComponent();
	FBFFightBotLook Now;
	Now.BossAttack = GetAttackName(Scene.Boss->GetCombat()->GetCurrentAttack());
	Now.BossHP = Scene.Boss->GetAbilitySystemComponent()->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
	Now.PlayerHP = PlayerASC.GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
	Now.bReacting = PlayerASC.HasMatchingGameplayTag(BFGameplayTags::State_HitReact);
	Now.bDodging = PlayerASC.HasMatchingGameplayTag(BFGameplayTags::State_Dodge);
	if (Now.BossAttack != Look.BossAttack)
	{
		AttackStart = GetNow();
	}
	if (Now.BossHP < Look.BossHP)
	{
		BossHPFellAt = GetNow();
	}
	Record.Fights.Last().Count(Look, Now);
	Look = Now;
}

// The engine's CSV has the camera of each frame. These are the places that the camera follows.
void UBFFightBotSubsystem::WriteCsv(const FScene& Scene) const
{
#if CSV_PROFILER
	if (!FCsvProfiler::Get()->IsCapturing())
	{
		return;
	}
	const auto Write = [](const TCHAR* Name, double Value) { FCsvProfiler::RecordCustomStat(Name, CSV_CATEGORY_INDEX(BFFightBot), static_cast<float>(Value), ECsvCustomStatOp::Set); };
	const FVector Player = Scene.Player->GetActorLocation();
	const FVector Velocity = Scene.Player->GetVelocity();
	const FVector Boss = Scene.Boss->GetActorLocation();
	const FVector Point = Scene.Player->GetLockOn()->GetPointLocation().Get(FVector::ZeroVector);
	Write(TEXT("PlayerX"), Player.X);
	Write(TEXT("PlayerY"), Player.Y);
	Write(TEXT("PlayerZ"), Player.Z);
	Write(TEXT("PlayerVelocityX"), Velocity.X);
	Write(TEXT("PlayerVelocityY"), Velocity.Y);
	Write(TEXT("BossX"), Boss.X);
	Write(TEXT("BossY"), Boss.Y);
	Write(TEXT("BossYaw"), Scene.Boss->GetActorRotation().Yaw);
	Write(TEXT("LockedOn"), Scene.Player->GetLockOn()->IsLockedOn() ? 1.0 : 0.0);
	Write(TEXT("PointX"), Point.X);
	Write(TEXT("PointY"), Point.Y);
	Write(TEXT("PointZ"), Point.Z);
	Write(TEXT("ControlYaw"), Scene.Controller->GetControlRotation().Yaw);
#endif
}

void UBFFightBotSubsystem::EndFight(const TCHAR* Result)
{
#if CSV_PROFILER
	if (Options.bCsv && Phase == EBFFightBotPhase::Fighting)
	{
		FCsvProfiler::Get()->EndCapture();
	}
#endif
	Phase = EBFFightBotPhase::Result;
	BossHPFellAt = GetNow();
	FBFFightBotFight& Fight = Record.Fights.Last();
	Fight.Result = Result;
	UE_LOG(LogBFTuning, Display, TEXT("BFFightBot fight=%d result=%s seconds=%.1f hitches=%d landed=%d taken=%d dodges=%d frame=%llu"), Record.Fights.Num(), Result, Fight.Seconds,
		Fight.Hitches.Num(), Fight.HitsLanded, Fight.HitsTaken, Fight.Dodges, GFrameCounter);
}

void UBFFightBotSubsystem::UpdateResult(const FScene& Scene)
{
	UBFResultMenuViewModel* Menu = Scene.HUD->GetResultMenu();
	if (!Menu || !Menu->CanChoose())
	{
		return;
	}
	if (Record.Fights.Num() < Options.NumFights)
	{
		// A game that crashes later leaves the fights before it.
		Save();
		Menu->RequestRetry();
		bRoundStarted = false;
		return;
	}
	FindUnusedAttacks();
	const bool bNeverLost = Options.NumFights > 1 && !bHasLost;
	Finish(bNeverLost ? TEXT("neverLost") : TEXT("finished"), bNeverLost ? EExitCode::NeverLost : EExitCode::Finished);
}

void UBFFightBotSubsystem::CheckStall(const FScene& Scene)
{
	const double Now = GetNow();
	const EBFFightBotStall Stall = BFFightBotRules::FindStall(Now - BossHPFellAt, Now - RoundStart);
	if (Stall == EBFFightBotStall::None)
	{
		return;
	}
	TMap<FString, FString>& Values = Record.Stall;
	Values.Add(TEXT("reason"), Stall == EBFFightBotStall::BossHPStands ? TEXT("bossHPStands") : TEXT("fightTooLong"));
	Values.Add(TEXT("phase"), GetPhaseName(Phase));
	Values.Add(TEXT("roundSeconds"), FString::SanitizeFloat(Now - RoundStart));
	Values.Add(TEXT("bossHP"), FString::SanitizeFloat(Look.BossHP));
	Values.Add(TEXT("bossAttack"), Look.BossAttack);
	Values.Add(TEXT("spacing"), Plan.Spacing == EBFFightBotSpacing::Melee ? TEXT("melee") : TEXT("away"));
	if (!Scene.IsComplete())
	{
		Values.Add(TEXT("missing"), Scene.ListMissing());
	}
	Values.Add(TEXT("player"), Scene.Player ? Scene.Player->GetActorLocation().ToCompactString() : TEXT("none"));
	Values.Add(TEXT("boss"), Scene.Boss ? Scene.Boss->GetActorLocation().ToCompactString() : TEXT("none"));
	if (Scene.Player && Scene.Boss)
	{
		const FBFFightBotView View = MakeView(Scene);
		Values.Add(TEXT("playerTags"), DescribeTags(*Scene.Player->GetAbilitySystemComponent()));
		Values.Add(TEXT("bossTags"), DescribeTags(*Scene.Boss->GetAbilitySystemComponent()));
		Values.Add(TEXT("partDistance"), FString::SanitizeFloat(View.PartDistance));
		Values.Add(TEXT("bossDistance"), FString::SanitizeFloat(View.ToBoss.Size()));
	}
	if (Phase != EBFFightBotPhase::Result && !Record.Fights.IsEmpty())
	{
		EndFight(TEXT("stuck"));
	}
	Finish(TEXT("stuck"), EExitCode::Stuck);
}

void UBFFightBotSubsystem::Finish(const TCHAR* Result, EExitCode ExitCode)
{
	Phase = EBFFightBotPhase::Done;
	Record.Result = Result;
	Code = Save() ? ExitCode : EExitCode::NoRecord;
	UE_LOG(LogBFTuning, Display, TEXT("BFFightBot ends result=%s fights=%d exit_code=%d record=%s"), Result, Record.Fights.Num(), static_cast<int32>(Code), *Options.RecordFile);
}

void UBFFightBotSubsystem::ExitGame()
{
#if CSV_PROFILER
	if (FCsvProfiler::Get()->IsCapturing() || FCsvProfiler::Get()->IsEndCapturePending() || FCsvProfiler::Get()->IsWritingFile())
	{
		return;
	}
#endif
	// Without force the game returns 0 on Windows, whatever the status is.
	FPlatformMisc::RequestExitWithStatus(Code != EExitCode::Finished, static_cast<uint8>(Code));
}

bool UBFFightBotSubsystem::Save()
{
	const bool bSaved = FFileHelper::SaveStringToFile(Record.ToJson(), *Options.RecordFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_CLOG(!bSaved, LogBFTuning, Error, TEXT("BFFightBot could not write %s"), *Options.RecordFile);
	return bSaved;
}

void UBFFightBotSubsystem::ReadSettings()
{
	TMap<FString, FString>& Settings = Record.Settings;
	FIntPoint Size = FIntPoint::ZeroValue;
	if (const UGameViewportClient* Viewport = GetWorld()->GetGameViewport(); Viewport && Viewport->Viewport)
	{
		Size = Viewport->Viewport->GetSizeXY();
		// r.ScreenPercentage is 0 when the engine picks the scale by the size of the screen.
		FStaticResolutionFractionHeuristic Scale;
		Scale.Settings.PullRunTimeRenderingSettings(Viewport->GetViewStatusForScreenPercentage());
		Scale.TotalDisplayedPixelCount = Size.X * Size.Y;
		Scale.DPIScale = Viewport->GetDPIScale();
		Settings.Add(TEXT("renderScalePercent"), LexToString(FMath::RoundToInt32(Scale.ResolveResolutionFraction() * 100.f)));
	}
	Settings.Add(TEXT("resolution"), FString::Printf(TEXT("%dx%d"), Size.X, Size.Y));
	const Scalability::FQualityLevels Quality = Scalability::GetQualityLevels();
	// One level for every group. The resolution scale has its own line.
	Scalability::FQualityLevels OneLevel = Quality;
	OneLevel.SetFromSingleQualityLevel(Quality.GetMinQualityLevel());
	OneLevel.ResolutionQuality = Quality.ResolutionQuality;
	Settings.Add(TEXT("qualityLevel"), LexToString(Quality == OneLevel ? Quality.GetMinQualityLevel() : -1));
	for (const TCHAR* Name : { TEXT("sg.ResolutionQuality"), TEXT("r.ScreenPercentage"), TEXT("r.VSync"), TEXT("t.MaxFPS"), TEXT("r.RayTracing") })
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		Settings.Add(Name, Variable ? Variable->GetString() : TEXT("none"));
	}
	Settings.Add(TEXT("frameRateLimit"), LexToString(FMath::RoundToInt32(GEngine->GetMaxTickRate(0.001f, true))));
	Settings.Add(TEXT("offscreen"), LexToString(FParse::Param(FCommandLine::Get(), TEXT("RenderOffScreen"))));
	Settings.Add(TEXT("speaker"), LexToString(BFSoundSwitches::IsOn(EBFSoundSwitch::Speaker)));
	Settings.Add(TEXT("build"), LexToString(FApp::GetBuildConfiguration()));
	Settings.Add(TEXT("rhi"), FHardwareInfo::GetHardwareInfo(NAME_RHI));
	Settings.Add(TEXT("gpu"), FPlatformMisc::GetPrimaryGPUBrand());
	Settings.Add(TEXT("cpu"), FPlatformMisc::GetCPUBrand().TrimStartAndEnd());
	Settings.Add(TEXT("seed"), LexToString(Options.Seed));
	Settings.Add(TEXT("csv"), LexToString(Options.bCsv));
}

void UBFFightBotSubsystem::FindUnusedAttacks()
{
	TSet<FString> Used;
	for (const FBFFightBotFight& Fight : Record.Fights)
	{
		for (const TPair<FString, int32>& Done : Fight.Attacks)
		{
			Used.Add(Done.Key);
		}
	}
	for (const UObject* Asset : BFTuningCatalog::FindAssets(*GetWorld()))
	{
		const FString Name = GetAttackName(Cast<UBFBossAttackDefinition>(Asset));
		if (!Name.IsEmpty() && !Used.Contains(Name))
		{
			Record.UnusedAttacks.Add(Name);
		}
	}
	Record.UnusedAttacks.Sort();
}

FBFFightBotView UBFFightBotSubsystem::MakeView(const FScene& Scene) const
{
	const UAbilitySystemComponent& ASC = *Scene.Player->GetAbilitySystemComponent();
	const FVector Place = Scene.Player->GetActorLocation();
	const float MaxStamina = ASC.GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute());
	FBFFightBotView View;
	View.Seconds = GetNow() - RoundStart;
	View.SecondsSinceHit = GetNow() - BossHPFellAt;
	const double WayYaw = GetWayToBoss(*Scene.Player, *Scene.Boss).Rotation().Yaw;
	View.ToBoss = FVector2D(Scene.Boss->GetActorLocation() - Place).GetRotated(-WayYaw);
	View.BossForward = FVector2D(Scene.Boss->GetActorForwardVector()).GetRotated(-WayYaw);
	View.PartDistance = View.ToBoss.Size();
	if (const TOptional<FVector> Part = FindPartInReach(*Scene.Boss->GetMesh(), Place))
	{
		View.PartDistance = FVector::Dist2D(Place, *Part);
		View.PartYaw = FMath::FindDeltaAngleDegrees(WayYaw, (*Part - Place).Rotation().Yaw);
	}
	View.StaminaShare = MaxStamina > 0.f ? ASC.GetNumericAttribute(UBFPlayerAttributeSet::GetStaminaAttribute()) / MaxStamina : 0.f;
	View.bLockedOn = Scene.Player->GetLockOn()->IsLockedOn();
	View.bBossAttacks = !Look.BossAttack.IsEmpty();
	View.bMortal = !Record.Fights.IsEmpty() && Record.Fights.Last().bMortal;
	View.bHoldsAttacks = Options.bHoldsAttacks;
	return View;
}

void UBFFightBotSubsystem::Act(const FScene& Scene, float DeltaSeconds)
{
	const UBFBlackCoverWidget* Opening = Scene.HUD->GetOpeningCover();
	const UBFIntroSubsystem* Intro = GetWorld()->GetSubsystem<UBFIntroSubsystem>();
	const bool bCanAct = BFFightBotRules::CanAct(Opening ? Opening->GetDarkness() : 0.f, Intro ? Intro->GetPhase() : EBFIntroPhase::Done, GetNow(), ScreenClearSince);
	// The intro holds the pawn's input. The tags would reach the abilities all the same.
	if (!bCanAct || !Scene.Player->InputEnabled())
	{
		bHasMoved = false;
		LetGo(Scene);
		return;
	}
	const FVector ToBoss = GetWayToBoss(*Scene.Player, *Scene.Boss);
	const float ControlYaw = Scene.Controller->GetControlRotation().Yaw;
	const FBFFightBotAction Action = BFFightBotRules::Decide(MakeView(Scene), Plan, Random);
	LookToward(Scene, FMath::FindDeltaAngleDegrees(ControlYaw, ToBoss.Rotation().Yaw), Action.bLockOn, DeltaSeconds);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ToBoss);
	const FVector Wanted = (ToBoss * Action.Move.X + Right * Action.Move.Y).RotateAngleAxis(-ControlYaw, FVector::UpVector);
	HoldStick(Scene, BFGameplayTags::InputTag_Move, FVector2D(Wanted.Y, Wanted.X));
	if (!bHasMoved && !Wanted.IsNearlyZero())
	{
		bHasMoved = true;
		UE_LOG(LogBFTuning, Display, TEXT("BFFightBot first move round=%d since_clear=%.3f frame=%llu"), Record.Fights.Num(), GetNow() - *ScreenClearSince, GFrameCounter);
	}
	HoldButton(Scene, BFGameplayTags::InputTag_Attack_Light, Action.bAttack);
	HoldButton(Scene, BFGameplayTags::InputTag_Dodge, Action.bDodge || Action.bSprint);
	HoldButton(Scene, BFGameplayTags::InputTag_Guard, Action.bGuard);
	HoldButton(Scene, BFGameplayTags::InputTag_Flask, Action.bFlask);
}

void UBFFightBotSubsystem::LookToward(const FScene& Scene, float YawOff, bool bLockOn, float DeltaSeconds)
{
	const UInputAction* LockOnAction = FindAction(Scene, BFGameplayTags::InputTag_LockOn);
	const bool bLockedOn = Scene.Player->GetLockOn()->IsLockedOn();
	const bool bLooksAway = !bLockedOn && FMath::Abs(YawOff) > LookDegrees;
	LookTilt = bLockedOn ? 0.f : BFFightBotRules::StepLookStick(LookTilt, YawOff, DeltaSeconds);
	HoldStick(Scene, BFGameplayTags::InputTag_Look_Stick, FVector2D(LookTilt, 0.0));
	if (LockOnAction && bLockedOn != bLockOn && !bLooksAway && GetNow() >= NextLockOn)
	{
		NextLockOn = GetNow() + LockOnPressSeconds;
		Scene.Input->InjectInputForAction(LockOnAction, FInputActionValue(true), {}, {});
	}
}

void UBFFightBotSubsystem::LetGo(const FScene& Scene)
{
	LookTilt = 0.f;
	HoldStick(Scene, BFGameplayTags::InputTag_Move, FVector2D::ZeroVector);
	HoldStick(Scene, BFGameplayTags::InputTag_Look_Stick, FVector2D::ZeroVector);
	for (const FGameplayTag& Button : HeldButtons.Array())
	{
		HoldButton(Scene, Button, false);
	}
}

void UBFFightBotSubsystem::HoldButton(const FScene& Scene, const FGameplayTag& InputTag, bool bHold)
{
	if (bHold == HeldButtons.Contains(InputTag))
	{
		return;
	}
	if (bHold)
	{
		HeldButtons.Add(InputTag);
		Scene.Player->InputTagPressed(InputTag);
	}
	else
	{
		HeldButtons.Remove(InputTag);
		Scene.Player->InputTagReleased(InputTag);
	}
}

void UBFFightBotSubsystem::HoldStick(const FScene& Scene, const FGameplayTag& InputTag, const FVector2D& Value)
{
	const UInputAction* Action = FindAction(Scene, InputTag);
	if (!Action)
	{
		return;
	}
	const bool bHeld = Scene.Input->HasContinuousInputInjectionForAction(Action);
	if (Value.IsNearlyZero())
	{
		if (bHeld)
		{
			Scene.Input->StopContinuousInputInjectionForAction(Action);
		}
	}
	else if (bHeld)
	{
		Scene.Input->UpdateValueOfContinuousInputInjectionForAction(Action, FInputActionValue(Value));
	}
	else
	{
		Scene.Input->StartContinuousInputInjectionForAction(Action, FInputActionValue(Value), {}, {});
	}
}

const UInputAction* UBFFightBotSubsystem::FindAction(const FScene& Scene, const FGameplayTag& InputTag) const
{
	return Scene.Player->InputConfig ? Scene.Player->InputConfig->FindNativeInputAction(InputTag) : nullptr;
}
