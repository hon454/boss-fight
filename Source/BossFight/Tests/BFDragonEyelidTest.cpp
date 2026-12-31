#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimMontage.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonEyelidTest, "BossFight.Dragon.Eyes.LidsMatch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonEyelidTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const FName Head = TEXT("Head");
	const FName RightLids[] = { TEXT("Eyelid_Up_r"), TEXT("Eyelid_Dwon_r") };
	const FName LeftLids[] = { TEXT("Eyelid_Up_l"), TEXT("Eyelid_Dwon_l") };
	constexpr float TickSeconds = 1.f / 60.f;
	// The mirrored clips and the sleeping clip hold a lid up to 1.4 cm off its place.
	constexpr double MatchTolerance = 1.5;
	// About half the size of a lid.
	constexpr double LidReach = 6.0;
	// The gap between the lid bones is 14.5 cm when the eye is open and under 2 cm when it is shut.
	constexpr double OpenGap = 13.0;
	constexpr double ShutGap = 3.0;

	// In square centimeters. An eyeball that came through its shut lid by half a centimeter showed up to 5.
	constexpr double MaxShutEyeArea = 0.1;

	struct FLids
	{
		// The farthest a point of a right lid is from the same point of the left lid, seen in a mirror.
		double Mismatch = 0.0;
		double RightGap = 0.0;
		double LeftGap = 0.0;
	};

	FTransform ReferenceInHead(const FReferenceSkeleton& Skeleton, FName Bone)
	{
		FTransform InHead = FTransform::Identity;
		const int32 HeadIndex = Skeleton.FindBoneIndex(Head);
		for (int32 Index = Skeleton.FindBoneIndex(Bone); Index != INDEX_NONE && Index != HeadIndex; Index = Skeleton.GetParentIndex(Index))
		{
			InHead *= Skeleton.GetRefBonePose()[Index];
		}
		return InHead;
	}

	// The left and right of the head lie along its Z axis.
	FVector Mirrored(const FVector& InHead) { return FVector(InHead.X, InHead.Y, -InHead.Z); }

	FLids ReadLids(const USkeletalMeshComponent& Mesh)
	{
		const FReferenceSkeleton& Skeleton = Mesh.GetSkeletalMeshAsset()->GetRefSkeleton();
		const FTransform HeadNow = Mesh.GetSocketTransform(Head, RTS_Component);
		const auto InHead = [&Mesh, &HeadNow](FName Bone) { return Mesh.GetSocketTransform(Bone, RTS_Component).GetRelativeTransform(HeadNow); };
		FLids Lids;
		for (int32 Lid = 0; Lid < UE_ARRAY_COUNT(RightLids); ++Lid)
		{
			const FTransform RightRest = ReferenceInHead(Skeleton, RightLids[Lid]);
			const FTransform LeftRest = ReferenceInHead(Skeleton, LeftLids[Lid]);
			for (const FVector& Offset : { FVector::ForwardVector, FVector::RightVector, FVector::UpVector })
			{
				const FVector OnRight = RightRest.GetLocation() + Offset * LidReach;
				const FVector Right = InHead(RightLids[Lid]).TransformPosition(RightRest.InverseTransformPosition(OnRight));
				const FVector Left = InHead(LeftLids[Lid]).TransformPosition(LeftRest.InverseTransformPosition(Mirrored(OnRight)));
				Lids.Mismatch = FMath::Max(Lids.Mismatch, FVector::Dist(Right, Mirrored(Left)));
			}
		}
		Lids.RightGap = FVector::Dist(InHead(RightLids[0]).GetLocation(), InHead(RightLids[1]).GetLocation());
		Lids.LeftGap = FVector::Dist(InHead(LeftLids[0]).GetLocation(), InHead(LeftLids[1]).GetLocation());
		return Lids;
	}

	// Crosses the ray in front of its start, from either side of the triangle.
	bool RayHits(const FVector& Start, const FVector& Direction, const TStaticArray<FVector, 3>& Triangle)
	{
		const FVector First = Triangle[1] - Triangle[0];
		const FVector Second = Triangle[2] - Triangle[0];
		const FVector Across = Direction ^ Second;
		const double Determinant = First | Across;
		if (FMath::Abs(Determinant) < UE_DOUBLE_SMALL_NUMBER)
		{
			return false;
		}
		const FVector ToStart = Start - Triangle[0];
		const FVector Turned = ToStart ^ First;
		const double U = (ToStart | Across) / Determinant;
		const double V = (Direction | Turned) / Determinant;
		return U >= 0.0 && V >= 0.0 && U + V <= 1.0 && (Second | Turned) / Determinant > UE_DOUBLE_KINDA_SMALL_NUMBER;
	}

	// The largest area of the eyeball that nothing covers, over views from the front to the side of the head, in square centimeters.
	double UncoveredEye(USkeletalMeshComponent& Mesh, FName Eye, double Side)
	{
		constexpr double EyeballReach = 12.0;
		constexpr int32 Steps = 6;
		FSkeletalMeshLODRenderData& Lod = Mesh.GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
		FSkinWeightVertexBuffer& Weights = *Lod.GetSkinWeightVertexBuffer();
		const int32 EyeBone = Mesh.GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Eye);
		const FTransform HeadNow = Mesh.GetSocketTransform(Head, RTS_Component);
		TArray<FVector> Points;
		TBitArray<> OnEye;
		for (const FSkelMeshRenderSection& Section : Lod.RenderSections)
		{
			for (uint32 Vertex = Section.BaseVertexIndex; Vertex < Section.BaseVertexIndex + Section.NumVertices; ++Vertex)
			{
				Points.Add(HeadNow.InverseTransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(&Mesh, Vertex, Lod, Weights))));
				OnEye.Add(Section.BoneMap[Weights.GetBoneIndex(Vertex, 0)] == EyeBone);
			}
		}
		TArray<uint32> Indices;
		Lod.MultiSizeIndexContainer.GetIndexBuffer(Indices);
		TArray<TStaticArray<FVector, 3>> EyeTriangles;
		TArray<TStaticArray<FVector, 3>> Covers;
		FBox EyeBounds(ForceInit);
		for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
		{
			TStaticArray<FVector, 3> Triangle;
			int32 EyeCorners = 0;
			for (int32 Corner = 0; Corner < 3; ++Corner)
			{
				Triangle[Corner] = Points[Indices[Index + Corner]];
				EyeCorners += OnEye[Indices[Index + Corner]] ? 1 : 0;
			}
			(EyeCorners == 3 ? EyeTriangles : Covers).Add(Triangle);
			if (EyeCorners == 3)
			{
				EyeBounds += FBox(Triangle.GetData(), 3);
			}
		}
		const FVector Center = EyeBounds.GetCenter();

		double Largest = EyeTriangles.IsEmpty() ? TNumericLimits<double>::Max() : 0.0;
		for (const double Azimuth : { 0.0, 20.0, 40.0, 60.0, 80.0 })
		{
			for (const double Elevation : { -10.0, 10.0, 30.0 })
			{
				const double Turn = FMath::DegreesToRadians(Azimuth);
				const double Rise = FMath::DegreesToRadians(Elevation);
				const FVector View(FMath::Cos(Turn) * FMath::Cos(Rise), -FMath::Sin(Rise), Side * FMath::Sin(Turn) * FMath::Cos(Rise));
				const TArray<TStaticArray<FVector, 3>> Near = Covers.FilterByPredicate([&](const TStaticArray<FVector, 3>& Triangle)
				{
					FBox Flat(ForceInit);
					for (const FVector& Corner : Triangle)
					{
						Flat += FVector::VectorPlaneProject(Corner - Center, View);
					}
					return Flat.ExpandBy(EyeballReach).IsInsideOrOn(FVector::ZeroVector);
				});
				double Seen = 0.0;
				for (const TStaticArray<FVector, 3>& Triangle : EyeTriangles)
				{
					FVector Normal = (Triangle[1] - Triangle[0]) ^ (Triangle[2] - Triangle[0]);
					const double Area = 0.5 * Normal.Size();
					const FVector Middle = (Triangle[0] + Triangle[1] + Triangle[2]) / 3.0;
					Normal = Normal.GetSafeNormal() * ((Normal | (Middle - Center)) < 0.0 ? -1.0 : 1.0);
					const double Facing = Normal | View;
					if (Facing <= 0.0)
					{
						continue;
					}
					int32 Open = 0;
					for (int32 A = 0; A < Steps; ++A)
					{
						for (int32 B = 0; A + B < Steps; ++B)
						{
							const double U = (A + 1.0 / 3.0) / Steps;
							const double V = (B + 1.0 / 3.0) / Steps;
							const FVector Point = Triangle[0] * U + Triangle[1] * V + Triangle[2] * (1.0 - U - V);
							Open += Near.ContainsByPredicate([&](const TStaticArray<FVector, 3>& Cover) { return RayHits(Point, View, Cover); }) ? 0 : 1;
						}
					}
					Seen += Area * Facing * Open / (Steps * (Steps + 1) / 2);
				}
				Largest = FMath::Max(Largest, Seen);
			}
		}
		return Largest;
	}

	struct FWatch
	{
		double WorstMismatch = 0.0;
		float WorstSeconds = 0.f;
		double NarrowestRight = TNumericLimits<double>::Max();
		double NarrowestLeft = TNumericLimits<double>::Max();
		double WidestRight = 0.0;
		double WidestLeft = 0.0;

		void Add(const FLids& Lids, float Seconds)
		{
			if (Lids.Mismatch > WorstMismatch)
			{
				WorstMismatch = Lids.Mismatch;
				WorstSeconds = Seconds;
			}
			NarrowestRight = FMath::Min(NarrowestRight, Lids.RightGap);
			NarrowestLeft = FMath::Min(NarrowestLeft, Lids.LeftGap);
			WidestRight = FMath::Max(WidestRight, Lids.RightGap);
			WidestLeft = FMath::Max(WidestLeft, Lids.LeftGap);
		}

		bool HasShut() const { return NarrowestRight < ShutGap && NarrowestLeft < ShutGap; }
		bool HasOpened() const { return WidestRight > OpenGap && WidestLeft > OpenGap; }
	};
}

// The clips hold one upper eyelid 80 degrees off, so that eye looked half shut when it was open and kept a gap when it was shut (Q-177).
bool FBFDragonEyelidTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonEyelidTestData;

	FBFTestWorld World;
	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	if (!TestNotNull(TEXT("The dragon loads"), DragonClass))
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.CustomPreSpawnInitialization = [](AActor* Actor) { CastChecked<ABFBossCharacter>(Actor)->bStartAIOnBeginPlay = false; };
	ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
	ABFTrainingDummy* Player = World.Spawn<ABFTrainingDummy>();
	UBFBossAnimInstance* Anim = Dragon ? Cast<UBFBossAnimInstance>(Dragon->GetMesh()->GetAnimInstance()) : nullptr;
	if (!TestNotNull(TEXT("The dragon has its anim instance"), Anim) || !TestNotNull(TEXT("The player spawns"), Player) || !TestTrue(TEXT("The dragon stands on a floor"), World.StandOnFloor(*Dragon)))
	{
		return false;
	}
	Player->SetActorEnableCollision(false);
	Anim->SetLookAtEnabled(false);

	const auto Watch = [&World, Dragon](float Seconds, FWatch& Seen)
	{
		const int32 Frames = FMath::CeilToInt32(Seconds / TickSeconds);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			Seen.Add(ReadLids(*Dragon->GetMesh()), Frame * TickSeconds);
		}
	};
	const auto Judge = [this](const TCHAR* What, const FWatch& Seen)
	{
		AddInfo(FString::Printf(TEXT("TABLE lids|%s|mismatch_cm=%.2f|at=%.2f|right_gap_cm=%.2f~%.2f|left_gap_cm=%.2f~%.2f"), What, Seen.WorstMismatch, Seen.WorstSeconds,
			Seen.NarrowestRight, Seen.WidestRight, Seen.NarrowestLeft, Seen.WidestLeft));
		TestTrue(FString::Printf(TEXT("%s: the lids of the two eyes match (%.1f cm apart at %.2f s)"), What, Seen.WorstMismatch, Seen.WorstSeconds), Seen.WorstMismatch <= MatchTolerance);
	};

	FWatch Standing;
	Watch(7.f, Standing);
	Judge(TEXT("Standing"), Standing);
	TestTrue(TEXT("Standing: both eyes blink"), Standing.HasShut() && Standing.HasOpened());

	// Each goes on into the standing clip. The mirrored clips are LeftClawSwipe, LeftClawSlam, TurnRightClawSwipe, RushCombo, Turn45R and Turn90R.
	for (const TCHAR* Name : { TEXT("RightClawSwipe"), TEXT("LeftClawSwipe"), TEXT("LeftClawSlam"), TEXT("TurnRightClawSwipe"), TEXT("RushCombo") })
	{
		const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, *FString::Printf(TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_%s.DA_Dragon_Attack_%s"), Name, Name));
		if (!TestNotNull(Name, Attack) || !TestTrue(FString::Printf(TEXT("%s starts"), Name), Dragon->GetCombat()->StartAttack(Player, Attack)))
		{
			return false;
		}
		FWatch Seen;
		Watch(Attack->Montage->GetPlayLength() / Attack->PlayRate + 1.f, Seen);
		TestFalse(FString::Printf(TEXT("%s ends"), Name), Dragon->GetCombat()->IsAttacking());
		Judge(Name, Seen);
	}

	const auto Play = [this, Anim](const TCHAR* Name) -> UAnimMontage*
	{
		UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, *FString::Printf(TEXT("/Game/_BossFight/Dragon/Montages/%s.%s"), Name, Name));
		return TestNotNull(Name, Montage) && TestTrue(FString::Printf(TEXT("%s plays"), Name), Anim->Montage_Play(Montage) > 0.f) ? Montage : nullptr;
	};
	for (const TCHAR* Name : { TEXT("AM_Dragon_Turn45R"), TEXT("AM_Dragon_Turn90R") })
	{
		const UAnimMontage* Turn = Play(Name);
		if (!Turn)
		{
			return false;
		}
		FWatch Seen;
		Watch(Turn->GetPlayLength() + 1.f, Seen);
		Judge(Name, Seen);
	}

	if (!Play(TEXT("AM_Dragon_Stand")))
	{
		return false;
	}
	FWatch FallingAsleep;
	Watch(1.f, FallingAsleep);
	FWatch Sleeping;
	Watch(1.f, Sleeping);
	Judge(TEXT("Sleeping"), Sleeping);
	TestTrue(TEXT("Sleeping: both eyes are shut"), Sleeping.HasShut() && !Sleeping.HasOpened());

	const double RightEyeArea = UncoveredEye(*Dragon->GetMesh(), TEXT("Eye_r"), 1.0);
	const double LeftEyeArea = UncoveredEye(*Dragon->GetMesh(), TEXT("Eye_l"), -1.0);
	AddInfo(FString::Printf(TEXT("TABLE eyeball|Sleeping|right_cm2=%.2f|left_cm2=%.2f"), RightEyeArea, LeftEyeArea));
	TestTrue(FString::Printf(TEXT("Sleeping: the lids cover the right eyeball (%.2f cm2 shows)"), RightEyeArea), RightEyeArea <= MaxShutEyeArea);
	TestTrue(FString::Printf(TEXT("Sleeping: the lids cover the left eyeball (%.2f cm2 shows)"), LeftEyeArea), LeftEyeArea <= MaxShutEyeArea);

	// The intro opens the eyes of the sleeping dragon like this.
	FWatch Opening;
	for (int32 Step = 1; Step <= 10; ++Step)
	{
		Anim->SetEyes(Step / 10.f, FRotator::ZeroRotator);
		Watch(TickSeconds, Opening);
	}
	Judge(TEXT("Opening the eyes"), Opening);
	// The same measure sees an open eye.
	TestTrue(TEXT("Opening the eyes: both eyeballs show"), UncoveredEye(*Dragon->GetMesh(), TEXT("Eye_r"), 1.0) > 10.0 && UncoveredEye(*Dragon->GetMesh(), TEXT("Eye_l"), -1.0) > 10.0);
	TestTrue(TEXT("Opening the eyes: both eyes open"), Opening.HasOpened());
	Anim->SetEyes(0.f, FRotator::ZeroRotator);

	const UAnimMontage* Death = Play(TEXT("AM_Dragon_Death"));
	if (!Death)
	{
		return false;
	}
	FWatch Dying;
	Watch(Death->GetPlayLength(), Dying);
	Judge(TEXT("Dying"), Dying);
	return true;
}

#endif
