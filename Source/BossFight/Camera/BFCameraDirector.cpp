#include "Camera/BFCameraDirector.h"

#include "BossFight.h"
#include "Camera/BFCameraRequestComponent.h"
#include "Combat/BFLockOnTargeting.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/CameraDirectorEvaluator.h"
#include "Core/CameraEvaluationContext.h"
#include "Core/CameraObjectInterfaceParameterDefinition.h"
#include "Core/CameraRigAsset.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Nodes/Framing/CameraActorTargetInfo.h"

namespace BossFight::Camera
{

class FBFCameraDirectorEvaluator : public UE::Cameras::FCameraDirectorEvaluator
{
	UE_DECLARE_CAMERA_DIRECTOR_EVALUATOR(, FBFCameraDirectorEvaluator)

protected:
	virtual void OnRun(const UE::Cameras::FCameraDirectorEvaluationParams& Params, UE::Cameras::FCameraDirectorEvaluationResult& OutResult) override;

private:
	bool WriteLockOnTarget(const UBFCameraDirector& Director, AActor& Target, FName PointName);

	const UCameraRigAsset* LastRig = nullptr;
	bool bReportedWriteFailure = false;
};

UE_DEFINE_CAMERA_DIRECTOR_EVALUATOR(FBFCameraDirectorEvaluator)

void FBFCameraDirectorEvaluator::OnRun(const UE::Cameras::FCameraDirectorEvaluationParams& Params, UE::Cameras::FCameraDirectorEvaluationResult& OutResult)
{
	const UBFCameraDirector* Director = GetCameraDirectorAs<UBFCameraDirector>();
	TSharedPtr<UE::Cameras::FCameraEvaluationContext> Context = GetEvaluationContext();
	if (!Director || !Context)
	{
		return;
	}

	const APlayerController* PlayerController = Context->GetPlayerController();
	const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	const UBFCameraRequestComponent* Request = Pawn ? Pawn->FindComponentByClass<UBFCameraRequestComponent>() : nullptr;

	const UCameraRigAsset* ChosenRig = Director->FreeRig;
	AActor* Target = Request ? Request->GetLockOnTarget() : nullptr;
	if (Request && Request->GetRequestedRig() == EBFCameraRig::LockOn && Target && Director->LockOnRig
		&& WriteLockOnTarget(*Director, *Target, Request->GetLockOnPointName()))
	{
		ChosenRig = Director->LockOnRig;
	}

	if (ChosenRig != LastRig)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFCameraDirector switch frame=%llu from=%s to=%s"), GFrameCounter, *GetNameSafe(LastRig), *GetNameSafe(ChosenRig));
		LastRig = ChosenRig;
	}

	if (ChosenRig)
	{
		OutResult.Add(Context, ChosenRig);
	}
}

bool FBFCameraDirectorEvaluator::WriteLockOnTarget(const UBFCameraDirector& Director, AActor& Target, FName PointName)
{
	FCameraObjectInterfaceParameterDefinition Definition;
	const bool bFoundDefinition = Director.LockOnRig->FindParameterDefinitionByName(Director.LockOnTargetsParameterName, Definition);

	FCameraActorTargetInfo TargetInfo;
	TargetInfo.Actor = &Target;
	if (const USkeletalMeshComponent* Mesh = BFLockOnTargeting::FindPointMesh(Target, PointName))
	{
		if (Mesh->GetBoneIndex(PointName) == INDEX_NONE)
		{
			TargetInfo.SocketName = PointName;
		}
		else
		{
			TargetInfo.BoneName = PointName;
		}
	}

	UE::Cameras::FCameraContextDataTable& Table = GetEvaluationContext()->GetInitialResult().ContextDataTable;
	const UScriptStruct* TargetInfoStruct = FCameraActorTargetInfo::StaticStruct();
	const bool bWritten = bFoundDefinition
		&& Table.TrySetArrayDataNum(Definition.DataID, 1)
		&& Table.TrySetArrayData(Definition.DataID, ECameraContextDataType::Struct, TargetInfoStruct, 0, reinterpret_cast<const uint8*>(&TargetInfo));

	if (!bWritten && !bReportedWriteFailure)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFCameraDirector lock-on target write failed: definition=%d"), bFoundDefinition ? 1 : 0);
		bReportedWriteFailure = true;
	}
	return bWritten;
}

}

FCameraDirectorEvaluatorPtr UBFCameraDirector::OnBuildEvaluator(FCameraDirectorEvaluatorBuilder& Builder) const
{
	return Builder.BuildEvaluator<BossFight::Camera::FBFCameraDirectorEvaluator>();
}

void UBFCameraDirector::OnGatherRigUsageInfo(FCameraDirectorRigUsageInfo& UsageInfo) const
{
	for (UCameraRigAsset* Rig : { FreeRig.Get(), LockOnRig.Get() })
	{
		if (Rig)
		{
			UsageInfo.CameraRigs.Add(Rig);
		}
	}
}
