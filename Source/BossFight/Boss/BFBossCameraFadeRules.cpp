#include "Boss/BFBossCameraFadeRules.h"

namespace
{
	bool Hides(bool bHid, float Distance, const FBFBossCameraFadeRange& Range)
	{
		return Distance < Range.HideDistance || (bHid && Distance < Range.ShowDistance);
	}

	float Move(float Hidden, bool bHides, const FBFBossCameraFadeTimes& Times, float DeltaSeconds)
	{
		const float Goal = bHides ? 1.f : 0.f;
		const float Seconds = bHides ? Times.HideSeconds : Times.ShowSeconds;
		return Seconds > 0.f ? FMath::FInterpConstantTo(Hidden, Goal, DeltaSeconds, 1.f / Seconds) : Goal;
	}
}

float BFBossCameraFadeRules::DistanceToTube(TConstArrayView<FSphere> Tube, const FVector& Point)
{
	double Nearest = Tube.IsEmpty() ? static_cast<double>(TNumericLimits<float>::Max()) : FVector::Dist(Tube[0].Center, Point) - Tube[0].W;
	for (int32 Index = 1; Index < Tube.Num(); ++Index)
	{
		const FSphere& From = Tube[Index - 1];
		const FSphere& To = Tube[Index];
		const FVector OnLine = FMath::ClosestPointOnSegment(Point, From.Center, To.Center);
		const double Length = FVector::Dist(From.Center, To.Center);
		const double Along = Length > UE_DOUBLE_SMALL_NUMBER ? FVector::Dist(From.Center, OnLine) / Length : 0.0;
		Nearest = FMath::Min(Nearest, FVector::Dist(OnLine, Point) - FMath::Lerp(From.W, To.W, Along));
	}
	return static_cast<float>(Nearest);
}

FBFBossCameraFade BFBossCameraFadeRules::Advance(const FBFBossCameraFade& Fade, float HeadDistance, float TorsoDistance, const FBFBossCameraFadeParams& Params, float DeltaSeconds)
{
	FBFBossCameraFade Next;
	Next.bHeadHides = Hides(Fade.bHeadHides, HeadDistance, Params.Head);
	Next.HeadHidden = Move(Fade.HeadHidden, Next.bHeadHides, Params.HeadTimes, DeltaSeconds);
	Next.bTorsoHidesByTorso = Hides(Fade.bTorsoHidesByTorso, TorsoDistance, Params.TorsoByTorso);
	Next.bTorsoHidesByHead = Hides(Fade.bTorsoHidesByHead, HeadDistance, Params.TorsoByHead);
	Next.TorsoHidden = Move(Fade.TorsoHidden, Next.bTorsoHidesByTorso || Next.bTorsoHidesByHead, Params.TorsoTimes, DeltaSeconds);
	Next.bInsideTorso = Hides(Fade.bInsideTorso, TorsoDistance, Params.InsideTorso);
	Next.InsideTorso = Move(Fade.InsideTorso, Next.bInsideTorso, Params.TorsoTimes, DeltaSeconds);
	return Next;
}
