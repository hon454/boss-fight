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
#include "Combat/BFWeaponDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Tests/BFTestAttackRules.h"
#include "Tests/BFTestHitSweepActor.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

namespace BFMontageWindowLifecycleTestData
{
	const TCHAR* PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* DamageEffectClassPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");

	constexpr float TickSeconds = 1.f / 60.f;
	constexpr int32 MaxTailFrames = 480;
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
			const FVector Center = Player->GetActorLocation();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
			const FVector AttackerLocation = Center + Direction * BFTestAttackRules::AttackerDistance;
			Shooter.SetActorLocation(AttackerLocation);
			Shooter.SweepStart = Center - Side * BFTestAttackRules::SweepHalfWidth + FVector(0.f, 0.f, BFTestAttackRules::ChestHeight) - AttackerLocation;
			Shooter.SweepEnd = Center + Side * BFTestAttackRules::SweepHalfWidth + FVector(0.f, 0.f, BFTestAttackRules::ChestHeight) - AttackerLocation;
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
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowRollDeathTest, "RollToDeath")
bool FBFWindowRollDeathTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("roll_death"), {
		PressAt(0, BFGameplayTags::InputTag_Dodge_DodgeRoll),
		HitAt(30, true),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowHitDeathTest, "HitToDeath")
bool FBFWindowHitDeathTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("hit_death"), {
		HitAt(0),
		HitAt(28, true),
	}, 2);
}

BF_MONTAGE_WINDOW_PATH_TEST(FBFWindowFlaskDeathTest, "FlaskToDeath")
bool FBFWindowFlaskDeathTest::RunTest(const FString& Parameters)
{
	return RunPath(*this, TEXT("flask_death"), {
		PressAt(0, BFGameplayTags::InputTag_Flask),
		HitAt(36, true),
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

#undef BF_FLASK_PLAYBACK_TEST

#undef BF_MONTAGE_WINDOW_IFRAMES_TEST
#undef BF_MONTAGE_WINDOW_PATH_TEST

#endif
