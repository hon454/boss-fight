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
	constexpr int32 MaxTailFrames = 480;
	// From the death to the retry of the path: past the end of the dissolve, 4.99 s after the death.
	constexpr float DeadSeconds = 5.5f;
	constexpr int32 IdleFramesToFinish = 5;
	constexpr float LethalAttackPower = 100000.f;
	const FVector FromFront(1.f, 0.f, 0.f);
	const TCHAR* const SkippedBones[] = { TEXT("root"), TEXT("ik_hand_root"), TEXT("ik_hand_gun"), TEXT("ik_hand_r"), TEXT("ik_hand_l"), TEXT("ik_foot_root"), TEXT("ik_foot_l"),
		TEXT("ik_foot_r"), TEXT("weapon_r"), TEXT("weapon_l") };
	const TCHAR* const LegBoneParts[] = { TEXT("thigh"), TEXT("calf"), TEXT("foot"), TEXT("ball"), TEXT("pelvis") };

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

	struct FFixture;

	struct FStep
	{
		TFunction<bool(const FFixture&)> When;
		TFunction<void(FFixture&)> PrePhysics;
		TFunction<void(FFixture&)> PostPhysics;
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
		const UAnimMontage* ProbedFlaskMontage = nullptr;
		FName HeadBone;
		TArray<FName> UpperBodyBones;
		TMap<FName, FVector> LastBoneOffsets;
		TMap<int32, int32> FlaskOrdinals;
		TArray<FString> FlaskRows;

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
			if (ProbedFlaskMontage)
			{
				SampleFlaskPlayback();
			}
		}

		bool StartFlaskProbe(float InStepSeconds)
		{
			StepSeconds = InStepSeconds;
			for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
			{
				if (const UBFFlaskAbility* Flask = Cast<UBFFlaskAbility>(Spec.Ability))
				{
					ProbedFlaskMontage = Flask->FlaskMontage;
				}
			}
			const USkeletalMeshComponent* Mesh = Player->GetMesh();
			HeadBone = Mesh->GetBoneIndex(TEXT("head")) != INDEX_NONE ? FName(TEXT("head")) : FName(TEXT("Head"));
			for (int32 Index = 0; Index < Mesh->GetNumBones(); ++Index)
			{
				const FName Bone = Mesh->GetBoneName(Index);
				const FString BoneString = Bone.ToString();
				bool bSkipped = false;
				for (const TCHAR* Skipped : SkippedBones)
				{
					bSkipped |= BoneString.Equals(Skipped, ESearchCase::IgnoreCase);
				}
				for (const TCHAR* LegPart : LegBoneParts)
				{
					bSkipped |= BoneString.Contains(LegPart);
				}
				if (!bSkipped)
				{
					UpperBodyBones.Add(Bone);
				}
			}
			return Test->TestNotNull(FString::Printf(TEXT("%s: the player has a Flask montage"), *Path), ProbedFlaskMontage)
				&& Test->TestTrue(FString::Printf(TEXT("%s: the player mesh has hand_r and a head bone"), *Path), Mesh->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE && Mesh->GetBoneIndex(HeadBone) != INDEX_NONE)
				&& Test->TestTrue(FString::Printf(TEXT("%s: the player mesh has upper body bones"), *Path), !UpperBodyBones.IsEmpty());
		}

		void SampleFlaskPlayback()
		{
			const USkeletalMeshComponent* Mesh = Player->GetMesh();
			const UAnimInstance* AnimInstance = GetAnimInstance();
			FString Montages;
			if (AnimInstance)
			{
				for (const FAnimMontageInstance* Instance : AnimInstance->MontageInstances)
				{
					if (!Instance || !Instance->IsValid())
					{
						continue;
					}
					const FString Name = Instance->Montage == ProbedFlaskMontage ? FString::Printf(TEXT("flask%d"), FlaskOrdinals.FindOrAdd(Instance->GetInstanceID(), FlaskOrdinals.Num()))
						: GetNameSafe(Instance->Montage);
					const FAlphaBlend& Blend = Instance->GetBlend();
					Montages += FString::Printf(TEXT(" %s:%.4f/%.4f/%.0f/%d/%.3f"), *Name, Instance->GetPosition(), Instance->GetWeight(), Instance->GetDesiredWeight(),
						static_cast<int32>(Blend.GetBlendOption()), Blend.GetBlendTime());
				}
			}
			const FVector ActorLocation = Player->GetActorLocation();
			float UpperPeak = 0.f;
			for (const FName& Bone : UpperBodyBones)
			{
				const FVector Offset = Mesh->GetBoneLocation(Bone) - ActorLocation;
				if (const FVector* Last = LastBoneOffsets.Find(Bone))
				{
					UpperPeak = FMath::Max(UpperPeak, static_cast<float>(FVector::Dist(Offset, *Last)) / StepSeconds);
				}
				LastBoneOffsets.Add(Bone, Offset);
			}
			const double HandHead = Mesh->GetBoneLocation(TEXT("hand_r")).Z - Mesh->GetBoneLocation(HeadBone).Z;
			const bool bBottle = Player->GetFlaskMesh() && Player->GetFlaskMesh()->IsVisible();
			const bool bWeapon = Player->GetWeaponMesh() && Player->GetWeaponMesh()->IsVisible();
			FlaskRows.Add(FString::Printf(TEXT("frame=%d t=%.4f hh=%.2f upper=%.1f bottle=%d weapon=%d hidden=%d visible=%d hp=%.2f charges=%.0f recovering=%d montages=[%s ]"), Frame,
				Frame * StepSeconds, HandHead, UpperPeak, bBottle ? 1 : 0, bWeapon ? 1 : 0, ASC->GetTagCount(BFGameplayTags::State_WeaponHidden),
				ASC->GetTagCount(BFGameplayTags::State_FlaskVisible), ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()),
				ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetFlaskChargesAttribute()), Has(BFGameplayTags::State_Recovering) ? 1 : 0, *Montages));
		}

		void Run(TArray<FStep> Steps, int32 MinFrames = 0)
		{
			int32 NextStep = 0;
			int32 IdleFrames = 0;
			const int32 FrameLimit = MinFrames + MaxTailFrames;
			while (Frame < FrameLimit)
			{
				TArray<TFunction<void(FFixture&)>> PrePhysics;
				TArray<TFunction<void(FFixture&)>> PostPhysics;
				while (NextStep < Steps.Num() && (!Steps[NextStep].When || Steps[NextStep].When(*this)))
				{
					if (Steps[NextStep].PrePhysics)
					{
						PrePhysics.Add(Steps[NextStep].PrePhysics);
					}
					if (Steps[NextStep].PostPhysics)
					{
						PostPhysics.Add(Steps[NextStep].PostPhysics);
					}
					++NextStep;
				}
				if (!PrePhysics.IsEmpty())
				{
					PrePhysicsTick.Action = [this, PrePhysics]() { for (const TFunction<void(FFixture&)>& Action : PrePhysics) { Action(*this); } };
				}
				if (!PostPhysics.IsEmpty())
				{
					PostPhysicsTick.Action = [this, PostPhysics]() { for (const TFunction<void(FFixture&)>& Action : PostPhysics) { Action(*this); } };
				}
				Tick();
				const bool bDone = NextStep >= Steps.Num() && Frame >= MinFrames;
				IdleFrames = bDone && !IsAnyAbilityActive() ? IdleFrames + 1 : 0;
				if (IdleFrames >= IdleFramesToFinish)
				{
					break;
				}
			}
			Test->TestEqual(FString::Printf(TEXT("%s: every step ran"), *Path), NextStep, Steps.Num());
		}

		void Finish(int32 MinEndedAbilities)
		{
			for (const FString& Event : Events)
			{
				UE_LOG(LogTemp, Display, TEXT("BFWINDOWPROBE path=%s %s"), *Path, *Event);
			}
			for (const FString& Row : FlaskRows)
			{
				UE_LOG(LogTemp, Display, TEXT("BFFLASKPROBE path=%s %s"), *Path, *Row);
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

		void ExpectDodgeWindowsClosed(const UClass* DodgeClass, const TCHAR* When) const
		{
			const FGameplayAbilitySpec* Spec = FindSpec(DodgeClass);
			Test->TestFalse(FString::Printf(TEXT("%s: the dodge is over %s"), *Path, When), Spec && Spec->IsActive());
			Test->TestEqual(FString::Printf(TEXT("%s: State.IFrames is closed %s"), *Path, When), ASC->GetTagCount(BFGameplayTags::State_IFrames), 0);
			Test->TestEqual(FString::Printf(TEXT("%s: no window of the dodge montage instance is left %s"), *Path, When), CountOwnWindows(DodgeClass), 0);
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

	FStep AtFrame(int32 Frame, TFunction<void(FFixture&)> PrePhysics)
	{
		return { [Frame](const FFixture& Fixture) { return Fixture.Frame >= Frame; }, MoveTemp(PrePhysics), nullptr };
	}

	FStep WhenTag(const FGameplayTag& Tag, TFunction<void(FFixture&)> PrePhysics)
	{
		return { [Tag](const FFixture& Fixture) { return Fixture.Has(Tag); }, MoveTemp(PrePhysics), nullptr };
	}

	FStep PressAt(int32 Frame, const FGameplayTag& InputTag)
	{
		return AtFrame(Frame, [InputTag](FFixture& Fixture) { Fixture.Press(InputTag); });
	}

	FStep HoldAt(int32 Frame, const FGameplayTag& InputTag)
	{
		return AtFrame(Frame, [InputTag](FFixture& Fixture) { Fixture.ASC->AbilityInputTagPressed(InputTag); });
	}

	FStep ReleaseAt(int32 Frame, const FGameplayTag& InputTag)
	{
		return AtFrame(Frame, [InputTag](FFixture& Fixture) { Fixture.ASC->AbilityInputTagReleased(InputTag); });
	}

	FStep HitAt(int32 Frame, bool bLethal = false)
	{
		return { [Frame](const FFixture& Fixture) { return Fixture.Frame >= Frame; }, nullptr, [bLethal](FFixture& Fixture)
		{
			Fixture.FireFrom(bLethal ? *Fixture.LethalAttacker : *Fixture.Attacker, FromFront);
		} };
	}

	// Lands a lethal hit on the first frame Ready holds, and checks on that frame that Ready still holds when the hit lands and that death starts.
	FStep LethalHitWhen(const TCHAR* Label, TFunction<bool(const FFixture&)> Ready, const FVector& Direction = FromFront)
	{
		return { Ready, nullptr, [Label, Ready, Direction](FFixture& Fixture)
		{
			Fixture.Test->TestTrue(FString::Printf(TEXT("%s: %s on the frame death comes in"), *Fixture.Path, Label), Ready(Fixture));
			Fixture.FireFrom(*Fixture.LethalAttacker, Direction);
			Fixture.Test->TestTrue(FString::Printf(TEXT("%s: the lethal hit starts the death"), *Fixture.Path), Fixture.Has(BFGameplayTags::State_Dead));
		} };
	}

	// Stands the dead player up as the retry does. The death ability runs until then (spec Q-025: no retry starts on its own).
	FStep RespawnAfterDeath()
	{
		const TSharedRef<int32> DiedFrame = MakeShared<int32>(INDEX_NONE);
		return { [DiedFrame](const FFixture& Fixture)
		{
			if (!Fixture.Has(BFGameplayTags::State_Dead))
			{
				return false;
			}
			if (*DiedFrame == INDEX_NONE)
			{
				*DiedFrame = Fixture.Frame;
			}
			return (Fixture.Frame - *DiedFrame) * Fixture.StepSeconds >= DeadSeconds;
		}, [](FFixture& Fixture) { Fixture.Player->Respawn(); }, nullptr };
	}

	FStep MoveAt(int32 Frame, const FVector2D& Input)
	{
		return AtFrame(Frame, [Input](FFixture& Fixture) { Fixture.Player->ApplyMoveInput(Input); });
	}

	FStep EventAt(int32 Frame, const FGameplayTag& EventTag)
	{
		return AtFrame(Frame, [EventTag](FFixture& Fixture) { Fixture.SendEvent(EventTag, Fixture.Attacker->AttackDefinition); });
	}

	enum class EIFramesExit : uint8
	{
		HitReaction,
		Cancel,
		MontageStop,
	};

	bool RunIFramesExit(FAutomationTestBase& Test, const FString& Path, const TCHAR* DodgeClassName, const FGameplayTag& InputTag, int32 ExitFrame, EIFramesExit Exit)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(Test, Path))
		{
			return false;
		}
		const UClass* DodgeClass = Fixture.FindAbilityClass(DodgeClassName);
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: the player has %s"), *Path, DodgeClassName), DodgeClass))
		{
			return false;
		}
		Fixture.Run({
			PressAt(0, InputTag),
			AtFrame(ExitFrame, [DodgeClass, Exit](FFixture& Running)
			{
				Running.Test->TestTrue(FString::Printf(TEXT("%s: State.IFrames is open before the dodge ends"), *Running.Path), Running.Has(BFGameplayTags::State_IFrames));
				switch (Exit)
				{
				case EIFramesExit::HitReaction:
					Running.SendEvent(BFGameplayTags::Event_Damaged);
					break;
				case EIFramesExit::Cancel:
					if (const FGameplayAbilitySpec* Spec = Running.FindSpec(DodgeClass))
					{
						Running.ASC->CancelAbilityHandle(Spec->Handle);
					}
					break;
				case EIFramesExit::MontageStop:
					if (UAnimInstance* AnimInstance = Running.GetAnimInstance())
					{
						AnimInstance->Montage_Stop(0.f, AnimInstance->GetCurrentActiveMontage());
					}
					break;
				}
				Running.ExpectDodgeWindowsClosed(DodgeClass, TEXT("right after it ends"));
			}),
			AtFrame(ExitFrame + 1, [DodgeClass](FFixture& Running) { Running.ExpectDodgeWindowsClosed(DodgeClass, TEXT("on the frame after it ends")); }),
		});
		Fixture.Finish(1);
		return true;
	}

	int32 FramesIn(float Seconds, float StepSeconds)
	{
		return FMath::RoundToInt(Seconds / StepSeconds);
	}

	bool RunFlaskPlayback(FAutomationTestBase& Test, const FString& Path, float StepSeconds, TFunction<TArray<FStep>(float)> MakeSteps, int32 MinEndedAbilities, float MinSeconds)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(Test, Path) || !Fixture.StartFlaskProbe(StepSeconds))
		{
			return false;
		}
		Fixture.Run(MakeSteps(StepSeconds), FramesIn(MinSeconds, StepSeconds));
		Fixture.Finish(MinEndedAbilities);
		return true;
	}

	bool RunPath(FAutomationTestBase& Test, const FString& Path, TArray<FStep> Steps, int32 MinEndedAbilities, int32 MinFrames = 0)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(Test, Path))
		{
			return false;
		}
		Fixture.Run(MoveTemp(Steps), MinFrames);
		Fixture.Finish(MinEndedAbilities);
		return true;
	}
}

using namespace BFMontageWindowLifecycleTestData;

#define BF_MONTAGE_WINDOW_PATH_TEST(TestClass, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, "BossFight.MontageWindows.Lifecycle." Name, \
		EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowAttackRollTest, "AttackToRoll")
bool FBFWindowAttackRollTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("attack_roll"), {
		PressAt(0, BFGameplayTags::InputTag_Attack_Light),
		PressAt(20, BFGameplayTags::InputTag_Dodge_DodgeRoll),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowAttackChainTest, "AttackChain")
bool FBFWindowAttackChainTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("attack_attack_attack"), {
		PressAt(0, BFGameplayTags::InputTag_Attack_Light),
		PressAt(20, BFGameplayTags::InputTag_Attack_Light),
		PressAt(55, BFGameplayTags::InputTag_Attack_Light),
	}, 1);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowAttackGuardTest, "AttackToGuard")
bool FBFWindowAttackGuardTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("attack_guard"), {
		PressAt(0, BFGameplayTags::InputTag_Attack_Light),
		WhenTag(BFGameplayTags::State_CancelWindow_Guard, [](FFixture& Fixture) { Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard); }),
		ReleaseAt(90, BFGameplayTags::InputTag_Guard),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowAttackHitTest, "AttackToHit")
bool FBFWindowAttackHitTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("attack_hit"), {
		PressAt(0, BFGameplayTags::InputTag_Attack_Light),
		HitAt(18),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowRollRollTest, "RollToRoll")
bool FBFWindowRollRollTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("roll_roll"), {
		PressAt(0, BFGameplayTags::InputTag_Dodge_DodgeRoll),
		PressAt(20, BFGameplayTags::InputTag_Dodge_DodgeRoll),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowRollHitTest, "RollToHit")
bool FBFWindowRollHitTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("roll_hit"), {
		PressAt(0, BFGameplayTags::InputTag_Dodge_DodgeRoll),
		HitAt(39),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowHitRollTest, "HitToRoll")
bool FBFWindowHitRollTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("hit_roll"), {
		HitAt(0),
		PressAt(20, BFGameplayTags::InputTag_Dodge_DodgeRoll),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowHitToGuardTest, "HitToGuard")
bool FBFWindowHitToGuardTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("hit_guard"), {
		HitAt(0),
		WhenTag(BFGameplayTags::State_CancelWindow_Guard, [](FFixture& Fixture) { Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard); }),
		ReleaseAt(90, BFGameplayTags::InputTag_Guard),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowHitHitTest, "HitToHit")
bool FBFWindowHitHitTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("hit_hit"), {
		HitAt(0),
		HitAt(40),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowGuardHitTest, "GuardToGuardHit")
bool FBFWindowGuardHitTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("guard_guardhit"), {
		HoldAt(0, BFGameplayTags::InputTag_Guard),
		EventAt(10, BFGameplayTags::Event_GuardHit),
		ReleaseAt(70, BFGameplayTags::InputTag_Guard),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowGuardBreakRollTest, "GuardBreakToRoll")
bool FBFWindowGuardBreakRollTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("guardbreak_roll"), {
		HoldAt(0, BFGameplayTags::InputTag_Guard),
		EventAt(10, BFGameplayTags::Event_GuardBreak),
		ReleaseAt(11, BFGameplayTags::InputTag_Guard),
		WhenTag(BFGameplayTags::State_CancelWindow_Dodge, [](FFixture& Fixture) { Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll); }),
	}, 3);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowBackstepAttackTest, "BackstepToAttack")
bool FBFWindowBackstepAttackTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("backstep_attack"), {
		PressAt(0, BFGameplayTags::InputTag_Dodge_Backstep),
		PressAt(20, BFGameplayTags::InputTag_Attack_Light),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFlaskFullTest, "FlaskFull")
bool FBFWindowFlaskFullTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("flask_full"), {
		PressAt(0, BFGameplayTags::InputTag_Flask),
	}, 1);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFlaskAttackTest, "FlaskToAttack")
bool FBFWindowFlaskAttackTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("flask_attack"), {
		PressAt(0, BFGameplayTags::InputTag_Flask),
		PressAt(85, BFGameplayTags::InputTag_Attack_Light),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFlaskGuardTest, "FlaskToGuard")
bool FBFWindowFlaskGuardTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("flask_guard"), {
		PressAt(0, BFGameplayTags::InputTag_Flask),
		WhenTag(BFGameplayTags::State_CancelWindow_Guard, [](FFixture& Fixture) { Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard); }),
		ReleaseAt(150, BFGameplayTags::InputTag_Guard),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFlaskMoveTest, "FlaskToMove")
bool FBFWindowFlaskMoveTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("flask_move"), {
		PressAt(0, BFGameplayTags::InputTag_Flask),
		MoveAt(20, FVector2D(0.f, 1.f)),
		MoveAt(160, FVector2D::ZeroVector),
	}, 1);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFlaskRollTest, "FlaskToRoll")
bool FBFWindowFlaskRollTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("flask_roll"), {
		PressAt(0, BFGameplayTags::InputTag_Flask),
		PressAt(64, BFGameplayTags::InputTag_Dodge_DodgeRoll),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFlaskHitTest, "FlaskToHit")
bool FBFWindowFlaskHitTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("flask_hit"), {
		PressAt(0, BFGameplayTags::InputTag_Flask),
		HitAt(48),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFlaskChainTest, "FlaskChainTwice")
bool FBFWindowFlaskChainTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("flask_chain_chain"), {
		PressAt(0, BFGameplayTags::InputTag_Flask),
		PressAt(60, BFGameplayTags::InputTag_Flask),
		PressAt(120, BFGameplayTags::InputTag_Flask),
	}, 1);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowAttackDeathTest, "AttackToDeath")
bool FBFWindowAttackDeathTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("attack_death"), {
		PressAt(0, BFGameplayTags::InputTag_Attack_Light),
		HitAt(18, true),
		RespawnAfterDeath(),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowRollDeathTest, "RollToDeath")
bool FBFWindowRollDeathTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("roll_death"), {
		PressAt(0, BFGameplayTags::InputTag_Dodge_DodgeRoll),
		HitAt(30, true),
		RespawnAfterDeath(),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowHitDeathTest, "HitToDeath")
bool FBFWindowHitDeathTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("hit_death"), {
		HitAt(0),
		HitAt(28, true),
		RespawnAfterDeath(),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFlaskDeathTest, "FlaskToDeath")
bool FBFWindowFlaskDeathTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("flask_death"), {
		PressAt(0, BFGameplayTags::InputTag_Flask),
		HitAt(36, true),
		RespawnAfterDeath(),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowGuardBreakDeathTest, "GuardBreakToDeath")
bool FBFWindowGuardBreakDeathTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("guardbreak_death"), {
		HoldAt(0, BFGameplayTags::InputTag_Guard),
		EventAt(10, BFGameplayTags::Event_GuardBreak),
		ReleaseAt(11, BFGameplayTags::InputTag_Guard),
		LethalHitWhen(TEXT("the Guard Break dodge cancel window is open"), [](const FFixture& Fixture)
		{
			return Fixture.Has(BFGameplayTags::State_GuardBreak) && Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge);
		}),
		RespawnAfterDeath(),
	}, 3);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowBackstepDeathTest, "BackstepToDeath")
bool FBFWindowBackstepDeathTest::RunTest(const FString& Parameters)
{
	// The hit lands after the I-Frames close, like RollToDeath, since a hit inside the I-Frames deals no damage.
	return RunPath(*this, TEXT("backstep_death"), {
		PressAt(0, BFGameplayTags::InputTag_Dodge_Backstep),
		LethalHitWhen(TEXT("the backstep has a window open outside its I-Frames"), [](const FFixture& Fixture)
		{
			return Fixture.Has(BFGameplayTags::State_Dodge) && !Fixture.Has(BFGameplayTags::State_IFrames) && Fixture.ASC->GetOpenMontageWindowsForTest().Num() > 0;
		}),
		RespawnAfterDeath(),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowGuardHitDeathTest, "GuardHitToDeath")
bool FBFWindowGuardHitDeathTest::RunTest(const FString& Parameters)
{
	// The guard hit montages have no window notifies. The path still checks that nothing is left once the death ends it.
	// The hit comes from behind so the guard does not take it.
	return RunPath(*this, TEXT("guardhit_death"), {
		HoldAt(0, BFGameplayTags::InputTag_Guard),
		EventAt(10, BFGameplayTags::Event_GuardHit),
		LethalHitWhen(TEXT("the guard hit is playing"), [](const FFixture& Fixture) { return Fixture.Has(BFGameplayTags::State_GuardHit); }, -FromFront),
		ReleaseAt(120, BFGameplayTags::InputTag_Guard),
		RespawnAfterDeath(),
	}, 3);
}

#define BF_MONTAGE_WINDOW_IFRAMES_TEST(TestClass, Name, DodgeClassName, InputTag, ExitFrame, Exit) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, "BossFight.MontageWindows.IFrames." Name, \
		EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter) \
	bool TestClass::RunTest(const FString& Parameters) \
	{ \
		return RunIFramesExit(*this, TEXT(Name), TEXT(DodgeClassName), InputTag, ExitFrame, Exit); \
	}

// I-Frames last 26 frames on the roll and 16 on the backstep, so these frames are inside them.
BF_MONTAGE_WINDOW_IFRAMES_TEST(FBFIFramesRollHitReactionTest, "RollCancelledByHitReaction", "GA_Player_DodgeRoll_C", BFGameplayTags::InputTag_Dodge_DodgeRoll, 8, EIFramesExit::HitReaction)
BF_MONTAGE_WINDOW_IFRAMES_TEST(FBFIFramesRollCancelTest, "RollCancelled", "GA_Player_DodgeRoll_C", BFGameplayTags::InputTag_Dodge_DodgeRoll, 8, EIFramesExit::Cancel)
BF_MONTAGE_WINDOW_IFRAMES_TEST(FBFIFramesRollMontageStopTest, "RollEndedByMontageStop", "GA_Player_DodgeRoll_C", BFGameplayTags::InputTag_Dodge_DodgeRoll, 8, EIFramesExit::MontageStop)
BF_MONTAGE_WINDOW_IFRAMES_TEST(FBFIFramesBackstepHitReactionTest, "BackstepCancelledByHitReaction", "GA_Player_Backstep_C", BFGameplayTags::InputTag_Dodge_Backstep, 6, EIFramesExit::HitReaction)
BF_MONTAGE_WINDOW_IFRAMES_TEST(FBFIFramesBackstepCancelTest, "BackstepCancelled", "GA_Player_Backstep_C", BFGameplayTags::InputTag_Dodge_Backstep, 6, EIFramesExit::Cancel)
BF_MONTAGE_WINDOW_IFRAMES_TEST(FBFIFramesBackstepMontageStopTest, "BackstepEndedByMontageStop", "GA_Player_Backstep_C", BFGameplayTags::InputTag_Dodge_Backstep, 6, EIFramesExit::MontageStop)

#define BF_FLASK_PLAYBACK_TEST(TestClass, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, "BossFight.MontageWindows.FlaskPlayback." Name, \
		EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFMontageWindowLifecycleTestData
{
	TArray<FStep> FlaskChainTwiceSteps(float Step, bool bWalking)
	{
		TArray<FStep> Steps = { PressAt(0, BFGameplayTags::InputTag_Flask), PressAt(FramesIn(1.f, Step), BFGameplayTags::InputTag_Flask),
			PressAt(FramesIn(2.f, Step), BFGameplayTags::InputTag_Flask) };
		if (bWalking)
		{
			Steps.Insert(MoveAt(0, FVector2D(0.f, 1.f)), 1);
			Steps.Add(MoveAt(FramesIn(5.f, Step), FVector2D::ZeroVector));
		}
		return Steps;
	}

	bool RunFlaskPress(FAutomationTestBase& Test, const FString& Path, float PressSeconds)
	{
		return RunFlaskPlayback(Test, Path, TickSeconds, [PressSeconds](float Step) -> TArray<FStep>
		{
			return { PressAt(0, BFGameplayTags::InputTag_Flask), PressAt(FramesIn(PressSeconds, Step), BFGameplayTags::InputTag_Flask) };
		}, 1, 6.f);
	}
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackFullTest, "Full")
bool FBFFlaskPlaybackFullTest::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_full"), TickSeconds, [](float) -> TArray<FStep> { return { PressAt(0, BFGameplayTags::InputTag_Flask) }; }, 1, 3.6f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackChainTest, "ChainTwice")
bool FBFFlaskPlaybackChainTest::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_chain_stand"), TickSeconds, [](float Step) { return FlaskChainTwiceSteps(Step, false); }, 1, 5.f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackChainWalkingTest, "ChainTwiceWalking")
bool FBFFlaskPlaybackChainWalkingTest::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_chain_walk"), TickSeconds, [](float Step) { return FlaskChainTwiceSteps(Step, true); }, 1, 5.f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackChain10Test, "ChainTwiceAt10Fps")
bool FBFFlaskPlaybackChain10Test::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_chain_fps10_stand"), 0.1f, [](float Step) { return FlaskChainTwiceSteps(Step, false); }, 1, 5.f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackChain10WalkingTest, "ChainTwiceWalkingAt10Fps")
bool FBFFlaskPlaybackChain10WalkingTest::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_chain_fps10_walk"), 0.1f, [](float Step) { return FlaskChainTwiceSteps(Step, true); }, 1, 5.f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackChain4Test, "ChainTwiceAt4Fps")
bool FBFFlaskPlaybackChain4Test::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_chain_fps4_stand"), 0.25f, [](float Step) { return FlaskChainTwiceSteps(Step, false); }, 1, 5.f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackPress057Test, "PressAt0.57")
bool FBFFlaskPlaybackPress057Test::RunTest(const FString& Parameters) { return RunFlaskPress(*this, TEXT("flask_press_0.57"), 0.57f); }

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackPress160Test, "PressAt1.60")
bool FBFFlaskPlaybackPress160Test::RunTest(const FString& Parameters) { return RunFlaskPress(*this, TEXT("flask_press_1.60"), 1.60f); }

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackPress164Test, "PressAt1.64")
bool FBFFlaskPlaybackPress164Test::RunTest(const FString& Parameters) { return RunFlaskPress(*this, TEXT("flask_press_1.64"), 1.64f); }

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackPress166Test, "PressAt1.66")
bool FBFFlaskPlaybackPress166Test::RunTest(const FString& Parameters) { return RunFlaskPress(*this, TEXT("flask_press_1.66"), 1.66f); }

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackPress168Test, "PressAt1.68")
bool FBFFlaskPlaybackPress168Test::RunTest(const FString& Parameters) { return RunFlaskPress(*this, TEXT("flask_press_1.68"), 1.68f); }

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackPress172Test, "PressAt1.72")
bool FBFFlaskPlaybackPress172Test::RunTest(const FString& Parameters) { return RunFlaskPress(*this, TEXT("flask_press_1.72"), 1.72f); }

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackPress190Test, "PressAt1.90")
bool FBFFlaskPlaybackPress190Test::RunTest(const FString& Parameters) { return RunFlaskPress(*this, TEXT("flask_press_1.90"), 1.90f); }

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackAttackTest, "CancelledByAttack")
bool FBFFlaskPlaybackAttackTest::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_cancel_attack"), TickSeconds, [](float) -> TArray<FStep>
	{
		return { PressAt(0, BFGameplayTags::InputTag_Flask), PressAt(85, BFGameplayTags::InputTag_Attack_Light) };
	}, 2, 3.4f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackGuardTest, "CancelledByGuard")
bool FBFFlaskPlaybackGuardTest::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_cancel_guard"), TickSeconds, [](float) -> TArray<FStep>
	{
		return { PressAt(0, BFGameplayTags::InputTag_Flask),
			WhenTag(BFGameplayTags::State_CancelWindow_Guard, [](FFixture& Fixture) { Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard); }),
			ReleaseAt(150, BFGameplayTags::InputTag_Guard) };
	}, 2, 3.4f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackMoveTest, "CancelledByMove")
bool FBFFlaskPlaybackMoveTest::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_cancel_move"), TickSeconds, [](float) -> TArray<FStep>
	{
		return { PressAt(0, BFGameplayTags::InputTag_Flask), MoveAt(20, FVector2D(0.f, 1.f)), MoveAt(160, FVector2D::ZeroVector) };
	}, 1, 3.4f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackRollTest, "CancelledByRoll")
bool FBFFlaskPlaybackRollTest::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_cancel_roll"), TickSeconds, [](float) -> TArray<FStep>
	{
		return { PressAt(0, BFGameplayTags::InputTag_Flask), PressAt(64, BFGameplayTags::InputTag_Dodge_DodgeRoll) };
	}, 2, 3.4f);
}

BF_FLASK_PLAYBACK_TEST(FBFFlaskPlaybackHitTest, "CancelledByHit")
bool FBFFlaskPlaybackHitTest::RunTest(const FString& Parameters)
{
	return RunFlaskPlayback(*this, TEXT("flask_cancel_hit"), TickSeconds, [](float) -> TArray<FStep>
	{
		return { PressAt(0, BFGameplayTags::InputTag_Flask), HitAt(48) };
	}, 2, 3.4f);
}

// Hit grades (2026-12-09 spec). These paths use the fixture above, so they live at the end of this file instead of a moved fixture header.
namespace BFMontageWindowLifecycleTestData
{
	const TCHAR* HitReactionAbilityClassPath = TEXT("/Game/_BossFight/Player/Abilities/GA_Player_HitReaction.GA_Player_HitReaction_C");
	const TCHAR* HitReactionClassName = TEXT("GA_Player_HitReaction_C");
	const TCHAR* FlaskClassName = TEXT("GA_Player_Flask_C");
	constexpr float GradeWindowTolerance = 0.002f;
	constexpr float GradeFrameTolerance = TickSeconds + 0.002f;
	constexpr float GradeBlendOutSeconds = 0.2f;

	struct FGradeCase
	{
		EBFHitGrade Grade;
		EBFHitDirection Direction;
		FVector From;
		const TCHAR* Montage;
		float Length;
		float GetupStartSeconds;
		float DodgeSeconds;
	};

	// Fall clip + 0.3 s lying + getup clip. The dodge opens at the getup dodge time (Getup_01 1.033 s, Getup_02 1.683 s) after the getup starts.
	const TArray<FGradeCase>& GetGradeCases()
	{
		static const TArray<FGradeCase> Cases = {
			{ EBFHitGrade::SmallBlow, EBFHitDirection::Front, FVector(1.f, 0.f, 0.f), TEXT("AM_Player_SmallBlow"), 3.1333f, 1.3f, 2.333f },
			{ EBFHitGrade::LargeBlow, EBFHitDirection::Front, FVector(1.f, 0.f, 0.f), TEXT("AM_Player_LargeBlow_F"), 3.7f, 1.7f, 3.383f },
			{ EBFHitGrade::LargeBlow, EBFHitDirection::Back, FVector(-1.f, 0.f, 0.f), TEXT("AM_Player_LargeBlow_B"), 3.7f, 1.7f, 3.383f },
			{ EBFHitGrade::LargeBlow, EBFHitDirection::Left, FVector(0.f, -1.f, 0.f), TEXT("AM_Player_LargeBlow_L"), 3.7f, 1.7f, 3.383f },
			{ EBFHitGrade::LargeBlow, EBFHitDirection::Right, FVector(0.f, 1.f, 0.f), TEXT("AM_Player_LargeBlow_R"), 3.7f, 1.7f, 3.383f },
			{ EBFHitGrade::Faceplant, EBFHitDirection::Front, FVector(1.f, 0.f, 0.f), TEXT("AM_Player_Faceplant"), 3.3f, 1.3f, 2.983f },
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

	bool TickUntil(FFixture& Fixture, TFunction<bool(const FFixture&)> Condition, int32 MaxFrames = MaxTailFrames)
	{
		for (int32 Count = 0; Count < MaxFrames; ++Count)
		{
			if (Condition(Fixture))
			{
				return true;
			}
			Fixture.Tick();
		}
		return Condition(Fixture);
	}

	bool RunGradePath(FAutomationTestBase& Test, const FString& Path, EBFHitGrade Grade, TArray<FStep> Steps, int32 MinEndedAbilities)
	{
		FFixture Fixture;
		if (!SpawnGraded(Fixture, Test, Path, Grade))
		{
			return false;
		}
		Fixture.Run(MoveTemp(Steps));
		Fixture.Finish(MinEndedAbilities);
		return true;
	}

	bool RunSmallBlowIFramesExit(FAutomationTestBase& Test, const FString& Path, int32 ExitFrame, EIFramesExit Exit)
	{
		FFixture Fixture;
		if (!SpawnGraded(Fixture, Test, Path, EBFHitGrade::SmallBlow))
		{
			return false;
		}
		const UClass* HitReactionClass = Fixture.FindAbilityClass(HitReactionClassName);
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: the player has %s"), *Path, HitReactionClassName), HitReactionClass))
		{
			return false;
		}
		const auto ExpectClosed = [HitReactionClass](const FFixture& Running, const TCHAR* When)
		{
			const FGameplayAbilitySpec* Spec = Running.FindSpec(HitReactionClass);
			Running.Test->TestFalse(FString::Printf(TEXT("%s: the small blow is over %s"), *Running.Path, When), Spec && Spec->IsActive());
			Running.Test->TestEqual(FString::Printf(TEXT("%s: State.IFrames is closed %s"), *Running.Path, When), Running.ASC->GetTagCount(BFGameplayTags::State_IFrames), 0);
			Running.Test->TestEqual(FString::Printf(TEXT("%s: no window of the small blow montage instance is left %s"), *Running.Path, When), Running.CountOwnWindows(HitReactionClass), 0);
		};
		Fixture.Run({
			HitAt(0),
			AtFrame(ExitFrame, [HitReactionClass, Exit, ExpectClosed](FFixture& Running)
			{
				Running.Test->TestTrue(FString::Printf(TEXT("%s: State.IFrames is open before the small blow ends"), *Running.Path), Running.Has(BFGameplayTags::State_IFrames));
				const UAnimMontage* Montage = ActiveMontage(Running);
				Running.Test->TestTrue(FString::Printf(TEXT("%s: the small blow montage plays"), *Running.Path), Montage && Montage->GetName() == TEXT("AM_Player_SmallBlow"));
				if (Exit == EIFramesExit::Cancel)
				{
					if (const FGameplayAbilitySpec* Spec = Running.FindSpec(HitReactionClass))
					{
						Running.ASC->CancelAbilityHandle(Spec->Handle);
					}
				}
				else if (UAnimInstance* AnimInstance = Running.GetAnimInstance())
				{
					AnimInstance->Montage_Stop(0.f, AnimInstance->GetCurrentActiveMontage());
				}
				ExpectClosed(Running, TEXT("right after it ends"));
			}),
			AtFrame(ExitFrame + 1, [ExpectClosed](FFixture& Running) { ExpectClosed(Running, TEXT("on the frame after it ends")); }),
		});
		Fixture.Finish(1);
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeDataTest, "BossFight.HitGrades.Data", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFHitGradeDataTest::RunTest(const FString& Parameters)
{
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
		TestEqual(FString::Printf(TEXT("%s is %.4f s long"), *Name, Case.Length), Montage->GetPlayLength(), Case.Length, GradeWindowTolerance);
		TestEqual(FString::Printf(TEXT("%s blends in over 0 s"), *Name), Montage->BlendIn.GetBlendTime(), 0.f);
		TestEqual(FString::Printf(TEXT("%s has one slot track"), *Name), Montage->SlotAnimTracks.Num(), 1);
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = BFTestMontageWindows::ReadGrantTagWindows(*Montage);
		const auto Expect = [this, &Windows, &Name](const FGameplayTag& Tag, float Start, float End)
		{
			const TArray<FBFTestMontageWindow>* Found = Windows.Find(Tag);
			if (TestTrue(FString::Printf(TEXT("%s has one %s window"), *Name, *Tag.ToString()), Found && Found->Num() == 1))
			{
				TestEqual(FString::Printf(TEXT("%s %s starts at %.3f"), *Name, *Tag.ToString(), Start), (*Found)[0].Start, Start, GradeWindowTolerance);
				TestEqual(FString::Printf(TEXT("%s %s ends at %.3f"), *Name, *Tag.ToString(), End), (*Found)[0].End, End, GradeWindowTolerance);
			}
		};
		Expect(BFGameplayTags::State_IFrames, 0.f, Case.DodgeSeconds);
		Expect(BFGameplayTags::State_CancelWindow_Dodge, Case.DodgeSeconds, Case.Length);
		Expect(BFGameplayTags::State_InputWindow_Dodge, Case.GetupStartSeconds, Case.DodgeSeconds);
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
	TArray<FGradeCase> Cases = GetGradeCases();
	Cases.Add({ EBFHitGrade::Stagger, EBFHitDirection::Front, FVector(1.f, 0.f, 0.f), TEXT("AM_Player_HitReact_F"), 0.f, 0.f, 0.f });
	Cases.Add({ EBFHitGrade::Stagger, EBFHitDirection::Left, FVector(0.f, -1.f, 0.f), TEXT("AM_Player_HitReact_L"), 0.f, 0.f, 0.f });
	for (const FGradeCase& Case : Cases)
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
		Fixture.Run({}, Fixture.Frame);
		Fixture.Finish(1);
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
		Fixture.Run({}, Fixture.Frame);
		Fixture.Finish(1);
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
		int32 FirstDodgeFrame = INDEX_NONE;
		int32 FirstOffFrame = INDEX_NONE;
		int32 MissingFrames = 0;
		int32 ReopenedFrames = 0;
		bool bDodgeOpenWhenOff = false;
		float DodgePosition = -1.f;
		float PreviousPosition = 0.f;
		while (Fixture.Has(BFGameplayTags::State_HitReact) && Fixture.Frame < MaxTailFrames)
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
			TestTrue(FString::Printf(TEXT("%s: the dodge opens at %.3f s of the montage"), *Path, Case.DodgeSeconds),
				DodgePosition >= Case.DodgeSeconds - GradeWindowTolerance && DodgePosition <= Case.DodgeSeconds + GradeFrameTolerance);
			TestEqual(FString::Printf(TEXT("%s: State.IFrames drops exactly in the frame after the dodge opens (dodge %d, off %d)"), *Path, FirstDodgeFrame, FirstOffFrame),
				FirstOffFrame, FirstDodgeFrame + 1);
		}
		TestTrue(FString::Printf(TEXT("%s: the dodge window is open in the frame State.IFrames drops"), *Path), bDodgeOpenWhenOff);
		TestEqual(FString::Printf(TEXT("%s: State.IFrames stays off after it drops"), *Path), ReopenedFrames, 0);
		Fixture.Run({}, Fixture.Frame);
		Fixture.Finish(1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeHitWhileDownTest, "BossFight.HitGrades.HitWhileDown", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFHitGradeHitWhileDownTest::RunTest(const FString& Parameters)
{
	for (const FGradeCase& Case : GetGradeShapeCases())
	{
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
		const float GetupStart = Case.GetupStartSeconds;
		const float LyingSeconds = GetupStart - 0.15f;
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
		Fixture.Run({}, Fixture.Frame);
		Fixture.Finish(2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitGradeRollOpensTest, "BossFight.HitGrades.RollOpens", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFHitGradeRollOpensTest::RunTest(const FString& Parameters)
{
	TArray<TPair<FGradeCase, FGameplayTag>> Rolls;
	for (const FGradeCase& Case : GetGradeShapeCases())
	{
		Rolls.Add({ Case, BFGameplayTags::InputTag_Dodge_DodgeRoll });
	}
	Rolls.Add({ GetGradeCases()[0], BFGameplayTags::InputTag_Dodge_Backstep });
	for (const TPair<FGradeCase, FGameplayTag>& Roll : Rolls)
	{
		const FGradeCase& Case = Roll.Key;
		const FString Path = FString::Printf(TEXT("roll_opens_%s_%s"), *GradeCaseName(Case), *Roll.Value.ToString());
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
		const float PressPosition = MontagePosition(Fixture, Montage);
		TestTrue(FString::Printf(TEXT("%s: the press comes after the getup starts (%.4f)"), *Path, PressPosition), PressPosition >= Case.GetupStartSeconds - GradeWindowTolerance);
		PressInFrame(Fixture, Roll.Value);
		TestFalse(FString::Printf(TEXT("%s: the dodge does not start before its window"), *Path), Fixture.Has(BFGameplayTags::State_Dodge));
		// The buffered dodge starts in the pre-physics part of a tick, before the mesh advances the montage. So the montage
		// position when it starts is the one read before that tick, and the tick before ends one frame earlier. AC7 passes when
		// the dodge time lies between those two positions.
		float EarlierPosition = MontagePosition(Fixture, Montage);
		float StartPosition = EarlierPosition;
		while (!Fixture.Has(BFGameplayTags::State_Dodge) && Fixture.Has(BFGameplayTags::State_HitReact) && Fixture.Frame < MaxTailFrames)
		{
			EarlierPosition = StartPosition;
			StartPosition = MontagePosition(Fixture, Montage);
			Fixture.Tick();
		}
		AddInfo(FString::Printf(TEXT("%s: the dodge starts at montage position %.4f; the tick before ends at %.4f"), *Path, StartPosition, EarlierPosition));
		if (TestTrue(FString::Printf(TEXT("%s: the buffered dodge starts"), *Path), Fixture.Has(BFGameplayTags::State_Dodge)))
		{
			TestTrue(FString::Printf(TEXT("%s: the dodge does not start before %.3f s of the montage (%.4f)"), *Path, Case.DodgeSeconds, StartPosition),
				StartPosition >= Case.DodgeSeconds - GradeWindowTolerance);
			TestTrue(FString::Printf(TEXT("%s: the dodge starts in the first tick after %.3f s of the montage (%.4f, %.4f)"), *Path, Case.DodgeSeconds, EarlierPosition, StartPosition),
				EarlierPosition <= Case.DodgeSeconds + GradeWindowTolerance && StartPosition - EarlierPosition <= GradeFrameTolerance);
			TestFalse(FString::Printf(TEXT("%s: the dodge ends the hit reaction"), *Path), Fixture.Has(BFGameplayTags::State_HitReact));
		}
		Fixture.Run({}, Fixture.Frame);
		Fixture.Finish(2);
	}

	// Attack, guard, Flask and move wait for the montage to end.
	for (const FGradeCase& Case : GetGradeShapeCases())
	{
		const FString Path = FString::Printf(TEXT("others_wait_%s"), *GradeCaseName(Case));
		FFixture Fixture;
		if (!SpawnGraded(Fixture, *this, Path, Case.Grade))
		{
			return false;
		}
		HitInFrame(Fixture, Case.From);
		const UAnimMontage* Montage = ActiveMontage(Fixture);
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
		while (Fixture.Has(BFGameplayTags::State_HitReact) && Fixture.Frame < MaxTailFrames)
		{
			LastPosition = FMath::Max(LastPosition, MontagePosition(Fixture, Montage));
			Fixture.Tick();
		}
		Fixture.Player->ApplyMoveInput(FVector2D::ZeroVector);
		TestTrue(FString::Printf(TEXT("%s: move input does not end the montage early (last position %.4f of %.4f)"), *Path, LastPosition, Case.Length),
			LastPosition >= Case.Length - GradeBlendOutSeconds - 2.f * TickSeconds);
		Fixture.Tick();
		Fixture.ASC->ClearInputBuffer();
		PressInFrame(Fixture, BFGameplayTags::InputTag_Attack_Light);
		TestTrue(FString::Printf(TEXT("%s: an attack starts after the montage ends"), *Path), Fixture.Has(BFGameplayTags::State_Attack));
		Fixture.Run({}, Fixture.Frame);
		Fixture.Finish(2);
	}
	return true;
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowSmallBlowFullTest, "SmallBlowFull")
bool FBFWindowSmallBlowFullTest::RunTest(const FString& Parameters)
{
	return RunGradePath(*this, TEXT("smallblow_full"), EBFHitGrade::SmallBlow, { HitAt(0) }, 1);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowSmallBlowRollTest, "SmallBlowToRoll")
bool FBFWindowSmallBlowRollTest::RunTest(const FString& Parameters)
{
	return RunGradePath(*this, TEXT("smallblow_roll"), EBFHitGrade::SmallBlow, {
		HitAt(0),
		WhenTag(BFGameplayTags::State_CancelWindow_Dodge, [](FFixture& Fixture) { Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll); }),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowSmallBlowDeathTest, "SmallBlowToDeath")
bool FBFWindowSmallBlowDeathTest::RunTest(const FString& Parameters)
{
	// A hit inside the I-Frames deals no damage, so the lethal hit lands once the getup dodge window is open.
	return RunGradePath(*this, TEXT("smallblow_death"), EBFHitGrade::SmallBlow, {
		HitAt(0),
		LethalHitWhen(TEXT("the getup dodge window is open"), [](const FFixture& Fixture)
		{
			return Fixture.Has(BFGameplayTags::State_HitReact) && Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge) && !Fixture.Has(BFGameplayTags::State_IFrames);
		}),
		RespawnAfterDeath(),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowSmallBlowHitTest, "SmallBlowHitWhileGettingUp")
bool FBFWindowSmallBlowHitTest::RunTest(const FString& Parameters)
{
	return RunGradePath(*this, TEXT("smallblow_hit_getup"), EBFHitGrade::SmallBlow, {
		HitAt(0),
		{ [](const FFixture& Fixture) { return Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge) && !Fixture.Has(BFGameplayTags::State_IFrames); }, nullptr,
			[](FFixture& Fixture) { Fixture.FireFrom(*Fixture.Attacker, FromFront); } },
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowLargeBlowFullTest, "LargeBlowFull")
bool FBFWindowLargeBlowFullTest::RunTest(const FString& Parameters)
{
	return RunGradePath(*this, TEXT("largeblow_full"), EBFHitGrade::LargeBlow, { HitAt(0) }, 1);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFaceplantFullTest, "FaceplantFull")
bool FBFWindowFaceplantFullTest::RunTest(const FString& Parameters)
{
	return RunGradePath(*this, TEXT("faceplant_full"), EBFHitGrade::Faceplant, { HitAt(0) }, 1);
}

// Frame 30 is inside the small blow I-Frames (0 to 2.333 s of the montage).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIFramesSmallBlowCancelTest, "BossFight.MontageWindows.IFrames.SmallBlowCancelled",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFIFramesSmallBlowCancelTest::RunTest(const FString& Parameters)
{
	return RunSmallBlowIFramesExit(*this, TEXT("SmallBlowCancelled"), 30, EIFramesExit::Cancel);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIFramesSmallBlowMontageStopTest, "BossFight.MontageWindows.IFrames.SmallBlowEndedByMontageStop",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFIFramesSmallBlowMontageStopTest::RunTest(const FString& Parameters)
{
	return RunSmallBlowIFramesExit(*this, TEXT("SmallBlowEndedByMontageStop"), 30, EIFramesExit::MontageStop);
}

namespace BFMontageWindowLifecycleTestData
{
	constexpr float FollowUpStartTolerance = 0.03f;
	constexpr float LockOnTargetDistance = 1500.f;
	constexpr float LockOnRollOffsetDegrees = 30.f;
	constexpr float MoveReleaseSeconds = 0.5f;
	constexpr float YawTolerance = 0.01f;

	struct FAction
	{
		FGameplayTag InputTag;
		FGameplayTag StateTag;
	};

	enum class EPressTime : uint8
	{
		AfterStart,
		BeforeMontageEnd,
	};

	struct FFollowUpCase
	{
		const TCHAR* Name;
		FAction First;
		FAction Next;
		EPressTime PressTime;
		float PressSeconds;
		// Set: the press is held and the next action starts here. Unset: the first montage is blending out and the next action starts in the frame of the press.
		TOptional<float> HeldUntilSeconds;
		bool bLockedOn = false;
	};

	const TArray<FFollowUpCase>& GetFollowUpCases()
	{
		static const FAction DodgeRoll = { BFGameplayTags::InputTag_Dodge_DodgeRoll, BFGameplayTags::State_Dodge };
		static const FAction Backstep = { BFGameplayTags::InputTag_Dodge_Backstep, BFGameplayTags::State_Dodge };
		static const FAction LightAttack = { BFGameplayTags::InputTag_Attack_Light, BFGameplayTags::State_Attack };
		static const TArray<FFollowUpCase> Cases = {
			{ TEXT("roll_end_attack"), DodgeRoll, LightAttack, EPressTime::AfterStart, 0.95f, {} },
			{ TEXT("backstep_end_attack"), Backstep, LightAttack, EPressTime::AfterStart, 1.05f, {} },
			{ TEXT("lockon_roll_end_attack"), DodgeRoll, LightAttack, EPressTime::BeforeMontageEnd, 0.13f, {}, true },
			{ TEXT("backstep_held_attack"), Backstep, LightAttack, EPressTime::AfterStart, 0.333f, 0.55f },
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
		while (Fixture.Has(BFGameplayTags::State_Attack) && Fixture.Frame < MaxTailFrames)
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

	bool RunFollowUp(FAutomationTestBase& Test, const FFollowUpCase& Case)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(Test, Case.Name) || (Case.bLockedOn && !LockOnToTarget(Fixture)))
		{
			return false;
		}
		if (Case.bLockedOn)
		{
			const float Offset = FMath::DegreesToRadians(LockOnRollOffsetDegrees);
			Fixture.Player->ApplyMoveInput(FVector2D(FMath::Sin(Offset), FMath::Cos(Offset)));
		}
		const float RollYaw = Fixture.Player->GetMoveInputWorldDirection().Rotation().Yaw;

		const int32 FirstFrame = Fixture.Frame;
		PressInFrame(Fixture, Case.First.InputTag);
		const UAnimMontage* FirstMontage = ActiveMontage(Fixture);
		if (!Test.TestTrue(FString::Printf(TEXT("%s: the first action starts"), Case.Name), FirstMontage && Fixture.Has(Case.First.StateTag)))
		{
			return false;
		}
		const int32 FirstInstance = Fixture.GetAnimInstance()->GetActiveInstanceForMontage(FirstMontage)->GetInstanceID();
		const float PressSeconds = Case.PressTime == EPressTime::AfterStart ? Case.PressSeconds : FirstMontage->GetPlayLength() - Case.PressSeconds;
		const int32 PressFrame = FirstFrame + FramesIn(PressSeconds, TickSeconds);
		while (Fixture.Frame < PressFrame)
		{
			if (Fixture.Frame == FirstFrame + FramesIn(MoveReleaseSeconds, TickSeconds))
			{
				Fixture.Player->ApplyMoveInput(FVector2D::ZeroVector);
			}
			Fixture.Tick();
		}

		Test.TestTrue(FString::Printf(TEXT("%s: the first action is still on at the press"), Case.Name), Fixture.Has(Case.First.StateTag));
		if (Case.bLockedOn)
		{
			Test.TestEqual(FString::Printf(TEXT("%s: the roll has turned the body to its direction"), Case.Name), GetYawFrom(Fixture, RollYaw), 0.f, YawTolerance);
		}
		if (!Case.HeldUntilSeconds.IsSet())
		{
			const FAnimMontageInstance* Instance = Fixture.GetAnimInstance()->GetMontageInstanceForID(FirstInstance);
			Test.TestTrue(FString::Printf(TEXT("%s: the first montage is blending out at the press"), Case.Name), Instance && Instance->IsStopped());
		}

		PressInFrame(Fixture, Case.Next.InputTag);
		if (Case.HeldUntilSeconds.IsSet())
		{
			TickUntil(Fixture, [&Case](const FFixture& Running) { return Running.Has(Case.Next.StateTag); });
		}
		if (Test.TestTrue(FString::Printf(TEXT("%s: the next action starts"), Case.Name), Fixture.Has(Case.Next.StateTag)))
		{
			Test.TestFalse(FString::Printf(TEXT("%s: %s is gone in the frame the next action starts"), Case.Name, *Case.First.StateTag.ToString()), Fixture.Has(Case.First.StateTag));
			const float StartSeconds = (Fixture.Frame - 1 - FirstFrame) * TickSeconds;
			Test.AddInfo(FString::Printf(TEXT("%s: pressed at %.3f s, the next action starts at %.3f s"), Case.Name, (PressFrame - FirstFrame) * TickSeconds, StartSeconds));
			if (Case.HeldUntilSeconds.IsSet())
			{
				Test.TestEqual(FString::Printf(TEXT("%s: the held press starts at the cancel window"), Case.Name), StartSeconds, Case.HeldUntilSeconds.GetValue(), FollowUpStartTolerance);
			}
			if (Case.bLockedOn)
			{
				ExpectAttackLeavesRollYaw(Fixture, RollYaw);
			}
		}
		Fixture.Run({}, Fixture.Frame);
		Fixture.Finish(2);
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFollowUpTest, "BossFight.MontageWindows.FollowUp", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBFFollowUpTest::RunTest(const FString& Parameters)
{
	for (const FFollowUpCase& Case : GetFollowUpCases())
	{
		RunFollowUp(*this, Case);
	}
	return true;
}

#undef BF_FLASK_PLAYBACK_TEST

#undef BF_MONTAGE_WINDOW_IFRAMES_TEST
#undef BF_MONTAGE_WINDOW_PATH_TEST

#endif
