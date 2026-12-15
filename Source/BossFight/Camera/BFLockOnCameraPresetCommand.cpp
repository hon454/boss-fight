#include "Camera/BFLockOnLimitCameraNode.h"
#include "Combat/BFLockOnSettings.h"
#include "Core/CameraNode.h"
#include "Core/CameraParameters.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"

#if !UE_BUILD_SHIPPING
namespace BFLockOnCameraPreset
{
	struct FValues
	{
		float TurnSpeed = 0.f;
		float TurnSpeedFar = 0.f;
		float CloseHalfWidth = 0.f;
		float CloseDistance = 0.f;
		float FarDistance = 0.f;
		float NodeDamping = 0.f;
		float NodeDampingFar = 0.f;
		float ReframeDamping = 0.f;
		float LeadFractionFar = 0.f;
		float MaxYawRate = 0.f;
		float MaxYawRateClose = 0.f;
		float MaxAcceleration = 0.f;
		float ControlMaxRate = 0.f;
	};

	TOptional<FValues> Saved;
	FString Active = TEXT("Saved");
	bool bCleanupBound = false;

	FFloatCameraParameter* FindReframe(UCameraNode* Node)
	{
		if (Node->GetClass()->GetName() != TEXT("PanningFramingCameraNode") || !Node->GetPathName().Contains(TEXT("CR_LockOn")))
		{
			return nullptr;
		}
		const FStructProperty* Property = FindFProperty<FStructProperty>(Node->GetClass(), TEXT("ReframeDampingFactor"));
		return Property ? Property->ContainerPtrToValuePtr<FFloatCameraParameter>(Node) : nullptr;
	}

	FValues Read()
	{
		FValues Values;
		for (TObjectIterator<UBFLockOnSettings> It; It; ++It)
		{
			Values.TurnSpeed = It->YawTurnSpeed;
			Values.TurnSpeedFar = It->YawTurnSpeedFar;
			Values.CloseHalfWidth = It->YawDeadZoneCloseHalfWidth;
			Values.CloseDistance = It->YawDeadZoneCloseDistance;
			Values.FarDistance = It->YawDeadZoneFarDistance;
			Values.LeadFractionFar = It->YawLeadFractionFar;
			Values.MaxAcceleration = It->YawMaxAcceleration;
			Values.ControlMaxRate = It->YawMaxDegreesPerSecond;
		}
		for (TObjectIterator<UBFLockOnLimitCameraNode> It; It; ++It)
		{
			Values.NodeDamping = It->YawDampingFactor;
			Values.NodeDampingFar = It->YawDampingFactorFar;
			Values.MaxYawRate = It->MaxYawDegreesPerSecond;
			Values.MaxYawRateClose = It->MaxYawDegreesPerSecondClose;
		}
		for (TObjectIterator<UCameraNode> It; It; ++It)
		{
			if (const FFloatCameraParameter* Reframe = FindReframe(*It))
			{
				Values.ReframeDamping = Reframe->Value;
			}
		}
		return Values;
	}

	void Write(const FValues& Values)
	{
		for (TObjectIterator<UBFLockOnSettings> It; It; ++It)
		{
			It->YawTurnSpeed = Values.TurnSpeed;
			It->YawTurnSpeedFar = Values.TurnSpeedFar;
			It->YawDeadZoneCloseHalfWidth = Values.CloseHalfWidth;
			It->YawDeadZoneCloseDistance = Values.CloseDistance;
			It->YawDeadZoneFarDistance = Values.FarDistance;
			It->YawLeadFractionFar = Values.LeadFractionFar;
			It->YawMaxAcceleration = Values.MaxAcceleration;
			It->YawMaxDegreesPerSecond = Values.ControlMaxRate;
		}
		for (TObjectIterator<UBFLockOnLimitCameraNode> It; It; ++It)
		{
			It->YawDampingFactor = Values.NodeDamping;
			It->YawDampingFactorFar = Values.NodeDampingFar;
			It->MaxYawDegreesPerSecond = Values.MaxYawRate;
			It->MaxYawDegreesPerSecondClose = Values.MaxYawRateClose;
		}
		for (TObjectIterator<UCameraNode> It; It; ++It)
		{
			if (FFloatCameraParameter* Reframe = FindReframe(*It))
			{
				Reframe->Value = Values.ReframeDamping;
			}
		}
	}

	FValues MakeT3()
	{
		FValues Values;
		Values.TurnSpeed = 1.f;
		Values.CloseHalfWidth = 0.35f;
		Values.CloseDistance = 600.f;
		Values.FarDistance = 1200.f;
		Values.NodeDamping = 3.f;
		Values.ReframeDamping = 3.f;
		return Values;
	}

	TOptional<FValues> Make(const FString& Name)
	{
		FValues Values = MakeT3();
		if (Name == TEXT("Saved"))
		{
			return Saved.GetValue();
		}
		if (Name == TEXT("T3"))
		{
			return Values;
		}
		if (Name == TEXT("M"))
		{
			Values.TurnSpeed = 3.f;
			Values.CloseHalfWidth = 0.2f;
			Values.NodeDamping = 6.f;
			Values.ReframeDamping = 6.f;
			return Values;
		}
		if (Name == TEXT("F"))
		{
			Values.TurnSpeed = 8.f;
			Values.CloseHalfWidth = 0.05f;
			Values.NodeDamping = 15.f;
			Values.ReframeDamping = 15.f;
			return Values;
		}
		if (Name == TEXT("Mix") || Name == TEXT("Lead") || Name == TEXT("Mix2") || Name == TEXT("Ease") || Name == TEXT("Basis"))
		{
			if (Name == TEXT("Lead"))
			{
				Values.LeadFractionFar = 1.f;
				Values.MaxYawRateClose = 120.f;
				Values.MaxYawRate = 180.f;
			}
			if (Name == TEXT("Ease") || Name == TEXT("Basis"))
			{
				Values.LeadFractionFar = 0.5f;
				Values.MaxYawRate = 180.f;
				Values.MaxAcceleration = 360.f;
				Values.CloseHalfWidth = 0.3f;
			}
			if (Name == TEXT("Basis"))
			{
				Values.ControlMaxRate = 90.f;
			}
			if (Name == TEXT("Mix2"))
			{
				Values.LeadFractionFar = 0.5f;
				Values.MaxYawRate = 180.f;
			}
			Values.TurnSpeedFar = 8.f;
			Values.CloseDistance = 300.f;
			Values.FarDistance = 600.f;
			Values.NodeDampingFar = 15.f;
			Values.ReframeDamping = 15.f;
			return Values;
		}
		return {};
	}

	void Show()
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(0x4C4F434B, 1.0e6f, FColor::Yellow, FString::Printf(TEXT("Lock-on camera preset: %s"), *Active));
		}
	}

	FAutoConsoleCommand Command(
		TEXT("BF.LockOn.CameraPreset"),
		TEXT("Temporary play test. Sets the lock-on camera tracking speed: Saved (the asset values), T3 (the values before Mix2), M, F, Mix (T3 within 3 m, F beyond 6 m), Lead (Mix with orbit lead beyond 3 m and a cap of 120 deg/s within 3 m rising to 180 deg/s at 6 m), Mix2 (Mix with half the orbit lead and a cap of 180 deg/s), Ease (Mix2 that speeds up by at most 360 deg/s each second, with a 0.3 close half width) or Basis (Ease with the movement basis turning at most 90 deg/s). The saved values come back when play ends."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			if (!Saved.IsSet())
			{
				Saved = Read();
			}
			const FString Name = Args.Num() > 0 ? Args[0] : FString();
			const TOptional<FValues> Values = Make(Name);
			if (!Values.IsSet())
			{
				UE_LOG(LogTemp, Warning, TEXT("BF.LockOn.CameraPreset: use Saved, T3, M, F, Mix, Lead, Mix2, Ease or Basis"));
				return;
			}
			Write(Values.GetValue());
			Active = Name;
			Show();
			if (!bCleanupBound)
			{
				bCleanupBound = true;
				FWorldDelegates::OnWorldCleanup.AddLambda([](UWorld* World, bool, bool)
				{
					if (World && World->IsGameWorld() && Saved.IsSet())
					{
						Write(Saved.GetValue());
						Saved.Reset();
						Active = TEXT("Saved");
						if (GEngine)
						{
							GEngine->RemoveOnScreenDebugMessage(0x4C4F434B);
						}
					}
				});
			}
		}));
}
#endif
