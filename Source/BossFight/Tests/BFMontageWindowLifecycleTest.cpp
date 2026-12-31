#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFDodgeAbility.h"
#include "AbilitySystem/BFFlaskAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFGuardBreakAbility.h"
#include "AbilitySystem/BFGuardHitAbility.h"
#include "AbilitySystem/BFHitReactionAbility.h"
#include "AbilitySystem/BFMeleeAttackAbility.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageApplication.h"
#include "Combat/BFLockOnComponent.h"
#include "Combat/BFWeaponDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "Tests/BFTestAttackRules.h"
#include "Tests/BFTestHitSweepActor.h"
#include "Tests/BFTestLockOnTarget.h"
#include "Tests/BFTestMontageWindows.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

namespace BFMontageWindowLifecycleTestData
{
	const TCHAR* PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* DamageEffectClassPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");

	constexpr float TickSeconds = 1.f / 60.f;
	constexpr int32 MaxFrames = 600;
	constexpr float DeadSeconds = 1.f;
	constexpr int32 IdleFramesToFinish = 5;
	constexpr float LethalAttackPower = 100000.f;
	const FVector FromFront(1.f, 0.f, 0.f);

	const TArray<FGameplayTag>& GetWindowTags()
	{
		static const TArray<FGameplayTag> Tags = {
			BFGameplayTags::State_CancelWindow_Attack,
			BFGameplayTags::State_CancelWindow_Dodge,
			BFGameplayTags::State_CancelWindow_Move,
			BFGameplayTags::State_CancelWindow_Guard,
			BFGameplayTags::State_CancelWindow_Flask,
			BFGameplayTags::State_InputWindow_Dodge,
			BFGameplayTags::State_InputWindow_Flask,
			BFGameplayTags::State_HitWindow,
			BFGameplayTags::State_TurnWindow,
			BFGameplayTags::State_IFrames,
			BFGameplayTags::State_WeaponHidden,
			BFGameplayTags::State_FlaskVisible,
		};
		return Tags;
	}

	struct FActionTickFunction : public FTickFunction
	{
		TFunction<void()> Action;

		virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) override
		{
			if (Action)
			{
				TFunction<void()> Pending = MoveTemp(Action);
				Action = nullptr;
				Pending();
			}
		}

		virtual FString DiagnosticMessage() override { return TEXT("BFMontageWindowLifecycleTest action"); }
	};

	struct FFixture
	{
		FBFScopedStaminaCostWaive CheatOff{0};
		FBFTestWorld World;
		FAutomationTestBase* Test = nullptr;
		FString Path;
		ABFPlayerCharacter* Player = nullptr;
		UBFAbilitySystemComponent* ASC = nullptr;
		ABFTestHitSweepActor* Attacker = nullptr;
		ABFTestHitSweepActor* LethalAttacker = nullptr;
		FActionTickFunction PrePhysicsTick;
		FActionTickFunction PostPhysicsTick;
		TMap<const UAnimMontage*, const UClass*> MontageOwners;
		TMap<FGameplayTag, int32> LastCounts;
		TSet<int32> SeenInstances;
		int32 Frame = 0;
		int32 EndedAbilities = 0;
		int32 EndedWithOwnWindows = 0;
		int32 InconsistentFrames = 0;
		int32 IdleFramesWithWindows = 0;
		int32 DanglingWindowFrames = 0;
		TArray<FString> Events;
		float StepSeconds = TickSeconds;

		~FFixture()
		{
			for (FActionTickFunction* TickFunction : { &PrePhysicsTick, &PostPhysicsTick })
			{
				if (TickFunction->IsTickFunctionRegistered())
				{
					TickFunction->UnRegisterTickFunction();
				}
			}
		}

		bool Spawn(FAutomationTestBase& InTest, const FString& InPath)
		{
			Test = &InTest;
			Path = InPath;
			UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
			UClass* DamageEffectClass = LoadClass<UGameplayEffect>(nullptr, DamageEffectClassPath);
			if (!InTest.TestNotNull(TEXT("Player blueprint loads"), PlayerClass) || !InTest.TestNotNull(TEXT("GE_Damage loads"), DamageEffectClass))
			{
				return false;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Player = World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params);
			if (!InTest.TestNotNull(TEXT("Player blueprint spawns"), Player))
			{
				return false;
			}
			Player->GetCharacterMovement()->GravityScale = 0.f;
			Player->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			ASC = Player->GetBFAbilitySystemComponent();

			Attacker = SpawnAttacker(DamageEffectClass, BFTestAttackRules::AttackPower);
			LethalAttacker = SpawnAttacker(DamageEffectClass, LethalAttackPower);
			if (!InTest.TestNotNull(TEXT("Test hit sweep actor spawns"), Attacker) || !InTest.TestNotNull(TEXT("Lethal test hit sweep actor spawns"), LethalAttacker))
			{
				return false;
			}

			for (FActionTickFunction* TickFunction : { &PrePhysicsTick, &PostPhysicsTick })
			{
				TickFunction->bCanEverTick = true;
				TickFunction->RegisterTickFunction(World.Get()->PersistentLevel);
			}
			PrePhysicsTick.TickGroup = TG_PrePhysics;
			PostPhysicsTick.TickGroup = TG_PostPhysics;
			Player->GetCharacterMovement()->PrimaryComponentTick.AddPrerequisite(Player, PrePhysicsTick);
			Player->GetMesh()->PrimaryComponentTick.AddPrerequisite(Player, PrePhysicsTick);

			ReadMontageOwners();
			ASC->AbilityActivatedCallbacks.AddLambda([this](UGameplayAbility* Ability)
			{
				Log(FString::Printf(TEXT("start ability=%s"), *GetNameSafe(Ability ? Ability->GetClass() : nullptr)));
			});
			ASC->AbilityEndedCallbacks.AddLambda([this](UGameplayAbility* Ability)
			{
				OnAbilityEnded(Ability);
			});
			Tick();
			Frame = 0;
			Events.Reset();
			return InTest.TestTrue(TEXT("The player has montage abilities"), !MontageOwners.IsEmpty());
		}

		ABFTestHitSweepActor* SpawnAttacker(UClass* DamageEffectClass, float AttackPower) const
		{
			ABFTestHitSweepActor* Actor = World.Get()->SpawnActorDeferred<ABFTestHitSweepActor>(ABFTestHitSweepActor::StaticClass(), FTransform::Identity, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Actor)
			{
				return nullptr;
			}
			Actor->AttackDefinition = NewObject<UBFAttackDefinition>(Actor);
			Actor->DamageEffect = DamageEffectClass;
			Actor->AttackPower = AttackPower;
			Actor->Radius = BFTestAttackRules::SweepRadius;
			Actor->FinishSpawning(FTransform(FVector(0.f, 0.f, -10000.f)));
			return Actor;
		}

		void AddOwner(const UAnimMontage* Montage, const UClass* AbilityClass)
		{
			if (Montage)
			{
				MontageOwners.Add(Montage, AbilityClass);
			}
		}

		void ReadMontageOwners()
		{
			for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
			{
				const UGameplayAbility* Ability = Spec.Ability;
				const UClass* AbilityClass = Ability ? Ability->GetClass() : nullptr;
				if (const UBFHitReactionAbility* HitReaction = Cast<UBFHitReactionAbility>(Ability))
				{
					for (const TPair<EBFHitDirection, TObjectPtr<UAnimMontage>>& Pair : HitReaction->HitReactionMontages)
					{
						AddOwner(Pair.Value, AbilityClass);
					}
					AddOwner(HitReaction->SmallBlowMontage, AbilityClass);
					for (const TPair<EBFHitDirection, TObjectPtr<UAnimMontage>>& Pair : HitReaction->LargeBlowMontages)
					{
						AddOwner(Pair.Value, AbilityClass);
					}
					AddOwner(HitReaction->FaceplantMontage, AbilityClass);
				}
				else if (const UBFDodgeAbility* Dodge = Cast<UBFDodgeAbility>(Ability))
				{
					AddOwner(Dodge->DodgeMontage, AbilityClass);
					for (const TPair<EBFDodgeRollDirection, TObjectPtr<UAnimMontage>>& Pair : Dodge->LockOnDodgeRollMontages)
					{
						AddOwner(Pair.Value, AbilityClass);
					}
				}
				else if (const UBFGuardBreakAbility* GuardBreak = Cast<UBFGuardBreakAbility>(Ability))
				{
					AddOwner(GuardBreak->GuardBreakMontage, AbilityClass);
				}
				else if (const UBFGuardHitAbility* GuardHit = Cast<UBFGuardHitAbility>(Ability))
				{
					for (const TPair<EBFGuardHitSize, TObjectPtr<UAnimMontage>>& Pair : GuardHit->GuardHitMontages)
					{
						AddOwner(Pair.Value, AbilityClass);
					}
				}
				else if (const UBFFlaskAbility* Flask = Cast<UBFFlaskAbility>(Ability))
				{
					AddOwner(Flask->FlaskMontage, AbilityClass);
				}
				else if (Cast<UBFMeleeAttackAbility>(Ability))
				{
					const UBFWeaponDefinition* Weapon = Cast<UBFWeaponDefinition>(Spec.SourceObject.Get());
					TArray<const UBFAttackDefinition*> Pending;
					TSet<const UBFAttackDefinition*> Visited;
					if (Weapon)
					{
						for (const TPair<FGameplayTag, TObjectPtr<const UBFAttackDefinition>>& Pair : Weapon->FirstAttacks)
						{
							Pending.Add(Pair.Value);
						}
					}
					while (!Pending.IsEmpty())
					{
						const UBFAttackDefinition* Attack = Pending.Pop();
						if (!Attack || Visited.Contains(Attack))
						{
							continue;
						}
						Visited.Add(Attack);
						AddOwner(Attack->Montage, AbilityClass);
						Pending.Add(Attack->NextLightAttack);
						Pending.Add(Attack->NextHeavyAttack);
					}
				}
			}
		}

		UAnimInstance* GetAnimInstance() const { return Player->GetMesh()->GetAnimInstance(); }

		void Log(const FString& Event)
		{
			Events.Add(FString::Printf(TEXT("frame=%d %s"), Frame, *Event));
		}

		int32 CountOwnWindows(const UClass* AbilityClass, int32* OutDangling = nullptr) const
		{
			int32 Own = 0;
			int32 Dangling = 0;
			UAnimInstance* AnimInstance = GetAnimInstance();
			for (const TPair<int32, FGameplayTag>& Window : ASC->GetOpenMontageWindowsForTest())
			{
				const FAnimMontageInstance* Instance = AnimInstance ? AnimInstance->GetMontageInstanceForID(Window.Key) : nullptr;
				if (!Instance)
				{
					++Dangling;
					continue;
				}
				const UClass* const* Owner = MontageOwners.Find(Instance->Montage);
				Own += Owner && *Owner == AbilityClass ? 1 : 0;
			}
			if (OutDangling)
			{
				*OutDangling = Dangling;
			}
			return Own;
		}

		void OnAbilityEnded(const UGameplayAbility* Ability)
		{
			const UClass* AbilityClass = Ability ? Ability->GetClass() : nullptr;
			int32 Dangling = 0;
			const int32 Own = CountOwnWindows(AbilityClass, &Dangling);
			++EndedAbilities;
			Log(FString::Printf(TEXT("end ability=%s own_windows=%d dangling=%d"), *GetNameSafe(AbilityClass), Own, Dangling));
			if (Own > 0 || Dangling > 0)
			{
				++EndedWithOwnWindows;
				Test->AddError(FString::Printf(TEXT("%s: %s ended at frame %d with %d windows of its montage instances and %d windows of missing instances"), *Path,
					*GetNameSafe(AbilityClass), Frame, Own, Dangling));
			}
		}

		bool IsAnyAbilityActive() const
		{
			for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
			{
				if (Spec.IsActive())
				{
					return true;
				}
			}
			return false;
		}

		bool Has(const FGameplayTag& Tag) const { return ASC->HasMatchingGameplayTag(Tag); }

		void Tick()
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, StepSeconds);
			Sample();
			++Frame;
		}

		void Sample()
		{
			UAnimInstance* AnimInstance = GetAnimInstance();
			if (AnimInstance)
			{
				for (const FAnimMontageInstance* Instance : AnimInstance->MontageInstances)
				{
					if (Instance && !SeenInstances.Contains(Instance->GetInstanceID()))
					{
						SeenInstances.Add(Instance->GetInstanceID());
						Log(FString::Printf(TEXT("play montage=%s position=%.4f"), *GetNameSafe(Instance->Montage), Instance->GetPosition()));
					}
				}
			}

			const UAnimMontage* Active = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
			const float Position = AnimInstance && Active ? AnimInstance->Montage_GetPosition(Active) : -1.f;
			bool bConsistent = true;
			int32 WindowTagTotal = 0;
			const TArray<TPair<int32, FGameplayTag>>& Windows = ASC->GetOpenMontageWindowsForTest();
			for (const FGameplayTag& Tag : GetWindowTags())
			{
				const int32 Count = ASC->GetTagCount(Tag);
				WindowTagTotal += Count;
				int32 Recorded = 0;
				for (const TPair<int32, FGameplayTag>& Window : Windows)
				{
					Recorded += Window.Value == Tag ? 1 : 0;
				}
				bConsistent &= Recorded == Count;
				const int32 Last = LastCounts.FindRef(Tag);
				if (Count != Last)
				{
					Log(FString::Printf(TEXT("window tag=%s %d->%d montage=%s position=%.4f"), *Tag.ToString(), Last, Count, *GetNameSafe(Active), Position));
					LastCounts.Add(Tag, Count);
				}
			}
			if (!bConsistent)
			{
				++InconsistentFrames;
			}
			int32 Dangling = 0;
			CountOwnWindows(nullptr, &Dangling);
			if (Dangling > 0)
			{
				++DanglingWindowFrames;
			}
			if (!IsAnyAbilityActive() && (WindowTagTotal > 0 || !Windows.IsEmpty()))
			{
				++IdleFramesWithWindows;
			}
		}

		void RunToEnd()
		{
			for (int32 IdleFrames = 0; IdleFrames < IdleFramesToFinish && Frame < MaxFrames;)
			{
				Tick();
				IdleFrames = IsAnyAbilityActive() ? 0 : IdleFrames + 1;
			}
		}

		void Finish(int32 MinEndedAbilities)
		{
			for (const FString& Event : Events)
			{
				UE_LOG(LogTemp, Display, TEXT("BFWINDOWPROBE path=%s %s"), *Path, *Event);
			}
			Test->TestTrue(FString::Printf(TEXT("%s: the abilities end (%d ended)"), *Path, EndedAbilities), EndedAbilities >= MinEndedAbilities);
			Test->TestFalse(FString::Printf(TEXT("%s: every ability is over at the end"), *Path), IsAnyAbilityActive());
			Test->TestEqual(FString::Printf(TEXT("%s: no ability ends with windows of its montage instances"), *Path), EndedWithOwnWindows, 0);
			Test->TestEqual(FString::Printf(TEXT("%s: the window record and the window tag counts agree on every frame"), *Path), InconsistentFrames, 0);
			Test->TestEqual(FString::Printf(TEXT("%s: no window belongs to a montage instance that is gone"), *Path), DanglingWindowFrames, 0);
			Test->TestEqual(FString::Printf(TEXT("%s: no window is open while no ability is active"), *Path), IdleFramesWithWindows, 0);
			Test->TestEqual(FString::Printf(TEXT("%s: the window record is empty at the end"), *Path), ASC->GetOpenMontageWindowsForTest().Num(), 0);
		}

		void Press(const FGameplayTag& InputTag) const
		{
			ASC->AbilityInputTagPressed(InputTag);
			ASC->AbilityInputTagReleased(InputTag);
		}

		void FireFrom(ABFTestHitSweepActor& Shooter, const FVector& Direction) const
		{
			const FVector AttackerLocation = Player->GetActorLocation() + Direction * BFTestAttackRules::AttackerDistance;
			Shooter.SetActorLocation(AttackerLocation);
			Shooter.SweepStart = ABFTestHitSweepActor::GetChestPoint(*Player) - AttackerLocation;
			Shooter.SweepEnd = Shooter.SweepStart;
			Shooter.FireSweep();
			Shooter.SetActorLocation(FVector(0.f, 0.f, -10000.f));
		}

		const FGameplayAbilitySpec* FindSpec(const UClass* AbilityClass) const
		{
			for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
			{
				if (Spec.Ability && Spec.Ability->GetClass() == AbilityClass)
				{
					return &Spec;
				}
			}
			return nullptr;
		}

		const UClass* FindAbilityClass(const TCHAR* ClassName) const
		{
			for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
			{
				if (Spec.Ability && Spec.Ability->GetClass()->GetName() == ClassName)
				{
					return Spec.Ability->GetClass();
				}
			}
			return nullptr;
		}

		void ExpectIFramesClosed(const UClass* AbilityClass, const TCHAR* When) const
		{
			const FGameplayAbilitySpec* Spec = FindSpec(AbilityClass);
			Test->TestFalse(FString::Printf(TEXT("%s: the ability is over %s"), *Path, When), Spec && Spec->IsActive());
			Test->TestEqual(FString::Printf(TEXT("%s: State.IFrames is closed %s"), *Path, When), ASC->GetTagCount(BFGameplayTags::State_IFrames), 0);
			Test->TestEqual(FString::Printf(TEXT("%s: no window of its montage instance is left %s"), *Path, When), CountOwnWindows(AbilityClass), 0);
		}

		void SendEvent(const FGameplayTag& EventTag, const UObject* OptionalObject = nullptr)
		{
			FGameplayEventData Payload;
			Payload.EventTag = EventTag;
			Payload.Instigator = Attacker;
			Payload.Target = Player;
			Payload.OptionalObject = OptionalObject;
			ASC->HandleGameplayEvent(EventTag, &Payload);
		}
	};

	void HitInFrame(FFixture& Fixture, const FVector& From)
	{
		Fixture.PostPhysicsTick.Action = [&Fixture, From]() { Fixture.FireFrom(*Fixture.Attacker, From); };
		Fixture.Tick();
	}

	void PressInFrame(FFixture& Fixture, const FGameplayTag& InputTag)
	{
		Fixture.PrePhysicsTick.Action = [&Fixture, InputTag]() { Fixture.Press(InputTag); };
		Fixture.Tick();
	}

	const TCHAR* HitReactionAbilityClassPath = TEXT("/Game/_BossFight/Player/Abilities/GA_Player_HitReaction.GA_Player_HitReaction_C");
	const TCHAR* HitReactionClassName = TEXT("GA_Player_HitReaction_C");
	const TCHAR* FlaskClassName = TEXT("GA_Player_Flask_C");
	constexpr float GradeWindowTolerance = 0.002f;
	constexpr float GradeFrameTolerance = TickSeconds + 0.002f;

	struct FGradeCase
	{
		EBFHitGrade Grade;
		EBFHitDirection Direction;
		FVector From;
		const TCHAR* Montage;
	};

	const TArray<FGradeCase>& GetGradeCases()
	{
		static const TArray<FGradeCase> Cases = {
			{ EBFHitGrade::SmallBlow, EBFHitDirection::Front, FVector(1.f, 0.f, 0.f), TEXT("AM_Player_SmallBlow") },
			{ EBFHitGrade::LargeBlow, EBFHitDirection::Front, FVector(1.f, 0.f, 0.f), TEXT("AM_Player_LargeBlow_F") },
			{ EBFHitGrade::LargeBlow, EBFHitDirection::Back, FVector(-1.f, 0.f, 0.f), TEXT("AM_Player_LargeBlow_B") },
			{ EBFHitGrade::LargeBlow, EBFHitDirection::Left, FVector(0.f, -1.f, 0.f), TEXT("AM_Player_LargeBlow_L") },
			{ EBFHitGrade::LargeBlow, EBFHitDirection::Right, FVector(0.f, 1.f, 0.f), TEXT("AM_Player_LargeBlow_R") },
			{ EBFHitGrade::Faceplant, EBFHitDirection::Front, FVector(1.f, 0.f, 0.f), TEXT("AM_Player_Faceplant") },
		};
		return Cases;
	}

	// One case per montage shape: SmallBlow, one LargeBlow direction, Faceplant.
	TArray<FGradeCase> GetGradeShapeCases()
	{
		const TArray<FGradeCase>& Cases = GetGradeCases();
		return { Cases[0], Cases[1], Cases[5] };
	}

	FString GradeCaseName(const FGradeCase& Case)
	{
		return FString::Printf(TEXT("%s_%s"), *StaticEnum<EBFHitGrade>()->GetNameStringByValue(static_cast<int64>(Case.Grade)),
			*StaticEnum<EBFHitDirection>()->GetNameStringByValue(static_cast<int64>(Case.Direction)));
	}

	bool SpawnGraded(FFixture& Fixture, FAutomationTestBase& Test, const FString& Path, EBFHitGrade Grade)
	{
		if (!Fixture.Spawn(Test, Path))
		{
			return false;
		}
		Fixture.Attacker->AttackDefinition->HitGrade = Grade;
		return true;
	}

	float MontagePosition(const FFixture& Fixture, const UAnimMontage* Montage)
	{
		const UAnimInstance* AnimInstance = Fixture.GetAnimInstance();
		return AnimInstance && Montage ? AnimInstance->Montage_GetPosition(Montage) : -1.f;
	}

	const UAnimMontage* ActiveMontage(const FFixture& Fixture)
	{
		const UAnimInstance* AnimInstance = Fixture.GetAnimInstance();
		return AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
	}

	bool TickUntil(FFixture& Fixture, TFunction<bool(const FFixture&)> Condition, int32 MaxTicks = MaxFrames)
	{
		for (int32 Count = 0; Count < MaxTicks; ++Count)
		{
			if (Condition(Fixture))
			{
				return true;
			}
			Fixture.Tick();
		}
		return Condition(Fixture);
	}

	float DodgeOpenSeconds(const UAnimMontage& Montage)
	{
		return BFTestMontageWindows::FindWindow(Montage, BFGameplayTags::State_CancelWindow_Dodge).Start;
	}

	float GetupSeconds(const UAnimMontage& Montage)
	{
		return BFTestMontageWindows::FindWindow(Montage, BFGameplayTags::State_InputWindow_Dodge).Start;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeDataTest, "BossFight.HitGrades.Data", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFHitGradeDataTest::RunTest(const FString& Parameters)
{
	using namespace BFMontageWindowLifecycleTestData;
	using BFTestMontageWindows::FBFTestMontageWindow;
	const UClass* HitReactionClass = LoadClass<UBFHitReactionAbility>(nullptr, HitReactionAbilityClassPath);
	if (!TestNotNull(TEXT("GA_Player_HitReaction loads"), HitReactionClass))
	{
		return false;
	}
	const UBFHitReactionAbility* HitReaction = GetDefault<UBFHitReactionAbility>(HitReactionClass);
	TestEqual(TEXT("The stagger keeps its four direction montages"), HitReaction->HitReactionMontages.Num(), 4);
	TestEqual(TEXT("LargeBlow has four direction montages"), HitReaction->LargeBlowMontages.Num(), 4);
	for (const FGradeCase& Case : GetGradeCases())
	{
		const FString Name = GradeCaseName(Case);
		const UAnimMontage* Montage = HitReaction->FindMontage(Case.Grade, Case.Direction);
		if (!TestTrue(FString::Printf(TEXT("%s plays %s"), *Name, Case.Montage), Montage && Montage->GetName() == Case.Montage))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s blends in over 0 s"), *Name), Montage->BlendIn.GetBlendTime(), 0.f);
		TestEqual(FString::Printf(TEXT("%s has one slot track"), *Name), Montage->SlotAnimTracks.Num(), 1);
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = BFTestMontageWindows::ReadGrantTagWindows(*Montage);
		const auto FindOne = [this, &Windows, &Name](const FGameplayTag& Tag)
		{
			const TArray<FBFTestMontageWindow> Found = Windows.FindRef(Tag);
			return TestEqual(FString::Printf(TEXT("%s has one %s window"), *Name, *Tag.ToString()), Found.Num(), 1) ? Found[0] : FBFTestMontageWindow();
		};
		const FBFTestMontageWindow IFrames = FindOne(BFGameplayTags::State_IFrames);
		const FBFTestMontageWindow DodgeInput = FindOne(BFGameplayTags::State_InputWindow_Dodge);
		const FBFTestMontageWindow DodgeCancel = FindOne(BFGameplayTags::State_CancelWindow_Dodge);
		TestEqual(FString::Printf(TEXT("%s: the I-Frames start with the montage"), *Name), IFrames.Start, 0.f, GradeWindowTolerance);
		TestTrue(FString::Printf(TEXT("%s: the dodge input opens during the I-Frames"), *Name), DodgeInput.Start > IFrames.Start && DodgeInput.Start < IFrames.End);
		TestEqual(FString::Printf(TEXT("%s: the I-Frames end when the dodge opens"), *Name), IFrames.End, DodgeCancel.Start, GradeWindowTolerance);
		TestEqual(FString::Printf(TEXT("%s: the dodge input ends when the dodge opens"), *Name), DodgeInput.End, DodgeCancel.Start, GradeWindowTolerance);
		TestEqual(FString::Printf(TEXT("%s: the dodge stays open to the end"), *Name), DodgeCancel.End, Montage->GetPlayLength(), GradeWindowTolerance);
		for (const FGameplayTag& Tag : { FGameplayTag(BFGameplayTags::State_CancelWindow_Attack), FGameplayTag(BFGameplayTags::State_CancelWindow_Move),
			FGameplayTag(BFGameplayTags::State_CancelWindow_Guard), FGameplayTag(BFGameplayTags::State_CancelWindow_Flask) })
		{
			TestFalse(FString::Printf(TEXT("%s has no %s window"), *Name, *Tag.ToString()), Windows.Contains(Tag));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeMontageTest, "BossFight.HitGrades.GradeMontage", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFHitGradeMontageTest::RunTest(const FString& Parameters)
{
	using namespace BFMontageWindowLifecycleTestData;
	for (const FGradeCase& Case : GetGradeCases())
	{
		const FString Path = FString::Printf(TEXT("grade_montage_%s"), *GradeCaseName(Case));
		FFixture Fixture;
		if (!SpawnGraded(Fixture, *this, Path, Case.Grade))
		{
			return false;
		}
		HitInFrame(Fixture, Case.From);
		const UAnimMontage* Montage = ActiveMontage(Fixture);
		TestTrue(FString::Printf(TEXT("%s: %s plays"), *Path, Case.Montage), Montage && Montage->GetName() == Case.Montage);
		TestTrue(FString::Printf(TEXT("%s: State.HitReact is on"), *Path), Fixture.Has(BFGameplayTags::State_HitReact));
		TestEqual(FString::Printf(TEXT("%s: the player does not turn"), *Path), static_cast<float>(Fixture.Player->GetActorRotation().Yaw), 0.f, 0.01f);
	}

	// SmallBlow turns the player to face the attacker before the one backward fall.
	for (const TPair<FVector, float>& Turn : { TPair<FVector, float>(FVector(-1.f, 0.f, 0.f), 180.f), TPair<FVector, float>(FVector(0.f, 1.f, 0.f), 90.f),
		TPair<FVector, float>(FVector(0.f, -1.f, 0.f), -90.f) })
	{
		const FString Path = FString::Printf(TEXT("grade_smallblow_turn_%.0f"), Turn.Value);
		FFixture Fixture;
		if (!SpawnGraded(Fixture, *this, Path, EBFHitGrade::SmallBlow))
		{
			return false;
		}
		HitInFrame(Fixture, Turn.Key);
		const UAnimMontage* Montage = ActiveMontage(Fixture);
		TestTrue(FString::Printf(TEXT("%s: AM_Player_SmallBlow plays"), *Path), Montage && Montage->GetName() == TEXT("AM_Player_SmallBlow"));
		TestEqual(FString::Printf(TEXT("%s: the player turns to the attacker"), *Path),
			static_cast<float>(FMath::Abs(FRotator::NormalizeAxis(Fixture.Player->GetActorRotation().Yaw - Turn.Value))), 0.f, 0.5f);
	}

	// A hit that takes HP to 0 is death whatever the grade.
	for (const EBFHitGrade Grade : { EBFHitGrade::SmallBlow, EBFHitGrade::LargeBlow, EBFHitGrade::Faceplant })
	{
		const FString Path = FString::Printf(TEXT("grade_lethal_%s"), *StaticEnum<EBFHitGrade>()->GetNameStringByValue(static_cast<int64>(Grade)));
		FFixture Fixture;
		if (!Fixture.Spawn(*this, Path))
		{
			return false;
		}
		Fixture.LethalAttacker->AttackDefinition->HitGrade = Grade;
		Fixture.PostPhysicsTick.Action = [&Fixture]() { Fixture.FireFrom(*Fixture.LethalAttacker, FromFront); };
		Fixture.Tick();
		const UAnimMontage* Montage = ActiveMontage(Fixture);
		TestTrue(FString::Printf(TEXT("%s: the lethal hit starts the death"), *Path), Fixture.Has(BFGameplayTags::State_Dead));
		TestFalse(FString::Printf(TEXT("%s: no hit reaction"), *Path), Fixture.Has(BFGameplayTags::State_HitReact));
		TestTrue(FString::Printf(TEXT("%s: no grade montage plays (%s)"), *Path, *GetNameSafe(Montage)),
			!Montage || !(Montage->GetName().StartsWith(TEXT("AM_Player_SmallBlow")) || Montage->GetName().StartsWith(TEXT("AM_Player_LargeBlow")) || Montage->GetName() == TEXT("AM_Player_Faceplant")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeIFramesSpanTest, "BossFight.HitGrades.IFramesSpan", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFHitGradeIFramesSpanTest::RunTest(const FString& Parameters)
{
	using namespace BFMontageWindowLifecycleTestData;
	for (const FGradeCase& Case : GetGradeShapeCases())
	{
		const FString Path = FString::Printf(TEXT("iframes_span_%s"), *GradeCaseName(Case));
		FFixture Fixture;
		if (!SpawnGraded(Fixture, *this, Path, Case.Grade))
		{
			return false;
		}
		HitInFrame(Fixture, Case.From);
		const UAnimMontage* Montage = ActiveMontage(Fixture);
		if (!TestTrue(FString::Printf(TEXT("%s: %s plays"), *Path, Case.Montage), Montage && Montage->GetName() == Case.Montage))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: State.IFrames is on in the frame the hit reaction starts"), *Path), Fixture.Has(BFGameplayTags::State_IFrames));
		const float DodgeSeconds = DodgeOpenSeconds(*Montage);
		int32 FirstDodgeFrame = INDEX_NONE;
		int32 FirstOffFrame = INDEX_NONE;
		int32 MissingFrames = 0;
		int32 ReopenedFrames = 0;
		bool bDodgeOpenWhenOff = false;
		float DodgePosition = -1.f;
		float PreviousPosition = 0.f;
		while (Fixture.Has(BFGameplayTags::State_HitReact) && Fixture.Frame < MaxFrames)
		{
			const bool bIFrames = Fixture.Has(BFGameplayTags::State_IFrames);
			const bool bDodge = Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge);
			const float Position = MontagePosition(Fixture, Montage);
			if (FirstDodgeFrame == INDEX_NONE && bDodge)
			{
				FirstDodgeFrame = Fixture.Frame;
				DodgePosition = Position;
				AddInfo(FString::Printf(TEXT("%s: the dodge opens at frame %d between montage positions %.4f and %.4f"), *Path, FirstDodgeFrame, PreviousPosition, Position));
			}
			MissingFrames += FirstDodgeFrame == INDEX_NONE && !bIFrames ? 1 : 0;
			if (FirstOffFrame == INDEX_NONE && !bIFrames)
			{
				FirstOffFrame = Fixture.Frame;
				bDodgeOpenWhenOff = bDodge;
			}
			ReopenedFrames += FirstOffFrame != INDEX_NONE && bIFrames ? 1 : 0;
			PreviousPosition = Position;
			Fixture.Tick();
		}
		TestEqual(FString::Printf(TEXT("%s: State.IFrames is on in every frame before the dodge opens"), *Path), MissingFrames, 0);
		if (TestTrue(FString::Printf(TEXT("%s: the dodge opens"), *Path), FirstDodgeFrame != INDEX_NONE))
		{
			TestTrue(FString::Printf(TEXT("%s: the dodge opens at %.3f s of the montage"), *Path, DodgeSeconds),
				DodgePosition >= DodgeSeconds - GradeWindowTolerance && DodgePosition <= DodgeSeconds + GradeFrameTolerance);
			TestEqual(FString::Printf(TEXT("%s: State.IFrames drops exactly in the frame after the dodge opens (dodge %d, off %d)"), *Path, FirstDodgeFrame, FirstOffFrame),
				FirstOffFrame, FirstDodgeFrame + 1);
		}
		TestTrue(FString::Printf(TEXT("%s: the dodge window is open in the frame State.IFrames drops"), *Path), bDodgeOpenWhenOff);
		TestEqual(FString::Printf(TEXT("%s: State.IFrames stays off after it drops"), *Path), ReopenedFrames, 0);
		Fixture.RunToEnd();
		Fixture.Finish(1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeHitWhileDownTest, "BossFight.HitGrades.HitWhileDown", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFHitGradeHitWhileDownTest::RunTest(const FString& Parameters)
{
	using namespace BFMontageWindowLifecycleTestData;
	const FGradeCase& Case = GetGradeCases()[0];
	const FString Path = FString::Printf(TEXT("hit_while_down_%s"), *GradeCaseName(Case));
	FFixture Fixture;
	if (!SpawnGraded(Fixture, *this, Path, Case.Grade))
	{
		return false;
	}
	const auto HP = [&Fixture]() { return Fixture.ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()); };
	const auto Apply = [&Fixture]()
	{
		Fixture.Attacker->SetActorLocation(Fixture.Player->GetActorLocation() + FromFront * BFTestAttackRules::AttackerDistance);
		const EBFAttackHitResult Result = BFDamageApplication::ApplyAttackDamage(*Fixture.Attacker->GetAbilitySystemComponent(), *Fixture.ASC, Fixture.Attacker->DamageEffect,
			*Fixture.Attacker->AttackDefinition, 1.f, nullptr);
		Fixture.Attacker->SetActorLocation(FVector(0.f, 0.f, -10000.f));
		return Result;
	};
	const float HPBefore = HP();
	HitInFrame(Fixture, Case.From);
	const UAnimMontage* Montage = ActiveMontage(Fixture);
	TestTrue(FString::Printf(TEXT("%s: the grade hit takes HP"), *Path), HP() < HPBefore);
	const float LyingSeconds = Montage ? GetupSeconds(*Montage) - 0.15f : 0.f;
	if (!TestTrue(FString::Printf(TEXT("%s: the player lies down"), *Path), TickUntil(Fixture, [Montage, LyingSeconds](const FFixture& Running)
	{
		return MontagePosition(Running, Montage) >= LyingSeconds;
	})))
	{
		return false;
	}
	const float HPDown = HP();
	const float PositionDown = MontagePosition(Fixture, Montage);
	TestTrue(FString::Printf(TEXT("%s: a hit while down is negated"), *Path), Apply() == EBFAttackHitResult::Negated);
	TestEqual(FString::Printf(TEXT("%s: a hit while down takes no HP"), *Path), HP(), HPDown);
	TestTrue(FString::Printf(TEXT("%s: a hit while down does not restart the montage"), *Path),
		ActiveMontage(Fixture) == Montage && MontagePosition(Fixture, Montage) >= PositionDown);

	if (!TestTrue(FString::Printf(TEXT("%s: the getup dodge opens"), *Path), TickUntil(Fixture, [](const FFixture& Running)
	{
		return Running.Has(BFGameplayTags::State_CancelWindow_Dodge) && !Running.Has(BFGameplayTags::State_IFrames);
	})))
	{
		return false;
	}
	Fixture.Attacker->AttackDefinition->HitGrade = EBFHitGrade::Stagger;
	const float HPUp = HP();
	TestTrue(FString::Printf(TEXT("%s: a hit after the dodge opens lands"), *Path), Apply() == EBFAttackHitResult::Hit);
	TestTrue(FString::Printf(TEXT("%s: a hit after the dodge opens takes HP"), *Path), HP() < HPUp);
	const UAnimMontage* After = ActiveMontage(Fixture);
	TestTrue(FString::Printf(TEXT("%s: a hit after the dodge opens starts a new hit reaction (%s)"), *Path, *GetNameSafe(After)),
		Fixture.Has(BFGameplayTags::State_HitReact) && After && After->GetName().StartsWith(TEXT("AM_Player_HitReact_")));
	Fixture.RunToEnd();
	Fixture.Finish(2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeRollOpensTest, "BossFight.HitGrades.RollOpens", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFHitGradeRollOpensTest::RunTest(const FString& Parameters)
{
	using namespace BFMontageWindowLifecycleTestData;
	const FGradeCase& Case = GetGradeCases()[0];
	for (const FGameplayTag& DodgeInput : { FGameplayTag(BFGameplayTags::InputTag_Dodge_DodgeRoll), FGameplayTag(BFGameplayTags::InputTag_Dodge_Backstep) })
	{
		const FString Path = FString::Printf(TEXT("roll_opens_%s_%s"), *GradeCaseName(Case), *DodgeInput.ToString());
		FFixture Fixture;
		if (!SpawnGraded(Fixture, *this, Path, Case.Grade))
		{
			return false;
		}
		HitInFrame(Fixture, Case.From);
		const UAnimMontage* Montage = ActiveMontage(Fixture);
		if (!TestTrue(FString::Printf(TEXT("%s: the dodge input window opens in the getup"), *Path), TickUntil(Fixture, [](const FFixture& Running)
		{
			return Running.Has(BFGameplayTags::State_InputWindow_Dodge);
		})))
		{
			return false;
		}
		const float DodgeSeconds = DodgeOpenSeconds(*Montage);
		PressInFrame(Fixture, DodgeInput);
		TestFalse(FString::Printf(TEXT("%s: the dodge does not start before its window"), *Path), Fixture.Has(BFGameplayTags::State_Dodge));
		// The buffered dodge starts in the pre-physics part of a tick, before the mesh advances the montage. So the montage
		// position when it starts is the one read before that tick, and the tick before ends one frame earlier. The check passes when
		// the dodge time lies between those two positions.
		float EarlierPosition = MontagePosition(Fixture, Montage);
		float StartPosition = EarlierPosition;
		while (!Fixture.Has(BFGameplayTags::State_Dodge) && Fixture.Has(BFGameplayTags::State_HitReact) && Fixture.Frame < MaxFrames)
		{
			EarlierPosition = StartPosition;
			StartPosition = MontagePosition(Fixture, Montage);
			Fixture.Tick();
		}
		AddInfo(FString::Printf(TEXT("%s: the dodge starts at montage position %.4f; the tick before ends at %.4f"), *Path, StartPosition, EarlierPosition));
		if (TestTrue(FString::Printf(TEXT("%s: the buffered dodge starts"), *Path), Fixture.Has(BFGameplayTags::State_Dodge)))
		{
			TestTrue(FString::Printf(TEXT("%s: the dodge does not start before %.3f s of the montage (%.4f)"), *Path, DodgeSeconds, StartPosition),
				StartPosition >= DodgeSeconds - GradeWindowTolerance);
			TestTrue(FString::Printf(TEXT("%s: the dodge starts in the first tick after %.3f s of the montage (%.4f, %.4f)"), *Path, DodgeSeconds, EarlierPosition, StartPosition),
				EarlierPosition <= DodgeSeconds + GradeWindowTolerance && StartPosition - EarlierPosition <= GradeFrameTolerance);
			TestFalse(FString::Printf(TEXT("%s: the dodge ends the hit reaction"), *Path), Fixture.Has(BFGameplayTags::State_HitReact));
		}
		Fixture.RunToEnd();
		Fixture.Finish(2);
	}

	// Attack, guard, Flask and move wait for the montage to end.
	const FString Path = FString::Printf(TEXT("others_wait_%s"), *GradeCaseName(Case));
	FFixture Fixture;
	if (!SpawnGraded(Fixture, *this, Path, Case.Grade))
	{
		return false;
	}
	HitInFrame(Fixture, Case.From);
	const UAnimMontage* Montage = ActiveMontage(Fixture);
	if (!TestNotNull(FString::Printf(TEXT("%s: a montage plays"), *Path), Montage))
	{
		return false;
	}
	const float Length = Montage->GetPlayLength();
	const UClass* FlaskClass = Fixture.FindAbilityClass(FlaskClassName);
	TestNotNull(FString::Printf(TEXT("%s: the player has the Flask"), *Path), FlaskClass);
	const auto FlaskActive = [&Fixture, FlaskClass]()
	{
		const FGameplayAbilitySpec* Spec = FlaskClass ? Fixture.FindSpec(FlaskClass) : nullptr;
		return Spec && Spec->IsActive();
	};
	const auto TryOthers = [this, &Fixture, &Path, &FlaskActive](const TCHAR* When)
	{
		PressInFrame(Fixture, BFGameplayTags::InputTag_Attack_Light);
		TestFalse(FString::Printf(TEXT("%s: no attack %s"), *Path, When), Fixture.Has(BFGameplayTags::State_Attack));
		Fixture.PrePhysicsTick.Action = [&Fixture]() { Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard); };
		Fixture.Tick();
		TestFalse(FString::Printf(TEXT("%s: no guard %s"), *Path, When), Fixture.Has(BFGameplayTags::State_Guard));
		Fixture.ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Guard);
		PressInFrame(Fixture, BFGameplayTags::InputTag_Flask);
		TestFalse(FString::Printf(TEXT("%s: no Flask %s"), *Path, When), FlaskActive());
		Fixture.ASC->ClearInputBuffer();
	};
	TickUntil(Fixture, [](const FFixture& Running) { return Running.Has(BFGameplayTags::State_InputWindow_Dodge); });
	TryOthers(TEXT("during the getup"));
	TickUntil(Fixture, [](const FFixture& Running) { return Running.Has(BFGameplayTags::State_CancelWindow_Dodge); });
	TryOthers(TEXT("after the dodge opens"));
	Fixture.Player->ApplyMoveInput(FVector2D(0.f, 1.f));
	// The position reads 0 once the montage blends out, so keep the furthest position it reached.
	float LastPosition = 0.f;
	while (Fixture.Has(BFGameplayTags::State_HitReact) && Fixture.Frame < MaxFrames)
	{
		LastPosition = FMath::Max(LastPosition, MontagePosition(Fixture, Montage));
		Fixture.Tick();
	}
	Fixture.Player->ApplyMoveInput(FVector2D::ZeroVector);
	TestTrue(FString::Printf(TEXT("%s: move input does not end the montage early (last position %.4f of %.4f)"), *Path, LastPosition, Length),
		LastPosition >= Length - Montage->BlendOut.GetBlendTime() - 2.f * TickSeconds);
	Fixture.Tick();
	Fixture.ASC->ClearInputBuffer();
	PressInFrame(Fixture, BFGameplayTags::InputTag_Attack_Light);
	TestTrue(FString::Printf(TEXT("%s: an attack starts after the montage ends"), *Path), Fixture.Has(BFGameplayTags::State_Attack));
	Fixture.RunToEnd();
	Fixture.Finish(2);
	return true;
}

namespace BFMontageWindowLifecycleTestData
{
	enum class EIFramesExit : uint8
	{
		Cancel,
		MontageStop,
	};

	struct FIFramesCase
	{
		const TCHAR* Name;
		const TCHAR* AbilityClassName;
		TFunction<void(FFixture&)> Start;
		int32 ExitFrame;
		EIFramesExit Exit;
	};

	const TArray<FIFramesCase>& GetIFramesCases()
	{
		static const auto Roll = [](FFixture& Fixture) { PressInFrame(Fixture, BFGameplayTags::InputTag_Dodge_DodgeRoll); };
		static const auto SmallBlow = [](FFixture& Fixture)
		{
			Fixture.Attacker->AttackDefinition->HitGrade = EBFHitGrade::SmallBlow;
			HitInFrame(Fixture, FromFront);
		};
		static const TArray<FIFramesCase> Cases = {
			{ TEXT("roll_cancelled"), TEXT("GA_Player_DodgeRoll_C"), Roll, 8, EIFramesExit::Cancel },
			{ TEXT("roll_montage_stop"), TEXT("GA_Player_DodgeRoll_C"), Roll, 8, EIFramesExit::MontageStop },
			{ TEXT("smallblow_montage_stop"), HitReactionClassName, SmallBlow, 30, EIFramesExit::MontageStop },
		};
		return Cases;
	}

	bool RunIFramesExit(FAutomationTestBase& Test, const FIFramesCase& Case)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(Test, Case.Name))
		{
			return false;
		}
		const UClass* AbilityClass = Fixture.FindAbilityClass(Case.AbilityClassName);
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: the player has %s"), Case.Name, Case.AbilityClassName), AbilityClass))
		{
			return false;
		}
		Case.Start(Fixture);
		while (Fixture.Frame < Case.ExitFrame)
		{
			Fixture.Tick();
		}
		const FGameplayAbilitySpec* Spec = Fixture.FindSpec(AbilityClass);
		Test.TestTrue(FString::Printf(TEXT("%s: the ability has I-Frames before it ends"), Case.Name), Spec && Spec->IsActive() && Fixture.Has(BFGameplayTags::State_IFrames));
		Fixture.PrePhysicsTick.Action = [&Fixture, &Case, AbilityClass]()
		{
			if (Case.Exit == EIFramesExit::Cancel)
			{
				Fixture.ASC->CancelAbilityHandle(Fixture.FindSpec(AbilityClass)->Handle);
			}
			else if (UAnimInstance* AnimInstance = Fixture.GetAnimInstance())
			{
				AnimInstance->Montage_Stop(0.f, AnimInstance->GetCurrentActiveMontage());
			}
			Fixture.ExpectIFramesClosed(AbilityClass, TEXT("right after it ends"));
		};
		Fixture.Tick();
		Fixture.ExpectIFramesClosed(AbilityClass, TEXT("on the frame after it ends"));
		Fixture.RunToEnd();
		Fixture.Finish(1);
		return true;
	}

	constexpr float LockOnTargetDistance = 1500.f;
	constexpr float LockOnRollOffsetDegrees = 30.f;
	constexpr float MoveReleaseSeconds = 0.5f;
	constexpr float YawTolerance = 0.01f;

	enum class EActionStart : uint8
	{
		Press,
		Hold,
		MoveInput,
		Hit,
		LethalHit,
		Event,
		GuardBreakEvent,
		NoAction,
	};

	struct FAction
	{
		EActionStart Start;
		FGameplayTag InputOrEventTag;
		FGameplayTag StateTag;
		FGameplayTag CancelWindowTag;
	};

	enum class ERequestTime : uint8
	{
		AfterStart,
		BeforeMontageEnd,
		BeforeCancelWindow,
		AtCancelWindow,
		AtFlaskInputWindow,
	};

	enum class ENextStart : uint8
	{
		InRequestFrame,
		InRequestFrameWhileBlendingOut,
		AtCancelWindow,
		AtFlaskChainOpen,
		AtMontageEnd,
	};

	struct FFollowUpCase
	{
		const TCHAR* Name;
		FAction First;
		FAction Next;
		ERequestTime RequestTime;
		float RequestSeconds;
		ENextStart NextStart;
		bool bLockedOn = false;
		int32 FollowUps = 1;
		float StepSeconds = TickSeconds;
	};

	const TArray<FFollowUpCase>& GetFollowUpCases()
	{
		using namespace BFGameplayTags;
		static const FAction LightAttack = { EActionStart::Press, InputTag_Attack_Light, State_Attack, State_CancelWindow_Attack };
		static const FAction DodgeRoll = { EActionStart::Press, InputTag_Dodge_DodgeRoll, State_Dodge, State_CancelWindow_Dodge };
		static const FAction Backstep = { EActionStart::Press, InputTag_Dodge_Backstep, State_Dodge, State_CancelWindow_Dodge };
		static const FAction Guard = { EActionStart::Hold, InputTag_Guard, State_Guard, State_CancelWindow_Guard };
		static const FAction Flask = { EActionStart::Press, InputTag_Flask, State_Recovering, State_CancelWindow_Flask };
		static const FAction Walk = { EActionStart::MoveInput, {}, {}, State_CancelWindow_Move };
		static const FAction GuardBreak = { EActionStart::GuardBreakEvent, Event_GuardBreak, State_GuardBreak, {} };
		static const FAction Stagger = { EActionStart::Hit, {}, State_HitReact, {} };
		static const FAction Death = { EActionStart::LethalHit, {}, State_Dead, {} };
		// A sweep does no damage inside the I-Frames, so these rows send the event a hit sends.
		static const FAction HitEvent = { EActionStart::Event, Event_Damaged, State_HitReact, {} };
		static const FAction DeathEvent = { EActionStart::Event, Event_Death, State_Dead, {} };
		static const FAction Nothing = { EActionStart::NoAction, {}, {}, {} };

		using ERequest = ERequestTime;
		using EStart = ENextStart;
		static const TArray<FFollowUpCase> Cases = {
			{ TEXT("attack_attack_attack"), LightAttack, LightAttack, ERequest::BeforeCancelWindow, 0.2f, EStart::AtCancelWindow, false, 2 },
			{ TEXT("attack_roll"), LightAttack, DodgeRoll, ERequest::BeforeCancelWindow, 0.2f, EStart::AtCancelWindow },
			{ TEXT("attack_guard"), LightAttack, Guard, ERequest::AtCancelWindow, 0.f, EStart::InRequestFrame },
			{ TEXT("attack_hit"), LightAttack, Stagger, ERequest::AfterStart, 0.3f, EStart::InRequestFrame },
			{ TEXT("attack_death"), LightAttack, Death, ERequest::AfterStart, 0.3f, EStart::InRequestFrame },

			{ TEXT("roll_roll"), DodgeRoll, DodgeRoll, ERequest::BeforeCancelWindow, 0.4f, EStart::AtCancelWindow },
			{ TEXT("roll_end_attack"), DodgeRoll, LightAttack, ERequest::AfterStart, 0.95f, EStart::InRequestFrameWhileBlendingOut },
			{ TEXT("lockon_roll_end_attack"), DodgeRoll, LightAttack, ERequest::BeforeMontageEnd, 0.13f, EStart::InRequestFrameWhileBlendingOut, true },
			{ TEXT("roll_iframes_hit"), DodgeRoll, HitEvent, ERequest::AfterStart, 0.1f, EStart::InRequestFrame },
			{ TEXT("roll_end_hit"), DodgeRoll, Stagger, ERequest::AfterStart, 0.95f, EStart::InRequestFrameWhileBlendingOut },
			{ TEXT("roll_iframes_death"), DodgeRoll, DeathEvent, ERequest::AfterStart, 0.1f, EStart::InRequestFrame },
			{ TEXT("roll_end_death"), DodgeRoll, Death, ERequest::AfterStart, 0.95f, EStart::InRequestFrameWhileBlendingOut },

			{ TEXT("backstep_held_attack"), Backstep, LightAttack, ERequest::AfterStart, 0.333f, EStart::AtCancelWindow },
			{ TEXT("backstep_end_attack"), Backstep, LightAttack, ERequest::AfterStart, 1.05f, EStart::InRequestFrameWhileBlendingOut },
			{ TEXT("backstep_iframes_hit"), Backstep, HitEvent, ERequest::AfterStart, 0.1f, EStart::InRequestFrame },
			{ TEXT("backstep_end_hit"), Backstep, Stagger, ERequest::AfterStart, 1.05f, EStart::InRequestFrameWhileBlendingOut },
			{ TEXT("backstep_iframes_death"), Backstep, DeathEvent, ERequest::AfterStart, 0.1f, EStart::InRequestFrame },
			{ TEXT("backstep_end_death"), Backstep, Death, ERequest::AfterStart, 1.05f, EStart::InRequestFrameWhileBlendingOut },

			{ TEXT("hit_roll"), Stagger, DodgeRoll, ERequest::BeforeCancelWindow, 0.2f, EStart::AtCancelWindow },
			{ TEXT("hit_guard"), Stagger, Guard, ERequest::AtCancelWindow, 0.f, EStart::InRequestFrame },
			{ TEXT("hit_hit"), Stagger, Stagger, ERequest::BeforeMontageEnd, 0.4f, EStart::InRequestFrame },
			{ TEXT("hit_death"), Stagger, Death, ERequest::BeforeMontageEnd, 0.4f, EStart::InRequestFrame },

			{ TEXT("guardbreak_roll"), GuardBreak, DodgeRoll, ERequest::AtCancelWindow, 0.f, EStart::InRequestFrame },
			{ TEXT("guardbreak_death"), GuardBreak, Death, ERequest::BeforeMontageEnd, 0.3f, EStart::InRequestFrame },

			{ TEXT("flask_full"), Flask, Nothing, ERequest::AfterStart, 0.f, EStart::AtMontageEnd },
			{ TEXT("flask_flask_flask"), Flask, Flask, ERequest::AtFlaskInputWindow, 0.f, EStart::AtFlaskChainOpen, false, 2 },
			{ TEXT("flask_flask_flask_4fps"), Flask, Flask, ERequest::AtFlaskInputWindow, 0.f, EStart::AtFlaskChainOpen, false, 2, 0.25f },
			{ TEXT("flask_attack"), Flask, LightAttack, ERequest::BeforeCancelWindow, 0.2f, EStart::AtCancelWindow },
			{ TEXT("flask_guard"), Flask, Guard, ERequest::AtCancelWindow, 0.f, EStart::InRequestFrame },
			{ TEXT("flask_move"), Flask, Walk, ERequest::AfterStart, 0.333f, EStart::AtCancelWindow },
			{ TEXT("flask_roll"), Flask, DodgeRoll, ERequest::AfterStart, 1.f, EStart::InRequestFrame },
			{ TEXT("flask_hit"), Flask, Stagger, ERequest::AfterStart, 0.8f, EStart::InRequestFrame },
			{ TEXT("flask_death"), Flask, Death, ERequest::AfterStart, 0.8f, EStart::InRequestFrame },
		};
		return Cases;
	}

	bool LockOnToTarget(FFixture& Fixture)
	{
		APlayerController* Controller = Fixture.World.Spawn<APlayerController>();
		ABFTestLockOnTarget* Target = ABFTestLockOnTarget::SpawnTestTarget(Fixture.World.Get(), nullptr, FTransform(FVector(LockOnTargetDistance, 0.f, 0.f)), { NAME_None });
		if (!Fixture.Test->TestNotNull(FString::Printf(TEXT("%s: the player controller spawns"), *Fixture.Path), Controller)
			|| !Fixture.Test->TestNotNull(FString::Printf(TEXT("%s: the lock-on target spawns"), *Fixture.Path), Target))
		{
			return false;
		}
		Controller->SetAsLocalPlayerController();
		Controller->Possess(Fixture.Player);
		Fixture.Tick();
		Fixture.Player->GetLockOn()->ToggleLockOn();
		return Fixture.Test->TestTrue(FString::Printf(TEXT("%s: the player locks on"), *Fixture.Path), Fixture.Player->GetLockOn()->GetTarget() == Target);
	}

	float GetYawFrom(const FFixture& Fixture, float Yaw)
	{
		return FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(Fixture.Player->GetActorRotation().Yaw)));
	}

	void ExpectAttackLeavesRollYaw(FFixture& Fixture, float RollYaw)
	{
		int32 FramesTowardRoll = 0;
		float FromRoll = GetYawFrom(Fixture, RollYaw);
		while (Fixture.Has(BFGameplayTags::State_Attack) && Fixture.Frame < MaxFrames)
		{
			Fixture.Tick();
			const float NewFromRoll = GetYawFrom(Fixture, RollYaw);
			FramesTowardRoll += NewFromRoll < FromRoll - YawTolerance ? 1 : 0;
			FromRoll = NewFromRoll;
		}
		const TOptional<float> TargetYaw = Fixture.Player->GetLockOn()->GetFacingYaw();
		Fixture.Test->TestEqual(FString::Printf(TEXT("%s: the body never turns back to the roll direction during the attack"), *Fixture.Path), FramesTowardRoll, 0);
		if (Fixture.Test->TestTrue(FString::Printf(TEXT("%s: the player is still locked on"), *Fixture.Path), TargetYaw.IsSet()))
		{
			Fixture.Test->TestTrue(FString::Printf(TEXT("%s: the attack turns to the target (%.2f from the target, %.2f from the roll direction)"), *Fixture.Path,
				GetYawFrom(Fixture, TargetYaw.GetValue()), FromRoll), GetYawFrom(Fixture, TargetYaw.GetValue()) < FromRoll);
		}
	}

	void StartInFrame(FFixture& Fixture, const FAction& Action)
	{
		switch (Action.Start)
		{
		case EActionStart::Press:
			PressInFrame(Fixture, Action.InputOrEventTag);
			break;
		case EActionStart::Hold:
			Fixture.PrePhysicsTick.Action = [&Fixture, &Action]() { Fixture.ASC->AbilityInputTagPressed(Action.InputOrEventTag); };
			Fixture.Tick();
			break;
		case EActionStart::MoveInput:
			Fixture.Player->ApplyMoveInput(FVector2D(0.f, 1.f));
			Fixture.Tick();
			break;
		case EActionStart::Hit:
			HitInFrame(Fixture, FromFront);
			break;
		case EActionStart::LethalHit:
			Fixture.PostPhysicsTick.Action = [&Fixture]() { Fixture.FireFrom(*Fixture.LethalAttacker, FromFront); };
			Fixture.Tick();
			break;
		case EActionStart::Event:
			Fixture.PrePhysicsTick.Action = [&Fixture, &Action]() { Fixture.SendEvent(Action.InputOrEventTag, Fixture.Attacker->AttackDefinition); };
			Fixture.Tick();
			break;
		case EActionStart::GuardBreakEvent:
			Fixture.PrePhysicsTick.Action = [&Fixture]() { Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard); };
			Fixture.Tick();
			Fixture.PrePhysicsTick.Action = [&Fixture, &Action]()
			{
				Fixture.SendEvent(Action.InputOrEventTag, Fixture.Attacker->AttackDefinition);
				Fixture.ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Guard);
			};
			Fixture.Tick();
			break;
		case EActionStart::NoAction:
			break;
		}
	}

	const FAnimMontageInstance* ActiveInstance(const FFixture& Fixture)
	{
		const UAnimInstance* AnimInstance = Fixture.GetAnimInstance();
		return AnimInstance ? AnimInstance->GetActiveMontageInstance() : nullptr;
	}

	struct FFirstAction
	{
		const UAnimMontage* Montage = nullptr;
		int32 InstanceID = INDEX_NONE;
		int32 StartFrame = 0;

		float GetPosition(const FFixture& Fixture) const
		{
			const FAnimMontageInstance* Instance = Fixture.GetAnimInstance()->GetMontageInstanceForID(InstanceID);
			return Instance ? Instance->GetPosition() : -1.f;
		}

		int32 CountOpenWindows(const FFixture& Fixture) const
		{
			int32 Count = 0;
			for (const TPair<int32, FGameplayTag>& Window : Fixture.ASC->GetOpenMontageWindowsForTest())
			{
				Count += Window.Key == InstanceID ? 1 : 0;
			}
			return Count;
		}
	};

	bool IsRequestTime(const FFixture& Fixture, const FFollowUpCase& Case, const FFirstAction& First)
	{
		const float SecondsAfterStart = (Fixture.Frame - First.StartFrame) * Fixture.StepSeconds + UE_KINDA_SMALL_NUMBER;
		switch (Case.RequestTime)
		{
		case ERequestTime::BeforeMontageEnd:
			return SecondsAfterStart >= First.Montage->GetPlayLength() - Case.RequestSeconds;
		case ERequestTime::BeforeCancelWindow:
			return First.GetPosition(Fixture) >= BFTestMontageWindows::FindWindow(*First.Montage, Case.Next.CancelWindowTag).Start - Case.RequestSeconds;
		case ERequestTime::AtCancelWindow:
			return Fixture.Has(Case.Next.CancelWindowTag);
		case ERequestTime::AtFlaskInputWindow:
			return Fixture.Has(BFGameplayTags::State_InputWindow_Flask);
		default:
			return SecondsAfterStart >= Case.RequestSeconds;
		}
	}

	TOptional<float> FindNextStartPosition(const FFixture& Fixture, const FFollowUpCase& Case, const FFirstAction& First)
	{
		switch (Case.NextStart)
		{
		case ENextStart::AtCancelWindow:
			return BFTestMontageWindows::FindWindow(*First.Montage, Case.Next.CancelWindowTag).Start;
		case ENextStart::AtFlaskChainOpen:
			return CastChecked<UBFFlaskAbility>(Fixture.FindAbilityClass(FlaskClassName)->GetDefaultObject())->FindChainOpenMontagePosition();
		case ENextStart::AtMontageEnd:
			return First.Montage->GetPlayLength() - First.Montage->BlendOutTriggerTime;
		default:
			return {};
		}
	}

	bool HasNextStarted(const FFixture& Fixture, const FFollowUpCase& Case, const FFirstAction& First)
	{
		if (!Case.Next.StateTag.IsValid())
		{
			return !Fixture.Has(Case.First.StateTag);
		}
		if (Case.Next.StateTag != Case.First.StateTag)
		{
			return Fixture.Has(Case.Next.StateTag);
		}
		const FAnimMontageInstance* Instance = ActiveInstance(Fixture);
		return Fixture.Has(Case.Next.StateTag) && Instance && Instance->GetInstanceID() != First.InstanceID;
	}

	bool RunNextAction(FFixture& Fixture, const FFollowUpCase& Case, float RollYaw)
	{
		FAutomationTestBase& Test = *Fixture.Test;
		const FAnimMontageInstance* Playing = ActiveInstance(Fixture);
		if (!Test.TestTrue(FString::Printf(TEXT("%s: the first action starts"), Case.Name), Playing && Fixture.Has(Case.First.StateTag)))
		{
			return false;
		}
		const FFirstAction First = { Playing->Montage, Playing->GetInstanceID(), Fixture.Frame - 1 };
		while (!IsRequestTime(Fixture, Case, First) && Fixture.Frame < MaxFrames)
		{
			if (Case.bLockedOn && (Fixture.Frame - First.StartFrame) * TickSeconds >= MoveReleaseSeconds)
			{
				Fixture.Player->ApplyMoveInput(FVector2D::ZeroVector);
			}
			Fixture.Tick();
		}

		Test.TestTrue(FString::Printf(TEXT("%s: the first action is still on at the request"), Case.Name), Fixture.Has(Case.First.StateTag));
		if (Case.bLockedOn)
		{
			Test.TestEqual(FString::Printf(TEXT("%s: the roll has turned the body to its direction"), Case.Name), GetYawFrom(Fixture, RollYaw), 0.f, YawTolerance);
		}
		if (Case.NextStart == ENextStart::InRequestFrameWhileBlendingOut)
		{
			const FAnimMontageInstance* Instance = Fixture.GetAnimInstance()->GetMontageInstanceForID(First.InstanceID);
			Test.TestTrue(FString::Printf(TEXT("%s: the first montage is blending out at the request"), Case.Name), Instance && Instance->IsStopped());
		}

		const int32 OpenAtRequest = First.CountOpenWindows(Fixture);
		Test.TestTrue(FString::Printf(TEXT("%s: the first montage has an open window at the request"), Case.Name), OpenAtRequest > 0);
		const float RequestPosition = First.GetPosition(Fixture);
		const TOptional<float> ExpectedPosition = FindNextStartPosition(Fixture, Case, First);
		float StartPosition = RequestPosition;
		StartInFrame(Fixture, Case.Next);
		while (ExpectedPosition.IsSet() && !HasNextStarted(Fixture, Case, First) && Fixture.Frame < MaxFrames)
		{
			StartPosition = First.GetPosition(Fixture);
			Fixture.Tick();
		}
		Test.AddInfo(FString::Printf(TEXT("%s: asked for at montage %.3f s with %d windows open, started at %.3f s"), Case.Name, RequestPosition, OpenAtRequest, StartPosition));
		if (!Test.TestTrue(FString::Printf(TEXT("%s: the next action starts"), Case.Name), HasNextStarted(Fixture, Case, First)))
		{
			return false;
		}
		if (ExpectedPosition.IsSet())
		{
			Test.TestEqual(FString::Printf(TEXT("%s: the next action waits for its time"), Case.Name), StartPosition, ExpectedPosition.GetValue(), 2.f * Fixture.StepSeconds);
		}
		Test.TestEqual(FString::Printf(TEXT("%s: %s of the first action is gone in the frame the next action starts"), Case.Name, *Case.First.StateTag.ToString()),
			Fixture.ASC->GetTagCount(Case.First.StateTag), Case.Next.StateTag == Case.First.StateTag ? 1 : 0);
		Test.TestEqual(FString::Printf(TEXT("%s: no window of the first montage is open in the frame the next action starts"), Case.Name), First.CountOpenWindows(Fixture), 0);
		return true;
	}

	void RespawnAfterDeath(FFixture& Fixture)
	{
		const int32 DiedFrame = Fixture.Frame;
		while ((Fixture.Frame - DiedFrame) * Fixture.StepSeconds < DeadSeconds)
		{
			Fixture.Tick();
		}
		Fixture.ASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetFlaskChargesAttribute(), 0.f);
		Fixture.Player->Respawn();
		Fixture.Tick();
		Fixture.Test->TestEqual(FString::Printf(TEXT("%s: the respawn refills the Flask"), *Fixture.Path), Fixture.ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetFlaskChargesAttribute()),
			Fixture.ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxFlaskChargesAttribute()));
		Fixture.Test->TestTrue(FString::Printf(TEXT("%s: the weapon shows after the respawn"), *Fixture.Path), Fixture.Player->GetWeaponMesh()->IsVisible());
		Fixture.Test->TestFalse(FString::Printf(TEXT("%s: the Flask bottle is hidden after the respawn"), *Fixture.Path), Fixture.Player->GetFlaskMesh()->IsVisible());
	}

	bool RunFollowUp(FAutomationTestBase& Test, const FFollowUpCase& Case)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(Test, Case.Name) || (Case.bLockedOn && !LockOnToTarget(Fixture)))
		{
			return false;
		}
		Fixture.StepSeconds = Case.StepSeconds;
		if (Case.bLockedOn)
		{
			const float Offset = FMath::DegreesToRadians(LockOnRollOffsetDegrees);
			Fixture.Player->ApplyMoveInput(FVector2D(FMath::Sin(Offset), FMath::Cos(Offset)));
		}
		const float RollYaw = Fixture.Player->GetMoveInputWorldDirection().Rotation().Yaw;

		StartInFrame(Fixture, Case.First);
		for (int32 Index = 0; Index < Case.FollowUps; ++Index)
		{
			if (!RunNextAction(Fixture, Case, RollYaw))
			{
				return false;
			}
		}
		if (Case.bLockedOn)
		{
			ExpectAttackLeavesRollYaw(Fixture, RollYaw);
		}
		if (Case.Next.StateTag == BFGameplayTags::State_Dead)
		{
			RespawnAfterDeath(Fixture);
		}
		Fixture.ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Guard);
		Fixture.Player->ApplyMoveInput(FVector2D::ZeroVector);
		Fixture.RunToEnd();
		Fixture.Finish(1);
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFMontageWindowIFramesTest, "BossFight.MontageWindows.IFrames", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFMontageWindowIFramesTest::RunTest(const FString& Parameters)
{
	using namespace BFMontageWindowLifecycleTestData;
	for (const FIFramesCase& Case : GetIFramesCases())
	{
		RunIFramesExit(*this, Case);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFollowUpTest, "BossFight.MontageWindows.FollowUp", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFFollowUpTest::RunTest(const FString& Parameters)
{
	using namespace BFMontageWindowLifecycleTestData;
	for (const FFollowUpCase& Case : GetFollowUpCases())
	{
		RunFollowUp(*this, Case);
	}
	return true;
}

#endif
