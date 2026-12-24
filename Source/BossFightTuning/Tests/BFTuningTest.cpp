#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemGlobals.h"
#include "BFTuningNames.h"
#include "BFTuningSession.h"
#include "BossFightTuning.h"
#include "Combat/BFHitFeelSettings.h"
#include "Dom/JsonObject.h"
#include "GameplayCueManager.h"
#include "GameplayCueSet.h"
#include "GameplayEffect.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/BFTestTuningAsset.h"
#include "Tests/BFTestWorld.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include <cmath>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningCatalogTest, "BossFight.Tuning.Catalog", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningCueAssetsTest, "BossFight.Tuning.CueAssets", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningNamesTest, "BossFight.Tuning.Names", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningSearchTest, "BossFight.Tuning.Search", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningRulesTest, "BossFight.Tuning.Rules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningSessionTest, "BossFight.Tuning.ChangeAndRevert", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningJsonTest, "BossFight.Tuning.Json", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningSaveTest, "BossFight.Tuning.SaveWritesTheOriginal", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFTuningTestData
{
	const FBFTuningEntry* Find(const TArray<FBFTuningEntry>& Entries, const TCHAR* Property)
	{
		return Entries.FindByPredicate([Property](const FBFTuningEntry& Entry) { return Entry.Property == Property; });
	}

	// The timing of a class the panel does not know is unknown, and its values can be tuned.
	struct FTuningScene
	{
		FTuningScene()
		{
			Asset = NewObject<UBFTestTuningAsset>();
			BFTuningCatalog::AddAsset(*Asset, Entries);
		}

		const FBFTuningEntry& Entry(const TCHAR* Property) const
		{
			const FBFTuningEntry* Found = Find(Entries, Property);
			checkf(Found, TEXT("No entry %s"), Property);
			return *Found;
		}

		UBFTestTuningAsset* Asset = nullptr;
		TArray<FBFTuningEntry> Entries;
	};

	FBFTuningValue Vector(double X, double Y, double Z)
	{
		FBFTuningValue Value;
		Value.Numbers = { X, Y, Z };
		return Value;
	}
}

bool FBFTuningCatalogTest::RunTest(const FString& Parameters)
{
	using namespace BFTuningTestData;
	const FTuningScene Scene;
	struct FCase
	{
		const TCHAR* Property;
		EBFTuningKind Kind;
	};
	const FCase Cases[] = {
		{ TEXT("Seconds"), EBFTuningKind::Number }, { TEXT("Count"), EBFTuningKind::Integer }, { TEXT("bEnabled"), EBFTuningKind::Bool }, { TEXT("Grade"), EBFTuningKind::Enum },
		{ TEXT("Offset"), EBFTuningKind::Numbers }, { TEXT("Color"), EBFTuningKind::Numbers }, { TEXT("Part.Radius"), EBFTuningKind::Number }, { TEXT("Part.Bone"), EBFTuningKind::ReadOnly },
		{ TEXT("Parts[0].Radius"), EBFTuningKind::Number }, { TEXT("Parts[1].Radius"), EBFTuningKind::Number }, { TEXT("ByGrade[Stagger]"), EBFTuningKind::Number },
		{ TEXT("ByGrade[Faceplant]"), EBFTuningKind::Number }, { TEXT("Words"), EBFTuningKind::ReadOnly }, { TEXT("Tag"), EBFTuningKind::ReadOnly }, { TEXT("Reference"), EBFTuningKind::ReadOnly },
	};
	for (const FCase& Case : Cases)
	{
		const FBFTuningEntry* Entry = Find(Scene.Entries, Case.Property);
		if (TestNotNull(FString::Printf(TEXT("%s is in the catalog"), Case.Property), Entry))
		{
			TestEqual(FString::Printf(TEXT("%s has its kind"), Case.Property), static_cast<int32>(Entry->Kind), static_cast<int32>(Case.Kind));
			TestEqual(FString::Printf(TEXT("%s can be tuned unless it is read only"), Case.Property), Entry->CanTune(), Case.Kind != EBFTuningKind::ReadOnly);
		}
	}
	TestNull(TEXT("A property that the editor cannot edit stays out"), Find(Scene.Entries, TEXT("NotEditable")));
	TestNull(TEXT("The engine's own data asset properties stay out"), Find(Scene.Entries, TEXT("NativeClass")));
	TestEqual(TEXT("Besides these only the bones of the two array elements are in the catalog"), Scene.Entries.Num(), static_cast<int32>(UE_ARRAY_COUNT(Cases)) + 2);

	FBFTuningValue Value;
	TestTrue(TEXT("An array element reads"), Scene.Entry(TEXT("Parts[1].Radius")).Read(Value) && Value.Get() == 10.0);
	Scene.Entry(TEXT("Parts[1].Radius")).Write(FBFTuningValue(25.0));
	TestEqual(TEXT("An array element is written in its own place"), Scene.Asset->Parts[1].Radius, 25.f);
	TestEqual(TEXT("The other element stays"), Scene.Asset->Parts[0].Radius, 10.f);
	Scene.Entry(TEXT("ByGrade[Faceplant]")).Write(FBFTuningValue(7.0));
	TestEqual(TEXT("A map value is written under its key"), Scene.Asset->ByGrade[EBFHitGrade::Faceplant], 7.f);
	Scene.Entry(TEXT("Offset")).Write(Vector(4.0, 5.0, 6.0));
	TestEqual(TEXT("A vector is written"), Scene.Asset->Offset, FVector(4.0, 5.0, 6.0));
	Scene.Entry(TEXT("Grade")).Write(FBFTuningValue(static_cast<double>(EBFHitGrade::LargeBlow)));
	TestEqual(TEXT("An enum is written"), static_cast<int32>(Scene.Asset->Grade), static_cast<int32>(EBFHitGrade::LargeBlow));
	TestFalse(TEXT("A read only value is not written"), Scene.Entry(TEXT("Part.Bone")).Write(FBFTuningValue(1.0)));

	const FBFTuningEntry& Seconds = Scene.Entry(TEXT("Seconds"));
	TestTrue(TEXT("The limits and the unit come from the property"), Seconds.Min.Get(-1.0) == 0.0 && Seconds.Max.Get(-1.0) == 1.0 && Seconds.Unit == TEXT("s"));
	TestTrue(TEXT("A map value takes the limits of the map"), Scene.Entry(TEXT("ByGrade[Stagger]")).Min.Get(-1.0) == 0.0);

	Scene.Asset->Parts.SetNum(1);
	TestFalse(TEXT("A value whose element is gone does not read"), Scene.Entry(TEXT("Parts[1].Radius")).Read(Value));
	return true;
}

bool FBFTuningCueAssetsTest::RunTest(const FString& Parameters)
{
	UGameplayCueSet* Cues = UAbilitySystemGlobals::Get().GetGameplayCueManager()->GetRuntimeCueSet();
	if (!TestTrue(TEXT("There are cues"), Cues && !Cues->GameplayCueData.IsEmpty()))
	{
		return false;
	}
	for (FGameplayCueNotifyData& Cue : Cues->GameplayCueData)
	{
		Cue.LoadedGameplayCueClass = nullptr;
	}
	FBFTestWorld World;
	const TArray<UObject*> Assets = BFTuningCatalog::FindAssets(*World.Get());
	TestTrue(TEXT("The settings of a cue that has not run yet are in the catalog"), Assets.ContainsByPredicate([](const UObject* Asset) { return Asset->IsA<UBFHitFeelSettings>(); }));
	return true;
}

bool FBFTuningNamesTest::RunTest(const FString& Parameters)
{
	using namespace BFTuningTestData;
	UBFHitFeelSettings* HitFeel = LoadObject<UBFHitFeelSettings>(nullptr, TEXT("/Game/_BossFight/Shared/DA_HitFeel.DA_HitFeel"));
	if (!TestNotNull(TEXT("DA_HitFeel loads"), HitFeel))
	{
		return false;
	}
	TArray<FBFTuningEntry> Entries;
	BFTuningCatalog::AddAsset(*HitFeel, Entries);
	for (const UClass* EffectClass : { LoadClass<UGameplayEffect>(nullptr, TEXT("/Game/_BossFight/Player/Data/GE_Player_InitAttributes.GE_Player_InitAttributes_C")),
		LoadClass<UGameplayEffect>(nullptr, TEXT("/Game/_BossFight/Dragon/Data/GE_Dragon_InitAttributes.GE_Dragon_InitAttributes_C")) })
	{
		BFTuningCatalog::AddAttributes(const_cast<UClass*>(EffectClass), Entries);
	}
	for (const TCHAR* Path : { TEXT("/Game/_BossFight/Player/Data/DA_Combat.DA_Combat"), TEXT("/Game/_BossFight/Player/Data/DA_PlayerMovement.DA_PlayerMovement"),
		TEXT("/Game/_BossFight/Player/Data/DA_LockOn.DA_LockOn"), TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Combat.DA_Dragon_Combat") })
	{
		UObject* Asset = LoadObject<UDataAsset>(nullptr, Path);
		if (TestNotNull(Path, Asset))
		{
			BFTuningCatalog::AddAsset(*Asset, Entries);
		}
	}
	const TPair<const TCHAR*, EBFTuningCategory> Dials[] = {
		{ TEXT("플레이어 최대 HP"), EBFTuningCategory::Player }, { TEXT("플레이어 최대 Stamina"), EBFTuningCategory::Player }, { TEXT("달리기 속도"), EBFTuningCategory::Player },
		{ TEXT("질주 속도"), EBFTuningCategory::Player }, { TEXT("선입력 시간"), EBFTuningCategory::Player }, { TEXT("공격 중 회전 속도"), EBFTuningCategory::Player },
		{ TEXT("드래곤 최대 HP"), EBFTuningCategory::Dragon }, { TEXT("드래곤 공격력"), EBFTuningCategory::Dragon }, { TEXT("공격 뒤 쉬는 시간"), EBFTuningCategory::Dragon },
		{ TEXT("다가와 멈추는 거리"), EBFTuningCategory::Dragon }, { TEXT("록온 회전 속도, 가까이"), EBFTuningCategory::Camera }, { TEXT("록온 회전 속도, 멀리"), EBFTuningCategory::Camera },
		{ TEXT("히트스톱, 약"), EBFTuningCategory::HitFeel }, { TEXT("히트스톱, 중"), EBFTuningCategory::HitFeel }, { TEXT("히트스톱 중의 느려짐"), EBFTuningCategory::HitFeel },
		{ TEXT("맞은 몸의 흔들림 폭"), EBFTuningCategory::HitFeel },
	};
	for (const TPair<const TCHAR*, EBFTuningCategory>& Dial : Dials)
	{
		const FBFTuningEntry* Entry = Entries.FindByPredicate([&Dial](const FBFTuningEntry& Candidate) { return Candidate.Label == Dial.Key; });
		if (TestNotNull(FString::Printf(TEXT("The dial %s points at a value"), Dial.Key), Entry))
		{
			TestTrue(FString::Printf(TEXT("%s is in its group and can be tuned"), Dial.Key), Entry->Category == Dial.Value && Entry->CanTune());
		}
	}
	TestEqual(TEXT("Six dials are pinned at first"), BFTuningNames::GetFirstPins(Entries).Num(), 6);

	const FBFTuningEntry* Blend = Entries.FindByPredicate([](const FBFTuningEntry& Entry) { return Entry.Property.Contains(TEXT("BlendSeconds")); });
	TestTrue(TEXT("A transition time cannot be tuned and says why"), Blend && !Blend->CanTune() && Blend->Timing == EBFTuningTiming::Never && !Blend->Note.IsEmpty());
	TestEqual(TEXT("An enum value has the glossary's name"), BFTuningCatalog::GetEnumName(*StaticEnum<EBFHitGrade>(), static_cast<int64>(EBFHitGrade::LargeBlow)), FString(TEXT("날려감")));
	return true;
}

bool FBFTuningSearchTest::RunTest(const FString& Parameters)
{
	FBFTuningEntry Entry;
	Entry.Asset = TEXT("/Game/_BossFight/Player/Data/DA_Combat");
	Entry.Property = TEXT("InputBufferSeconds");
	Entry.Label = TEXT("선입력 시간");
	const TPair<const TCHAR*, bool> Cases[] = { { TEXT(""), true }, { TEXT("선입력"), true }, { TEXT("buffer"), true }, { TEXT("combat seconds"), true }, { TEXT("시간 DA_"), true },
		{ TEXT("combat stamina"), false }, { TEXT("Player/Data"), false } };
	for (const TPair<const TCHAR*, bool>& Case : Cases)
	{
		TestEqual(FString::Printf(TEXT("The search '%s'"), Case.Key), BFTuningCatalog::Matches(Entry, Case.Key), Case.Value);
	}
	return true;
}

bool FBFTuningRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFTuningRules;
	const TPair<double, double> Steps[] = { { 0.35, 0.002 }, { 1.5, 0.01 }, { 0.07, 0.0005 }, { 671.0, 5.0 }, { 5000.0, 50.0 }, { -200.0, 2.0 }, { 0.0, 0.0 } };
	for (const TPair<double, double>& Case : Steps)
	{
		TestEqual(FString::Printf(TEXT("The step of %g"), Case.Key), GetStep(Case.Key, false), Case.Value, 1e-9);
	}
	TestEqual(TEXT("A whole number steps by 1"), GetStep(4.0, true), 1.0);

	TestTrue(TEXT("The asset's limits are the slider's"), GetSliderRange(1.0, 5.0, 2.0).Get(FVector2d::ZeroVector) == FVector2d(1.0, 5.0));
	TestTrue(TEXT("Without a maximum the slider ends at twice the value"), GetSliderRange(0.5, {}, 2.0).Get(FVector2d::ZeroVector) == FVector2d(0.5, 4.0));
	TestTrue(TEXT("A negative value slides down to twice itself"), GetSliderRange({}, {}, -10.0).Get(FVector2d::ZeroVector) == FVector2d(-20.0, 0.0));
	TestFalse(TEXT("Zero without limits has no slider"), GetSliderRange(0.0, {}, 0.0).IsSet());

	TestEqual(TEXT("A float shows the number that was typed"), FormatNumber(0.35f), FString(TEXT("0.35")));
	TestEqual(TEXT("A whole number has no point"), FormatNumber(5000.0), FString(TEXT("5000")));
	TestEqual(TEXT("Zero has no sign"), FormatNumber(-0.0), FString(TEXT("0")));

	TestEqual(TEXT("A float is written as short as it reads back"), FormatExactly(0.35f, true), FString(TEXT("0.35")));
	TestTrue(TEXT("The same number in a double keeps its digits"), FCString::Atod(*FormatExactly(0.35f, false)) == static_cast<double>(0.35f));
	const float Near = std::nextafter(0.1234567f, 1.f);
	TestTrue(TEXT("Two floats next to each other are written apart"), FCString::Atof(*FormatExactly(Near, true)) == Near && FCString::Atof(*FormatExactly(0.1234567f, true)) == 0.1234567f);
	TestTrue(TEXT("A double reads back whole"), FCString::Atod(*FormatExactly(1234.56789012345, false)) == 1234.56789012345);
	return true;
}

bool FBFTuningSessionTest::RunTest(const FString& Parameters)
{
	using namespace BFTuningTestData;
	const FTuningScene Scene;
	int32 Broadcasts = 0;
	{
		FBFTuningSession Session;
		Session.OnValueChanged.AddLambda([&Broadcasts](const FBFTuningEntry&) { ++Broadcasts; });
		const FBFTuningEntry& Seconds = Scene.Entry(TEXT("Seconds"));

		TestTrue(TEXT("A new value is taken"), Session.Set(Seconds, FBFTuningValue(0.3)));
		TestEqual(TEXT("The asset has it"), Scene.Asset->Seconds, 0.3f);
		TestFalse(TEXT("The same value again is no change"), Session.Set(Seconds, FBFTuningValue(0.3)));
		Session.Set(Seconds, FBFTuningValue(0.2));
		TestTrue(TEXT("Two changes of one value count once, from the first original"), Session.GetChanges().Num() == 1 && FMath::IsNearlyEqual(Session.GetChanges()[0].From.Get(), 0.35, 1e-6));
		Session.Set(Seconds, FBFTuningValue(-1.0));
		TestEqual(TEXT("The asset's minimum holds"), Scene.Asset->Seconds, 0.f);
		Session.Set(Seconds, FBFTuningValue(3.0));
		TestEqual(TEXT("The number box may pass the maximum"), Scene.Asset->Seconds, 3.f);
		Session.Set(Seconds, FBFTuningValue(0.35));
		TestEqual(TEXT("A value back at the original is no change"), Session.GetChanges().Num(), 0);
		TestEqual(TEXT("Every new value is told once"), Broadcasts, 5);

		Session.Set(Seconds, FBFTuningValue(0.1));
		Session.Set(Scene.Entry(TEXT("bEnabled")), FBFTuningValue(1.0));
		Session.Set(Scene.Entry(TEXT("Offset")), Vector(9.0, 2.0, 3.0));
		TestTrue(TEXT("One value goes back"), Session.Revert(Scene.Entry(TEXT("bEnabled")).GetId()));
		TestTrue(TEXT("Its asset value too, and the others stay"), !Scene.Asset->bEnabled && Scene.Asset->Seconds == 0.1f && Session.GetChanges().Num() == 2);
		Session.RevertAll();
		TestTrue(TEXT("All go back"), Session.GetChanges().IsEmpty() && Scene.Asset->Seconds == 0.35f && Scene.Asset->Offset == FVector(1.0, 2.0, 3.0));

		TestFalse(TEXT("A read only value is not taken"), Session.Set(Scene.Entry(TEXT("Part.Bone")), FBFTuningValue(1.0)));
		Session.Set(Scene.Entry(TEXT("Count")), FBFTuningValue(9.0));
		TestFalse(TEXT("A change does not mark the package for saving"), Scene.Asset->GetPackage()->IsDirty());
	}
	TestEqual(TEXT("The end of the session puts the original back"), Scene.Asset->Count, 4);
	return true;
}

bool FBFTuningJsonTest::RunTest(const FString& Parameters)
{
	using namespace BFTuningTestData;
	const FTuningScene Scene;
	FBFTuningSession Session;
	const FBFTuningExportInfo Info = { TEXT("a0d2678"), TEXT("2026-12-24T21:40:00+09:00"), TEXT("쉬는 \"시간\""), { TEXT("무적: 피해 없음") } };
	TestTrue(TEXT("Without a change there is nothing to export"), Session.ToJson(Info).IsEmpty());

	Session.Set(Scene.Entry(TEXT("Seconds")), FBFTuningValue(0.3));
	Session.Set(Scene.Entry(TEXT("bEnabled")), FBFTuningValue(1.0));
	Session.Set(Scene.Entry(TEXT("Grade")), FBFTuningValue(static_cast<double>(EBFHitGrade::LargeBlow)));
	Session.Set(Scene.Entry(TEXT("Offset")), Vector(1.0, 2.5, 1234.56789012345));
	const FString Text = Session.ToJson(Info);
	TestTrue(TEXT("A float is written as it reads, not with its rounding error"), Text.Contains(TEXT("0.35,")) && Text.Contains(TEXT("0.3,")) && !Text.Contains(TEXT("0.34999")));

	TSharedPtr<FJsonObject> Json;
	if (!TestTrue(TEXT("The text is JSON"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) && Json))
	{
		return false;
	}
	TestTrue(TEXT("The head is there"), Json->GetStringField(TEXT("commit")) == Info.Commit && Json->GetStringField(TEXT("exportedAt")) == Info.ExportedAt
		&& Json->GetStringField(TEXT("memo")) == Info.Memo && Json->GetArrayField(TEXT("cheats"))[0]->AsString() == Info.Cheats[0]);
	const TArray<TSharedPtr<FJsonValue>>& Changes = Json->GetArrayField(TEXT("changes"));
	if (!TestEqual(TEXT("Only the changes are there"), Changes.Num(), 4))
	{
		return false;
	}
	const TSharedPtr<FJsonObject> Seconds = Changes[0]->AsObject();
	TestTrue(TEXT("A number has its asset, property, both values and unit"), Seconds->GetStringField(TEXT("asset")) == Scene.Asset->GetPackage()->GetName()
		&& Seconds->GetStringField(TEXT("property")) == TEXT("Seconds") && Seconds->GetNumberField(TEXT("from")) == 0.35 && Seconds->GetNumberField(TEXT("to")) == 0.3
		&& Seconds->GetStringField(TEXT("unit")) == TEXT("s"));
	TestTrue(TEXT("A bool is a bool, and has no unit"), Changes[1]->AsObject()->GetBoolField(TEXT("to")) && !Changes[1]->AsObject()->HasField(TEXT("unit")));
	TestEqual(TEXT("An enum has the name from the code"), Changes[2]->AsObject()->GetStringField(TEXT("to")), FString(TEXT("LargeBlow")));
	TestEqual(TEXT("A vector has its components"), Changes[3]->AsObject()->GetObjectField(TEXT("to"))->GetNumberField(TEXT("Y")), 2.5);
	TestTrue(TEXT("A component of double keeps every digit"), Changes[3]->AsObject()->GetObjectField(TEXT("to"))->GetNumberField(TEXT("Z")) == 1234.56789012345);
	return true;
}

bool FBFTuningSaveTest::RunTest(const FString& Parameters)
{
	constexpr float Original = 0.123456f;
	constexpr float Tuned = 0.654321f;
	const FString File = FPaths::ProjectSavedDir() / TEXT("Tuning/BFTuningSaveTest.uasset");
	UPackage* Package = CreatePackage(TEXT("/Temp/BFTuningSaveTest"));
	UBFTestTuningAsset* Asset = NewObject<UBFTestTuningAsset>(Package, TEXT("BFTuningSaveTest"), RF_Public | RF_Standalone);
	Asset->Seconds = Original;
	TArray<FBFTuningEntry> Entries;
	BFTuningCatalog::AddAsset(*Asset, Entries);

	const auto Save = [Package, Asset, &File]()
	{
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.SaveFlags = SAVE_NoError;
		return UPackage::SavePackage(Package, Asset, *File, Args);
	};
	const auto FileHas = [&File](float Number)
	{
		TArray<uint8> Bytes;
		FFileHelper::LoadFileToArray(Bytes, *File);
		const uint8* Pattern = reinterpret_cast<const uint8*>(&Number);
		for (int32 Index = 0; Index + 4 <= Bytes.Num(); ++Index)
		{
			if (FMemory::Memcmp(&Bytes[Index], Pattern, 4) == 0)
			{
				return true;
			}
		}
		return false;
	};
	{
		FBFTuningSession Session;
		Session.Set(*BFTuningTestData::Find(Entries, TEXT("Seconds")), FBFTuningValue(Tuned));
		TestTrue(TEXT("The package saves"), Save());
		TestTrue(TEXT("The file has the original"), FileHas(Original));
		TestFalse(TEXT("The file has no tuned value"), FileHas(Tuned));
		TestEqual(TEXT("The game goes on with the tuned value"), Asset->Seconds, Tuned);
		TestEqual(TEXT("The change is still a change"), Session.GetChanges().Num(), 1);
	}
	Asset->Seconds = Tuned;
	TestTrue(TEXT("Without a session the same search finds the value"), Save() && FileHas(Tuned));
	Asset->ClearFlags(RF_Public | RF_Standalone);
	Package->SetDirtyFlag(false);
	IFileManager::Get().Delete(*File);
	return true;
}

#endif
