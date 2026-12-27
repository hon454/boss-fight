#include "BFCameraViews.h"

namespace
{
	constexpr double NarrowFieldOfView = 75.0;
	// As long as the blend between the free and the lock-on rig.
	constexpr float MoveSeconds = 0.6f;

	double Read(const FBFTuningEntry& Entry)
	{
		FBFTuningValue Value;
		Entry.Read(Value);
		return Value.Get();
	}
}

TOptional<EBFCameraView> BFCameraViewRules::FindView(const FString& Name)
{
	static const TMap<FString, EBFCameraView> Views = { { TEXT("90"), EBFCameraView::Original }, { TEXT("75"), EBFCameraView::Narrow }, { TEXT("75back"), EBFCameraView::NarrowBack } };
	const EBFCameraView* View = Views.Find(Name);
	return View ? *View : TOptional<EBFCameraView>();
}

FBFCameraViewValues BFCameraViewRules::GetValues(EBFCameraView View, const FBFCameraViewValues& Original)
{
	if (View == EBFCameraView::Original)
	{
		return Original;
	}
	FBFCameraViewValues Values = { NarrowFieldOfView, Original.BoomX };
	if (View == EBFCameraView::NarrowBack)
	{
		Values.BoomX *= FMath::Tan(FMath::DegreesToRadians(Original.FieldOfView * 0.5)) / FMath::Tan(FMath::DegreesToRadians(NarrowFieldOfView * 0.5));
	}
	return Values;
}

void FBFCameraViews::SetEntries(const TArray<FBFTuningEntry>& Entries)
{
	Rigs.Reset();
	for (const FBFTuningEntry& Entry : Entries)
	{
		if (Entry.Property != TEXT("FieldOfView.Value"))
		{
			continue;
		}
		if (const FBFTuningEntry* BoomX = Entries.FindByPredicate([&Entry](const FBFTuningEntry& Candidate) { return Candidate.Asset == Entry.Asset && Candidate.Property == TEXT("BoomOffset.Value.X"); }))
		{
			Rigs.Add({ Entry, *BoomX });
		}
	}
}

FBFCameraViewValues FBFCameraViews::GetOriginal(const FBFTuningSession& Session, const FRig& Rig)
{
	return { Session.GetOriginal(Rig.FieldOfView).Get(), Session.GetOriginal(Rig.BoomX).Get() };
}

bool FBFCameraViews::Choose(FBFTuningSession& Session, EBFCameraView View)
{
	Moves.Reset();
	Elapsed = 0.f;
	Target = View;
	for (const FRig& Rig : Rigs)
	{
		const FBFCameraViewValues Values = BFCameraViewRules::GetValues(View, GetOriginal(Session, Rig));
		for (const TPair<const FBFTuningEntry*, double>& Wanted : { TPair<const FBFTuningEntry*, double>(&Rig.FieldOfView, Values.FieldOfView), TPair<const FBFTuningEntry*, double>(&Rig.BoomX, Values.BoomX) })
		{
			const double Now = Read(*Wanted.Key);
			Moves.Add({ *Wanted.Key, Now, Wanted.Value, Now });
		}
	}
	return HasRigs();
}

void FBFCameraViews::Tick(FBFTuningSession& Session, float DeltaSeconds)
{
	// A revert, or a value set by hand, ends the move.
	if (Moves.ContainsByPredicate([](const FMove& Move) { return Read(Move.Entry) != Move.Last; }))
	{
		Moves.Reset();
	}
	if (Moves.IsEmpty())
	{
		return;
	}
	Elapsed += DeltaSeconds;
	const bool bEnds = Elapsed >= MoveSeconds;
	const double Alpha = FMath::SmoothStep(0.0, 1.0, static_cast<double>(Elapsed / MoveSeconds));
	for (FMove& Move : Moves)
	{
		// The end is the exact value: only the exact original is no change.
		Session.Set(Move.Entry, FBFTuningValue(bEnds ? Move.To : FMath::Lerp(Move.From, Move.To, Alpha)));
		Move.Last = Read(Move.Entry);
	}
	if (bEnds)
	{
		Moves.Reset();
	}
}

TOptional<EBFCameraView> FBFCameraViews::GetChosen(const FBFTuningSession& Session) const
{
	if (!Moves.IsEmpty())
	{
		return Target;
	}
	for (const EBFCameraView View : { EBFCameraView::Original, EBFCameraView::Narrow, EBFCameraView::NarrowBack })
	{
		const bool bHasView = HasRigs() && !Rigs.ContainsByPredicate([&Session, View](const FRig& Rig)
		{
			const FBFCameraViewValues Values = BFCameraViewRules::GetValues(View, GetOriginal(Session, Rig));
			return !FMath::IsNearlyEqual(Read(Rig.FieldOfView), Values.FieldOfView, 1e-3) || !FMath::IsNearlyEqual(Read(Rig.BoomX), Values.BoomX, 1e-3);
		});
		if (bHasView)
		{
			return View;
		}
	}
	return {};
}
