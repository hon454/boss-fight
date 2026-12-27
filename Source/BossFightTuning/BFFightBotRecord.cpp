#include "BFFightBotRecord.h"

#include "BFFightBotRules.h"
#include "Policies/PrettyJsonPrintPolicy.h"
#include "Serialization/JsonWriter.h"

void FBFFightBotFight::Count(const FBFFightBotLook& Before, const FBFFightBotLook& Now)
{
	if (!Result.IsEmpty())
	{
		return;
	}
	if (Now.BossAttack != Before.BossAttack && !Now.BossAttack.IsEmpty())
	{
		++Attacks.FindOrAdd(Now.BossAttack);
	}
	HitsLanded += Now.BossHP < Before.BossHP ? 1 : 0;
	HitsTaken += Now.bReacting && !Before.bReacting ? 1 : 0;
	Dodges += Now.bDodging && !Before.bDodging ? 1 : 0;
	LowestPlayerHP = FMath::Min(LowestPlayerHP, Now.PlayerHP);
}

void FBFFightBotFight::AddFrame(uint64 Frame, float Ms, const FString& Attack, double AttackSeconds)
{
	if (Ms > BFFightBotRules::HitchMs)
	{
		FBFFightBotHitch& Hitch = Hitches.AddDefaulted_GetRef();
		Hitch.Frame = Frame;
		Hitch.Seconds = Seconds;
		Hitch.Ms = Ms;
		Hitch.Attack = Attack;
		Hitch.AttackSeconds = AttackSeconds;
	}
	FrameMs.Add(Ms);
	Seconds += Ms / 1000.0;
}

FString FBFFightBotRecord::ToJson() const
{
	FString Text;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Text);
	const auto WriteNumber = [&Writer](const TCHAR* Name, double Value) { Writer->WriteRawJSONValue(Name, FString::Printf(TEXT("%.2f"), Value)); };
	const auto WriteTexts = [&Writer](const TCHAR* Name, const TMap<FString, FString>& Texts)
	{
		Writer->WriteObjectStart(Name);
		for (const TPair<FString, FString>& Pair : Texts)
		{
			Writer->WriteValue(Pair.Key, Pair.Value);
		}
		Writer->WriteObjectEnd();
	};
	Writer->WriteObjectStart();
	Writer->WriteValue(TEXT("result"), Result);
	Writer->WriteValue(TEXT("commit"), Commit);
	Writer->WriteValue(TEXT("note"), Note);
	Writer->WriteValue(TEXT("startedAt"), StartedAt);
	WriteTexts(TEXT("settings"), Settings);
	Writer->WriteArrayStart(TEXT("fights"));
	for (int32 Index = 0; Index < Fights.Num(); ++Index)
	{
		const FBFFightBotFight& Fight = Fights[Index];
		Writer->WriteObjectStart();
		Writer->WriteValue(TEXT("fight"), Index + 1);
		Writer->WriteValue(TEXT("mortal"), Fight.bMortal);
		Writer->WriteValue(TEXT("result"), Fight.Result);
		WriteNumber(TEXT("seconds"), Fight.Seconds);
		Writer->WriteValue(TEXT("frames"), Fight.FrameMs.Num());
		WriteNumber(TEXT("averageFps"), Fight.Seconds > 0.0 ? Fight.FrameMs.Num() / Fight.Seconds : 0.0);
		WriteNumber(TEXT("onePercentLowFps"), BFFightBotRules::GetOnePercentLow(Fight.FrameMs));
		Writer->WriteValue(TEXT("hitsLanded"), Fight.HitsLanded);
		Writer->WriteValue(TEXT("hitsTaken"), Fight.HitsTaken);
		Writer->WriteValue(TEXT("dodges"), Fight.Dodges);
		WriteNumber(TEXT("lowestPlayerHP"), Fight.LowestPlayerHP);
		Writer->WriteObjectStart(TEXT("attacks"));
		for (const TPair<FString, int32>& Attack : Fight.Attacks)
		{
			Writer->WriteValue(Attack.Key, Attack.Value);
		}
		Writer->WriteObjectEnd();
		Writer->WriteValue(TEXT("hitchCount"), Fight.Hitches.Num());
		Writer->WriteArrayStart(TEXT("hitches"));
		for (const FBFFightBotHitch& Hitch : Fight.Hitches)
		{
			Writer->WriteObjectStart();
			Writer->WriteValue(TEXT("frame"), static_cast<int64>(Hitch.Frame));
			WriteNumber(TEXT("seconds"), Hitch.Seconds);
			WriteNumber(TEXT("ms"), Hitch.Ms);
			Writer->WriteValue(TEXT("attack"), Hitch.Attack);
			WriteNumber(TEXT("attackSeconds"), Hitch.AttackSeconds);
			Writer->WriteObjectEnd();
		}
		Writer->WriteArrayEnd();
		Writer->WriteObjectEnd();
	}
	Writer->WriteArrayEnd();
	Writer->WriteValue(TEXT("unusedAttacks"), UnusedAttacks);
	if (!Stall.IsEmpty())
	{
		WriteTexts(TEXT("stall"), Stall);
	}
	Writer->WriteObjectEnd();
	Writer->Close();
	return Text;
}
