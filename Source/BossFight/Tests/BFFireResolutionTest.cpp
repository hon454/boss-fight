#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystemGlobals.h"
#include "Algo/AnyOf.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFFireResolutionRules.h"
#include "Boss/BFFireResolutionSubsystem.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayCueManager.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraEmitter.h"
#include "NiagaraRendererProperties.h"
#include "NiagaraSystem.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Tests/BFTestBossAttacks.h"
#include "Tests/BFTestLoopingCue.h"
#include "Tests/BFTestWorld.h"

// Q-174: the fire that covers the screen is drawn at half the resolution, and nothing else is.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFireResolutionAttackTest, "BossFight.Dragon.FireResolution.OnlyBreathsHalveIt",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFireResolutionCutTest, "BossFight.Dragon.FireResolution.ComesBackWhenABreathIsCut",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFireResolutionSootTest, "BossFight.Dragon.FireResolution.DoesNotWaitForTheSoot",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFireResolutionLastFlameTest, "BossFight.Dragon.FireResolution.WaitsForTheLastFlame",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFFireResolutionTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_{0}.DA_Dragon_Attack_{0}");
	const TCHAR* const Breaths[] = { TEXT("BackJumpBreath"), TEXT("LineBreath"), TEXT("FlameSweep") };
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float LongestAttack = 15.f;
	constexpr float Full = 100.f;
	constexpr float Half = 50.f;

	IConsoleVariable& GetVariable()
	{
		return *IConsoleManager::Get().FindConsoleVariable(TEXT("r.SeparateTranslucencyScreenPercentage"));
	}

	float GetPercentage()
	{
		return GetVariable().GetFloat();
	}

	void Tick(FBFTestWorld& World)
	{
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, TickSeconds);
	}

	ABFBossCharacter* StartAttack(FAutomationTestBase& Test, FBFTestWorld& World, const UBFBossAttackDefinition* Attack, ABFTrainingDummy*& OutTarget)
	{
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ABFBossCharacter* Dragon = DragonClass ? World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params) : nullptr;
		OutTarget = World.Spawn<ABFTrainingDummy>();
		if (!Test.TestNotNull(TEXT("The attack loads"), Attack) || !Test.TestNotNull(TEXT("The dragon spawns"), Dragon) || !Test.TestNotNull(TEXT("The target spawns"), OutTarget)
			|| !Test.TestTrue(TEXT("The dragon stands on a floor"), World.StandOnFloor(*Dragon)))
		{
			return nullptr;
		}
		Dragon->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		OutTarget->GetCharacterMovement()->GravityScale = 0.f;
		OutTarget->SetActorLocation(FVector(2500.0, 0.0, 0.0));
		return Test.TestTrue(Attack->GetName() + TEXT(" starts"), Dragon->GetCombat()->StartAttack(OutTarget, Attack)) ? Dragon : nullptr;
	}

	// How many cues of fires that cover the screen are on.
	class FFireCues
	{
	public:
		FFireCues()
		{
			Handle = UAbilitySystemGlobals::Get().GetGameplayCueManager()->OnGameplayCueRouted().AddLambda(
				[this](AActor*, FGameplayTag Tag, EGameplayCueEvent::Type Event, const FGameplayCueParameters&, EGameplayCueExecutionOptions)
				{
					if (Tag == BFGameplayTags::GameplayCue_Dragon_BackJumpBreath || Tag == BFGameplayTags::GameplayCue_Dragon_Breath || Tag == BFGameplayTags::GameplayCue_Dragon_FlameSweep)
					{
						Count += Event == EGameplayCueEvent::WhileActive ? 1 : Event == EGameplayCueEvent::Removed ? -1 : 0;
					}
				});
		}
		~FFireCues() { UAbilitySystemGlobals::Get().GetGameplayCueManager()->OnGameplayCueRouted().Remove(Handle); }
		FFireCues(const FFireCues&) = delete;
		FFireCues& operator=(const FFireCues&) = delete;

		int32 Count = 0;

	private:
		FDelegateHandle Handle;
	};
}

// The tests draw nothing, so a cue makes no flame here and its fire is gone with the cue.
bool FBFFireResolutionAttackTest::RunTest(const FString& Parameters)
{
	using namespace BFFireResolutionTestData;

	int32 BreathsSeen = 0;
	for (const UBFBossAttackDefinition* Attack : BFTestBossAttacks::LoadDragonAttacks(*this))
	{
		FBFTestWorld World;
		const FFireCues Cues;
		ABFTrainingDummy* Target = nullptr;
		const ABFBossCharacter* Dragon = StartAttack(*this, World, Attack, Target);
		if (!Dragon)
		{
			return false;
		}
		int32 HalfFrames = 0;
		int32 WrongFrames = 0;
		for (float Elapsed = 0.f; Elapsed < LongestAttack && Dragon->GetCombat()->IsAttacking(); Elapsed += TickSeconds)
		{
			Tick(World);
			const float Wanted = Cues.Count > 0 ? Half : Full;
			WrongFrames += GetPercentage() == Wanted ? 0 : 1;
			HalfFrames += GetPercentage() == Half ? 1 : 0;
		}
		const bool bBreath = Algo::AnyOf(Breaths, [Attack](const TCHAR* Name) { return Attack->GetName().EndsWith(FString(TEXT("Attack_")) + Name); });
		BreathsSeen += bBreath ? 1 : 0;
		TestFalse(Attack->GetName() + TEXT(" ends"), Dragon->GetCombat()->IsAttacking());
		TestEqual(Attack->GetName() + TEXT(": frames with the wrong resolution"), WrongFrames, 0);
		TestEqual(FString::Printf(TEXT("%s halves the resolution (%d frames)"), *Attack->GetName(), HalfFrames), HalfFrames > 0, bBreath);
		TestEqual(Attack->GetName() + TEXT(": the resolution at its end"), GetPercentage(), Full);
	}
	TestEqual(TEXT("The breaths among the attacks"), BreathsSeen, static_cast<int32>(UE_ARRAY_COUNT(Breaths)));
	return true;
}

bool FBFFireResolutionCutTest::RunTest(const FString& Parameters)
{
	using namespace BFFireResolutionTestData;

	const auto Kill = [](ABFCharacterBase& Character)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>();
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
		Modifier.ModifierOp = EGameplayModOp::Override;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(0.f));
		UAbilitySystemComponent* ASC = Character.GetAbilitySystemComponent();
		ASC->ApplyGameplayEffectToSelf(Effect, 1.f, ASC->MakeEffectContext());
	};
	struct FCase
	{
		const TCHAR* Name;
		TFunction<void(FBFTestWorld&, ABFBossCharacter&, ABFTrainingDummy&)> Cut;
	};
	const FCase Cases[] = {
		{ TEXT("cancelled"), [](FBFTestWorld&, ABFBossCharacter& Dragon, ABFTrainingDummy&) { Dragon.GetAbilitySystemComponent()->CancelAllAbilities(); } },
		{ TEXT("cut by the dragon's death"), [Kill](FBFTestWorld&, ABFBossCharacter& Dragon, ABFTrainingDummy&) { Kill(Dragon); } },
		{ TEXT("over after the target's death"), [Kill](FBFTestWorld&, ABFBossCharacter&, ABFTrainingDummy& Target) { Kill(Target); } },
		{ TEXT("reset for a retry"), [](FBFTestWorld& World, ABFBossCharacter&, ABFTrainingDummy&) { World.Get()->GetSubsystem<UBFFightFlowSubsystem>()->StartRetry(); } },
		{ TEXT("gone with the dragon"), [](FBFTestWorld&, ABFBossCharacter& Dragon, ABFTrainingDummy&) { Dragon.Destroy(); } }
	};
	for (const TCHAR* Breath : Breaths)
	{
		const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, *FString::Format(AttackPath, { Breath }));
		const auto PlayUntilFire = [this, Attack](FBFTestWorld& World, ABFTrainingDummy*& Target)
		{
			ABFBossCharacter* Dragon = StartAttack(*this, World, Attack, Target);
			for (float Elapsed = 0.f; Dragon && Elapsed < LongestAttack && GetPercentage() != Half; Elapsed += TickSeconds)
			{
				Tick(World);
			}
			return Dragon;
		};
		for (const FCase& Case : Cases)
		{
			FBFTestWorld World;
			ABFTrainingDummy* Target = nullptr;
			ABFBossCharacter* Dragon = PlayUntilFire(World, Target);
			if (!Dragon || !TestEqual(FString(Breath) + TEXT(": the resolution in the fire"), GetPercentage(), Half))
			{
				return false;
			}
			Case.Cut(World, *Dragon, *Target);
			for (float Elapsed = 0.f; Elapsed < LongestAttack && GetPercentage() != Full; Elapsed += TickSeconds)
			{
				Tick(World);
			}
			TestEqual(FString::Printf(TEXT("%s, %s: the resolution"), Breath, Case.Name), GetPercentage(), Full);
		}

		{
			FBFTestWorld World;
			ABFTrainingDummy* Target = nullptr;
			if (!PlayUntilFire(World, Target))
			{
				return false;
			}
			TestEqual(FString(Breath) + TEXT(": the resolution as the world ends in the fire"), GetPercentage(), Half);
		}
		TestEqual(FString(Breath) + TEXT(": the resolution after the world"), GetPercentage(), Full);
	}
	return true;
}

// The soot stays on the floor for 5 to 7 s, into the next attack. The tests simulate no particles, so this one asks which emitters count and
// gives the rule their states.
bool FBFFireResolutionSootTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Flame : { TEXT("BackJump"), TEXT("Line"), TEXT("Sweep") })
	{
		UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, *FString::Format(TEXT("/Game/_BossFight/Dragon/FX/NS_Dragon_{0}Flame.NS_Dragon_{0}Flame"), { Flame }));
		if (!TestNotNull(FString(Flame) + TEXT(": the flame loads"), System))
		{
			return false;
		}
		TSet<FName> Counted;
		TSet<FName> NotCounted;
		for (const FNiagaraEmitterHandle& Emitter : System->GetEmitterHandles())
		{
			if (!Emitter.GetIsEnabled())
			{
				continue;
			}
			for (const UNiagaraRendererProperties* Renderer : Emitter.GetEmitterData()->GetRenderers())
			{
				if (Renderer->GetIsEnabled())
				{
					(BFFireResolutionRules::IsDrawnAtThisResolution(*Renderer) ? Counted : NotCounted).Add(Emitter.GetName());
				}
			}
		}
		TestTrue(FString(Flame) + TEXT(": the fire and the smoke count"), Counted.Includes(TSet<FName>{ TEXT("Main_Flame"), TEXT("Main_Flame_Volume"), TEXT("Ground_fire"), TEXT("Smoke") }));
		TestFalse(FString(Flame) + TEXT(": the soot counts"), Counted.Contains(TEXT("Ground_Burn")));
		TestTrue(FString(Flame) + TEXT(": the soot is there"), NotCounted.Contains(TEXT("Ground_Burn")));
	}

	const FBFFireEmitterState Soot{ false, false };
	const FBFFireEmitterState SootGone{ false, true };
	const FBFFireEmitterState Smoke{ true, false };
	const FBFFireEmitterState SmokeGone{ true, true };
	TestFalse(TEXT("A fire is left while only the soot is"), BFFireResolutionRules::IsFireLeft({ SmokeGone, Soot }));
	TestTrue(TEXT("A fire is left while the smoke is"), BFFireResolutionRules::IsFireLeft({ SmokeGone, Smoke, SootGone }));
	TestFalse(TEXT("A fire is left after everything"), BFFireResolutionRules::IsFireLeft({ SmokeGone, SootGone }));
	return true;
}

bool FBFFireResolutionLastFlameTest::RunTest(const FString& Parameters)
{
	using namespace BFFireResolutionTestData;

	const EConsoleVariableFlags SetByBefore = static_cast<EConsoleVariableFlags>(GetVariable().GetFlags() & ECVF_SetByMask);
	FBFTestWorld World;
	AActor* Target = World.Spawn<AActor>();
	const auto SpawnFire = [&World, Target](const FGameplayTag& Tag, TConstArrayView<UBFTestFXComponent*> Flames)
	{
		ABFTestLoopingCue* Fire = World.Spawn<ABFTestLoopingCue>();
		Fire->GameplayCueTag = Tag;
		for (UBFTestFXComponent* Flame : Flames)
		{
			Flame->SetBurning(true);
			Fire->GetParticles().Add(Flame);
		}
		return Fire;
	};
	UBFTestFXComponent* First = NewObject<UBFTestFXComponent>(Target);
	UBFTestFXComponent* Second = NewObject<UBFTestFXComponent>(Target);
	UBFTestFXComponent* Third = NewObject<UBFTestFXComponent>(Target);

	TestEqual(TEXT("The resolution before the fire"), GetPercentage(), Full);
	ABFTestLoopingCue* Fan = SpawnFire(BFGameplayTags::GameplayCue_Dragon_BackJumpBreath, { First, Second });
	Fan->Begin(*Target);
	TestEqual(TEXT("The resolution in the call that starts the fire, before a frame draws it"), GetPercentage(), Half);
	Fan->End(*Target);
	Tick(World);
	TestEqual(TEXT("The resolution while the flames of a cue that is off burn"), GetPercentage(), Half);
	First->SetBurning(false);
	Tick(World);
	TestEqual(TEXT("The resolution while one of them burns"), GetPercentage(), Half);

	ABFTestLoopingCue* Line = SpawnFire(BFGameplayTags::GameplayCue_Dragon_Breath, { Third });
	Line->Begin(*Target);
	Second->SetBurning(false);
	Tick(World);
	TestEqual(TEXT("The resolution after the first fire while the next one burns"), GetPercentage(), Half);
	Line->End(*Target);
	Third->SetBurning(false);
	Tick(World);
	TestEqual(TEXT("The resolution after both"), GetPercentage(), Full);
	TestEqual(TEXT("The setting is the one from before, not one of the code"), static_cast<int32>(GetVariable().GetFlags() & ECVF_SetByMask), static_cast<int32>(SetByBefore));

	// The engine keeps the actor of a cue and uses it again.
	Second->SetBurning(true);
	Fan->GetParticles().Add(Second);
	Fan->Begin(*Target);
	Tick(World);
	TestEqual(TEXT("The resolution in a fire of a cue that was off"), GetPercentage(), Half);
	Fan->End(*Target);
	Second->DestroyComponent();
	Tick(World);
	TestEqual(TEXT("The resolution after flames that went with their owner"), GetPercentage(), Full);

	First->SetBurning(true);
	ABFTestLoopingCue* Rush = SpawnFire(BFGameplayTags::GameplayCue_Dragon_RushCombo, { First });
	Rush->Begin(*Target);
	Tick(World);
	TestEqual(TEXT("The resolution in the short flame of a rush"), GetPercentage(), Full);
	Rush->End(*Target);
	return true;
}

#endif
