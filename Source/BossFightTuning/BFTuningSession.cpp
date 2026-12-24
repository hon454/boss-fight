#include "BFTuningSession.h"

#include "BossFightTuning.h"
#include "Policies/PrettyJsonPrintPolicy.h"
#include "Serialization/JsonWriter.h"
#include "UObject/Package.h"

using FTuningJsonWriter = TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>;

namespace
{
	void WriteValue(FTuningJsonWriter& Json, const TCHAR* Name, const FBFTuningEntry& Entry, const FBFTuningValue& Value)
	{
		switch (Entry.Kind)
		{
		case EBFTuningKind::Bool:
			Json.WriteValue(Name, Value.Get() != 0.0);
			break;
		case EBFTuningKind::Enum:
			Json.WriteValue(Name, Entry.Enum->GetNameStringByValue(static_cast<int64>(Value.Get())));
			break;
		case EBFTuningKind::Numbers:
			Json.WriteObjectStart(Name);
			for (int32 Index = 0; Index < Entry.Components.Num(); ++Index)
			{
				Json.WriteRawJSONValue(Entry.Components[Index]->GetName(), BFTuningRules::FormatExactly(Value.Get(Index), Entry.IsFloat(Index)));
			}
			Json.WriteObjectEnd();
			break;
		default:
			Json.WriteRawJSONValue(Name, BFTuningRules::FormatExactly(Value.Get(), Entry.IsFloat(0)));
			break;
		}
	}
}

FBFTuningSession::FBFTuningSession()
	: SaveGuard(FBFTuningSaveGuard::FBFPutOriginalsBack::CreateRaw(this, &FBFTuningSession::PutOriginalsBack), FBFTuningSaveGuard::FBFApplyAgain::CreateRaw(this, &FBFTuningSession::ApplyAgain))
{
}

FBFTuningSession::~FBFTuningSession()
{
	OnValueChanged.Clear();
	RevertAll();
}

bool FBFTuningSession::Set(const FBFTuningEntry& Entry, FBFTuningValue Value)
{
	FBFTuningValue Current;
	if (!Entry.CanTune() || !Entry.Read(Current) || Current.Numbers.Num() != Value.Numbers.Num())
	{
		return false;
	}
	const FString Id = Entry.GetId();
	const int32 Index = Changes.IndexOfByPredicate([&Id](const FBFTuningChange& Change) { return Change.Entry.GetId() == Id; });
	const FBFTuningValue Original = Index == INDEX_NONE ? Current : Changes[Index].From;
	if (Entry.Min.IsSet() && Entry.Kind != EBFTuningKind::Bool && Entry.Kind != EBFTuningKind::Enum)
	{
		for (double& Number : Value.Numbers)
		{
			Number = FMath::Max(Number, Entry.Min.GetValue());
		}
	}
	// What the memory took: a float holds the number as near as it can.
	Entry.Write(Value);
	Entry.Read(Value);
	if (Value == Current)
	{
		return false;
	}
	if (Value == Original)
	{
		Changes.RemoveAt(Index);
	}
	else if (Index == INDEX_NONE)
	{
		Changes.Add({ Entry, Original, Value, TStrongObjectPtr<UObject>(Entry.Object.Get()) });
	}
	else
	{
		Changes[Index].To = Value;
	}
	OnValueChanged.Broadcast(Entry);
	return true;
}

bool FBFTuningSession::Revert(const FString& Id)
{
	const FBFTuningChange* Change = Find(Id);
	if (!Change)
	{
		return false;
	}
	const FBFTuningChange Reverted = *Change;
	Changes.RemoveAll([&Id](const FBFTuningChange& Candidate) { return Candidate.Entry.GetId() == Id; });
	Reverted.Entry.Write(Reverted.From);
	OnValueChanged.Broadcast(Reverted.Entry);
	return true;
}

void FBFTuningSession::RevertAll()
{
	const int32 Count = Changes.Num();
	while (!Changes.IsEmpty())
	{
		Revert(FString(Changes.Last().Entry.GetId()));
	}
	UE_CLOG(Count > 0, LogBFTuning, Log, TEXT("BFTuning reverted values=%d"), Count);
}

const FBFTuningChange* FBFTuningSession::Find(const FString& Id) const
{
	return Changes.FindByPredicate([&Id](const FBFTuningChange& Change) { return Change.Entry.GetId() == Id; });
}

FBFTuningValue FBFTuningSession::GetOriginal(const FBFTuningEntry& Entry) const
{
	if (const FBFTuningChange* Change = Find(Entry.GetId()))
	{
		return Change->From;
	}
	FBFTuningValue Value;
	Entry.Read(Value);
	return Value;
}

FString FBFTuningSession::ToJson(const FBFTuningExportInfo& Info) const
{
	FString Text;
	if (Changes.IsEmpty())
	{
		return Text;
	}
	const TSharedRef<FTuningJsonWriter> Json = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Text);
	Json->WriteObjectStart();
	Json->WriteValue(TEXT("commit"), Info.Commit);
	Json->WriteValue(TEXT("exportedAt"), Info.ExportedAt);
	Json->WriteValue(TEXT("memo"), Info.Memo);
	Json->WriteValue(TEXT("cheats"), Info.Cheats);
	Json->WriteArrayStart(TEXT("changes"));
	for (const FBFTuningChange& Change : Changes)
	{
		Json->WriteObjectStart();
		Json->WriteValue(TEXT("asset"), Change.Entry.Asset);
		Json->WriteValue(TEXT("property"), Change.Entry.Property);
		WriteValue(*Json, TEXT("from"), Change.Entry, Change.From);
		WriteValue(*Json, TEXT("to"), Change.Entry, Change.To);
		if (!Change.Entry.Unit.IsEmpty())
		{
			Json->WriteValue(TEXT("unit"), Change.Entry.Unit);
		}
		Json->WriteObjectEnd();
	}
	Json->WriteArrayEnd();
	Json->WriteObjectEnd();
	Json->Close();
	return Text;
}

bool FBFTuningSession::PutOriginalsBack(const UPackage& Package) const
{
	bool bAny = false;
	for (const FBFTuningChange& Change : Changes)
	{
		if (Change.Object && Change.Object->GetPackage() == &Package)
		{
			Change.Entry.Write(Change.From);
			bAny = true;
		}
	}
	return bAny;
}

void FBFTuningSession::ApplyAgain(const UPackage& Package) const
{
	for (const FBFTuningChange& Change : Changes)
	{
		if (Change.Object && Change.Object->GetPackage() == &Package)
		{
			Change.Entry.Write(Change.To);
		}
	}
}

namespace BFTuningRules
{
	double GetStep(double Original, bool bInteger)
	{
		const double Target = FMath::Abs(Original) * 0.01;
		if (Target <= 0.0)
		{
			return bInteger ? 1.0 : 0.0;
		}
		const double Power = FMath::Pow(10.0, FMath::FloorToDouble(FMath::LogX(10.0, Target) + UE_DOUBLE_KINDA_SMALL_NUMBER));
		double Step = Power;
		for (const double Factor : { 2.0, 5.0, 10.0 })
		{
			if (FMath::Abs(Power * Factor - Target) < FMath::Abs(Step - Target))
			{
				Step = Power * Factor;
			}
		}
		return bInteger ? FMath::Max(FMath::RoundToDouble(Step), 1.0) : Step;
	}

	TOptional<FVector2d> GetSliderRange(TOptional<double> Min, TOptional<double> Max, double Original)
	{
		if (Min.IsSet() && Max.IsSet())
		{
			return FVector2d(Min.GetValue(), Max.GetValue());
		}
		if (Original == 0.0)
		{
			return {};
		}
		const double Far = Original * 2.0;
		return FVector2d(Min.Get(FMath::Min(0.0, Far)), Max.Get(FMath::Max(0.0, Far)));
	}

	FString FormatNumber(double Number)
	{
		FString Text = FString::Printf(TEXT("%.7g"), Number == 0.0 ? 0.0 : Number);
		return Text.Contains(TEXT("e")) ? FString::SanitizeFloat(Number, 0) : Text;
	}

	FString FormatExactly(double Number, bool bFloat)
	{
		FString Text;
		for (int32 Digits = 7; Digits <= 17; ++Digits)
		{
			Text = FString::Printf(TEXT("%.*g"), Digits, Number == 0.0 ? 0.0 : Number);
			const double Read = FCString::Atod(*Text);
			if (bFloat ? static_cast<float>(Read) == static_cast<float>(Number) : Read == Number)
			{
				break;
			}
		}
		return Text;
	}

	FString FormatValue(const FBFTuningEntry& Entry, const FBFTuningValue& Value)
	{
		switch (Entry.Kind)
		{
		case EBFTuningKind::Bool:
			return Value.Get() != 0.0 ? TEXT("켬") : TEXT("끔");
		case EBFTuningKind::Enum:
			return BFTuningCatalog::GetEnumName(*Entry.Enum, static_cast<int64>(Value.Get()));
		case EBFTuningKind::ReadOnly:
			return Entry.ReadOnlyText;
		default:
			return FString::JoinBy(Value.Numbers, TEXT(", "), &FormatNumber);
		}
	}
}
