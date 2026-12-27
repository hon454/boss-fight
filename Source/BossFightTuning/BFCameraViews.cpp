#include "BFCameraViews.h"

namespace
{
	// The lock-on rig before Q-119. The free rig had its place already.
	constexpr double LockOnBoomXBefore = -550.0;
	constexpr double LockOnBoomZBefore = 120.0;
	constexpr double LockOnFramingYBefore = 0.45;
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
	static const TMap<FString, EBFCameraView> Views = { { TEXT("63"), EBFCameraView::Original }, { TEXT("75"), EBFCameraView::Before75 }, { TEXT("90"), EBFCameraView::Before90 } };
	const EBFCameraView* View = Views.Find(Name);
	return View ? *View : TOptional<EBFCameraView>();
}

FBFCameraViewValues BFCameraViewRules::GetValues(EBFCameraView View, const FBFCameraViewValues& Original)
{
	if (View == EBFCameraView::Original)
	{
		return Original;
	}
	FBFCameraViewValues Values = Original;
	Values.FieldOfView = View == EBFCameraView::Before75 ? 75.0 : 90.0;
	if (Original.FramingY)
	{
		Values.BoomX = LockOnBoomXBefore;
		Values.BoomZ = LockOnBoomZBefore;
		Values.FramingY = LockOnFramingYBefore;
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
		const auto Find = [&Entries, &Entry](const TCHAR* Property)
		{
			return Entries.FindByPredicate([&Entry, Property](const FBFTuningEntry& Candidate) { return Candidate.Asset == Entry.Asset && Candidate.Property == Property; });
		};
		const FBFTuningEntry* BoomX = Find(TEXT("BoomOffset.Value.X"));
		const FBFTuningEntry* BoomZ = Find(TEXT("BoomOffset.Value.Z"));
		if (BoomX && BoomZ)
		{
			const FBFTuningEntry* FramingY = Find(TEXT("IdealFramingLocation.Value.Y"));
			Rigs.Add({ Entry, *BoomX, *BoomZ, FramingY ? *FramingY : TOptional<FBFTuningEntry>() });
		}
	}
}

FBFCameraViewValues FBFCameraViews::GetOriginal(const FBFTuningSession& Session, const FRig& Rig)
{
	return { Session.GetOriginal(Rig.FieldOfView).Get(), Session.GetOriginal(Rig.BoomX).Get(), Session.GetOriginal(Rig.BoomZ).Get(),
		Rig.FramingY ? Session.GetOriginal(*Rig.FramingY).Get() : TOptional<double>() };
}

TArray<TPair<const FBFTuningEntry*, double>> FBFCameraViews::GetWanted(const FBFTuningSession& Session, const FRig& Rig, EBFCameraView View)
{
	const FBFCameraViewValues Values = BFCameraViewRules::GetValues(View, GetOriginal(Session, Rig));
	TArray<TPair<const FBFTuningEntry*, double>> Wanted = { { &Rig.FieldOfView, Values.FieldOfView }, { &Rig.BoomX, Values.BoomX }, { &Rig.BoomZ, Values.BoomZ } };
	if (Rig.FramingY && Values.FramingY)
	{
		Wanted.Add({ &*Rig.FramingY, *Values.FramingY });
	}
	return Wanted;
}

bool FBFCameraViews::Choose(FBFTuningSession& Session, EBFCameraView View)
{
	Moves.Reset();
	Elapsed = 0.f;
	Target = View;
	for (const FRig& Rig : Rigs)
	{
		for (const TPair<const FBFTuningEntry*, double>& Wanted : GetWanted(Session, Rig, View))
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
	for (const EBFCameraView View : { EBFCameraView::Original, EBFCameraView::Before75, EBFCameraView::Before90 })
	{
		const bool bHasView = HasRigs() && !Rigs.ContainsByPredicate([&Session, View](const FRig& Rig)
		{
			return GetWanted(Session, Rig, View).ContainsByPredicate([](const TPair<const FBFTuningEntry*, double>& Wanted) { return !FMath::IsNearlyEqual(Read(*Wanted.Key), Wanted.Value, 1e-3); });
		});
		if (bHasView)
		{
			return View;
		}
	}
	return {};
}
