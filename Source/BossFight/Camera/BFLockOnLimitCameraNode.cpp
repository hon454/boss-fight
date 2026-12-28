#include "Camera/BFLockOnLimitCameraNode.h"

#include "Camera/BFCameraRequestComponent.h"
#include "Camera/BFCameraSettings.h"
#include "Camera/BFLockOnCameraRules.h"
#include "Combat/BFLockOnTargeting.h"
#include "Components/CapsuleComponent.h"
#include "Core/CameraEvaluationContext.h"
#include "Core/CameraNodeEvaluator.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"

namespace BossFight::Camera
{

class FBFLockOnLimitCameraNodeEvaluator : public UE::Cameras::FCameraNodeEvaluator
{
	UE_DECLARE_CAMERA_NODE_EVALUATOR(, FBFLockOnLimitCameraNodeEvaluator)

protected:
	virtual void OnInitialize(const UE::Cameras::FCameraNodeEvaluatorInitializeParams& Params, UE::Cameras::FCameraNodeEvaluationResult& OutResult) override
	{
		SetNodeEvaluatorFlags(UE::Cameras::ECameraNodeEvaluatorFlags::None);
	}

	virtual void OnRun(const UE::Cameras::FCameraNodeEvaluationParams& Params, UE::Cameras::FCameraNodeEvaluationResult& OutResult) override;

private:
	struct FViewTangents
	{
		double Horizontal = 1.0;
		double Vertical = 1.0;
	};

	static FViewTangents GetViewTangents(const FCameraPose& Pose, const APlayerController& PlayerController);

	TWeakObjectPtr<AActor> HeldTarget;
	FName HeldPointName;
	double HeldYaw = 0.0;
	double HeldPitch = 0.0;
	double SecondsOutside = 0.0;
	double HeldYawRate = 0.0;
	double HeldRaisedAlpha = 0.0;
	bool bHasHeldYaw = false;
};

UE_DEFINE_CAMERA_NODE_EVALUATOR(FBFLockOnLimitCameraNodeEvaluator)

FBFLockOnLimitCameraNodeEvaluator::FViewTangents FBFLockOnLimitCameraNodeEvaluator::GetViewTangents(const FCameraPose& Pose, const APlayerController& PlayerController)
{
	FViewTangents Result;
	Result.Horizontal = FMath::Tan(FMath::DegreesToRadians(Pose.GetEffectiveFieldOfView() * 0.5));
	int32 SizeX = 0;
	int32 SizeY = 0;
	PlayerController.GetViewportSize(SizeX, SizeY);
	const double ViewAspect = (SizeX > 0 && SizeY > 0) ? double(SizeX) / double(SizeY) : Pose.GetSensorAspectRatio();
	EAspectRatioAxisConstraint DefaultConstraint = AspectRatio_MaintainXFOV;
	if (const ULocalPlayer* LocalPlayer = PlayerController.GetLocalPlayer())
	{
		DefaultConstraint = LocalPlayer->AspectRatioAxisConstraint;
	}
	const bool bMaintainY = Pose.GetEffectiveAspectRatioAxisConstraint(DefaultConstraint) == AspectRatio_MaintainYFOV;
	const double FovAspect = bMaintainY ? Pose.GetSensorAspectRatio() : ViewAspect;
	Result.Vertical = Result.Horizontal / FovAspect;
	Result.Horizontal = Result.Vertical * ViewAspect;
	return Result;
}

void FBFLockOnLimitCameraNodeEvaluator::OnRun(const UE::Cameras::FCameraNodeEvaluationParams& Params, UE::Cameras::FCameraNodeEvaluationResult& OutResult)
{
	const UBFLockOnLimitCameraNode* Node = GetCameraNodeAs<UBFLockOnLimitCameraNode>();
	const APlayerController* PlayerController = Params.EvaluationContext ? Params.EvaluationContext->GetPlayerController() : nullptr;
	const ACharacter* Character = PlayerController ? Cast<ACharacter>(PlayerController->GetPawn()) : nullptr;
	if (!Node || !Character)
	{
		return;
	}
	const UBFCameraRequestComponent* Request = Character->FindComponentByClass<UBFCameraRequestComponent>();
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();

	const FCameraPose& Pose = OutResult.CameraPose;
	const FRotator3d Framed = Pose.GetRotation();
	const FViewTangents Tangents = GetViewTangents(Pose, *PlayerController);

	FBFLockOnPitchQuery PitchQuery;
	PitchQuery.ControlPitch = FRotator3d::NormalizeAxis(PlayerController->GetControlRotation().Pitch);
	PitchQuery.FramedPitch = FRotator3d::NormalizeAxis(Framed.Pitch);
	PitchQuery.Yaw = Framed.Yaw;
	PitchQuery.FollowFraction = Node->FollowFraction;
	PitchQuery.MinPitch = (Request && Request->Settings) ? Request->Settings->PitchMin : -89.0;
	PitchQuery.MaxPitch = Node->MaxPitchDegrees;
	PitchQuery.MinPlayerVisibleFraction = Node->MinPlayerVisibleFraction;
	PitchQuery.CameraLocation = Pose.GetLocation();
	PitchQuery.VerticalHalfTan = Tangents.Vertical;
	PitchQuery.HorizontalHalfTan = Tangents.Horizontal;
	if (Capsule)
	{
		const FVector Centre = Capsule->GetComponentLocation();
		const FVector HalfHeight(0.0, 0.0, Capsule->GetScaledCapsuleHalfHeight());
		PitchQuery.CapsuleBottom = Centre - HalfHeight;
		PitchQuery.CapsuleTop = Centre + HalfHeight;
	}
	else
	{
		PitchQuery.MinPlayerVisibleFraction = 0.0;
	}

	AActor* Target = Request ? Request->GetLockOnTarget() : nullptr;
	const FName PointName = Request ? Request->GetLockOnPointName() : NAME_None;
	const FVector PointLocation = Target ? BFLockOnTargeting::GetPointLocation(*Target, PointName) : FVector::ZeroVector;
	if (Capsule)
	{
		const double RaisedAlpha = Target ? BFLockOnCameraRules::GetRaisedAlpha(PointLocation.Z - PitchQuery.CapsuleBottom.Z, Node->RaisedPointStartHeight, Node->RaisedPointFullHeight) : 0.0;
		HeldRaisedAlpha = Params.bIsFirstFrame ? RaisedAlpha : BFLockOnCameraRules::StepRaisedAlpha(HeldRaisedAlpha, RaisedAlpha, Node->RaisedDampingFactor, Params.DeltaTime);
		PitchQuery.FollowFraction = FMath::Lerp(PitchQuery.FollowFraction, static_cast<double>(Node->RaisedFollowFraction), HeldRaisedAlpha);
		PitchQuery.MinPlayerVisibleFraction = FMath::Lerp(PitchQuery.MinPlayerVisibleFraction, static_cast<double>(Node->RaisedMinPlayerVisibleFraction), HeldRaisedAlpha);
		PitchQuery.CameraLocation = BFLockOnCameraRules::LowerCamera(Capsule->GetComponentLocation(), PitchQuery.CameraLocation, Node->RaisedMaxCameraElevationDegrees, HeldRaisedAlpha);
		OutResult.CameraPose.SetLocation(PitchQuery.CameraLocation);
	}
	if (!Target)
	{
		const TOptional<FRotator> Held = bHasHeldYaw ? FRotator(HeldPitch, HeldYaw, 0.0) : TOptional<FRotator>();
		OutResult.CameraPose.SetRotation(BFLockOnCameraRules::GetRotationWithoutPoint(Held, PitchQuery));
		// A new lock-on during the blend turns this view on from where it stands. Starting over at the framed yaw would snap it.
		SecondsOutside = 0.0;
		HeldYawRate = 0.0;
		return;
	}

	if (!bHasHeldYaw || Params.bIsFirstFrame || HeldTarget.Get() != Target || HeldPointName != PointName)
	{
		HeldTarget = Target;
		HeldPointName = PointName;
		HeldYaw = FRotator3d::NormalizeAxis(Framed.Yaw);
		SecondsOutside = 0.0;
		HeldYawRate = 0.0;
		bHasHeldYaw = true;
	}

	PitchQuery.Yaw = HeldYaw;
	double Pitch = BFLockOnCameraRules::SolvePitch(PitchQuery);
	const FBFCameraYawDeadZone& DeadZone = Request->GetLockOnYawDeadZone();
	const TOptional<double> ScreenX = BFLockOnCameraRules::GetScreenX(PitchQuery.CameraLocation, FRotator3d(Pitch, HeldYaw, 0.0), Tangents.Horizontal, PointLocation);
	const float EdgeEngagement = BFLockOnTargeting::GetYawDeadZoneEngagement(ScreenX, DeadZone.CenterX, DeadZone.HalfWidth, DeadZone.SoftWidth);
	SecondsOutside = EdgeEngagement <= 0.f ? 0.0 : SecondsOutside + Params.DeltaTime;
	if (EdgeEngagement > 0.f || DeadZone.LeadDegreesPerSecond != 0.f)
	{
		FBFLockOnYawStepQuery YawQuery;
		YawQuery.HeldYaw = HeldYaw;
		YawQuery.FramedYaw = Framed.Yaw;
		YawQuery.DampingFactor = BFLockOnTargeting::BlendTowardFar(Node->YawDampingFactor, Node->YawDampingFactorFar, DeadZone.FarAlpha);
		YawQuery.MaxDegreesPerSecond = BFLockOnCameraRules::GetYawRateCap(Node->MaxYawDegreesPerSecondClose, Node->MaxYawDegreesPerSecond, DeadZone.FarAlpha);
		YawQuery.LeadDegreesPerSecond = DeadZone.LeadDegreesPerSecond;
		YawQuery.Engagement = BFLockOnCameraRules::GetEngagement(SecondsOutside, Node->YawReengageSeconds) * EdgeEngagement;
		YawQuery.DeltaSeconds = Params.DeltaTime;
		const double SteppedYaw = BFLockOnCameraRules::StepHeldYaw(YawQuery);
		if (Params.DeltaTime > 0.f)
		{
			const float WantedRate = static_cast<float>(FMath::FindDeltaAngleDegrees(HeldYaw, SteppedYaw) / Params.DeltaTime);
			HeldYawRate = BFLockOnTargeting::LimitYawRate(WantedRate, static_cast<float>(HeldYawRate), DeadZone.MaxAcceleration, 0.f, Params.DeltaTime);
			HeldYaw = FRotator3d::NormalizeAxis(HeldYaw + HeldYawRate * Params.DeltaTime);
		}
		PitchQuery.Yaw = HeldYaw;
		Pitch = BFLockOnCameraRules::SolvePitch(PitchQuery);
	}
	else
	{
		HeldYawRate = 0.0;
	}
	HeldPitch = Pitch;
	OutResult.CameraPose.SetRotation(FRotator3d(Pitch, HeldYaw, 0.0));
}

}

FCameraNodeEvaluatorPtr UBFLockOnLimitCameraNode::OnBuildEvaluator(FCameraNodeEvaluatorBuilder& Builder) const
{
	return Builder.BuildEvaluator<BossFight::Camera::FBFLockOnLimitCameraNodeEvaluator>();
}
