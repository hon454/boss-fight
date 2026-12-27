#include "BFTuningCatalog.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystemGlobals.h"
#include "Algo/AllOf.h"
#include "Algo/Count.h"
#include "Animation/AnimSequence.h"
#include "BFTuningNames.h"
#include "BossFightTuning.h"
#include "Character/BFCharacterBase.h"
#include "Engine/Blueprint.h"
#include "Engine/DataAsset.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayCueManager.h"
#include "GameplayCueSet.h"
#include "GameplayEffect.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

namespace
{
	const FString ProjectContent = TEXT("/Game/_BossFight/");
	const FString TrialFolder = TEXT("/Trial/");

	// The values of the camera rigs that are tuned. Only the camera folder of the game knows the classes of the camera plugin.
	struct FRigValue
	{
		FName NodeClass;
		TArray<FName> Path;
		TOptional<double> Min;
		TOptional<double> Max;
	};

	const TArray<FRigValue>& GetRigValues()
	{
		static const TArray<FRigValue> Values = {
			{ TEXT("FieldOfViewCameraNode"), { TEXT("FieldOfView"), TEXT("Value") }, 5.0, 170.0 },
			{ TEXT("BoomArmCameraNode"), { TEXT("BoomOffset"), TEXT("Value"), TEXT("X") } },
			{ TEXT("BoomArmCameraNode"), { TEXT("BoomOffset"), TEXT("Value"), TEXT("Z") } },
			{ TEXT("PanningFramingCameraNode"), { TEXT("IdealFramingLocation"), TEXT("Value"), TEXT("Y") }, 0.0, 1.0 },
		};
		return Values;
	}

	struct FWalk
	{
		UObject& Object;
		TArray<FBFTuningEntry>& Entries;
		TArray<FBFTuningStep> Path;
		FString Name;
		const FProperty* MetaProperty = nullptr;
	};

	TArray<const FNumericProperty*> FindComponents(const UScriptStruct& Struct)
	{
		static const TMap<FName, TArray<FName>> NumberStructs = {
			{ TEXT("Vector"), { TEXT("X"), TEXT("Y"), TEXT("Z") } },
			{ TEXT("Vector3f"), { TEXT("X"), TEXT("Y"), TEXT("Z") } },
			{ TEXT("Vector2D"), { TEXT("X"), TEXT("Y") } },
			{ TEXT("Vector2f"), { TEXT("X"), TEXT("Y") } },
			{ TEXT("Vector4"), { TEXT("X"), TEXT("Y"), TEXT("Z"), TEXT("W") } },
			{ TEXT("Rotator"), { TEXT("Pitch"), TEXT("Yaw"), TEXT("Roll") } },
			{ TEXT("IntPoint"), { TEXT("X"), TEXT("Y") } },
			{ TEXT("IntVector"), { TEXT("X"), TEXT("Y"), TEXT("Z") } },
			{ TEXT("Color"), { TEXT("R"), TEXT("G"), TEXT("B"), TEXT("A") } },
			{ TEXT("LinearColor"), { TEXT("R"), TEXT("G"), TEXT("B"), TEXT("A") } },
		};
		TArray<const FNumericProperty*> Components;
		if (const TArray<FName>* Names = NumberStructs.Find(Struct.GetFName()))
		{
			for (const FName Name : *Names)
			{
				Components.Add(FindFProperty<FNumericProperty>(&Struct, Name));
			}
			Components.Remove(nullptr);
		}
		return Components;
	}

	// These hold more than numbers. A look at them is enough.
	bool IsShownWhole(const UScriptStruct& Struct)
	{
		static const TSet<FName> Whole = { TEXT("GameplayTag"), TEXT("GameplayTagContainer"), TEXT("RuntimeFloatCurve"), TEXT("SoftObjectPath"), TEXT("SlateBrush"), TEXT("SlateFontInfo"), TEXT("Guid") };
		return Whole.Contains(Struct.GetFName());
	}

	void ReadMetadata(const FProperty& Property, FBFTuningEntry& Entry)
	{
#if WITH_METADATA
		const auto ReadLimit = [&Property](const TCHAR* Key) { return Property.HasMetaData(Key) ? TOptional<double>(FCString::Atod(*Property.GetMetaData(Key))) : TOptional<double>(); };
		Entry.Min = ReadLimit(TEXT("ClampMin"));
		Entry.Max = ReadLimit(TEXT("ClampMax"));
		Entry.Unit = Property.HasMetaData(TEXT("ForceUnits")) ? Property.GetMetaData(TEXT("ForceUnits")) : Property.GetMetaData(TEXT("Units"));
#endif
	}

	void AddEntry(const FWalk& Walk, const FProperty& Property, const void* Memory)
	{
		FBFTuningEntry& Entry = Walk.Entries.AddDefaulted_GetRef();
		Entry.Object = &Walk.Object;
		Entry.Asset = Walk.Object.GetPackage()->GetName();
		Entry.Property = Walk.Name;
		Entry.Path = Walk.Path;
		ReadMetadata(Walk.MetaProperty ? *Walk.MetaProperty : Property, Entry);
		const FStructProperty* Struct = CastField<FStructProperty>(&Property);
		const FByteProperty* Byte = CastField<FByteProperty>(&Property);
		if (Struct && !FindComponents(*Struct->Struct).IsEmpty())
		{
			Entry.Kind = EBFTuningKind::Numbers;
			Entry.Components = FindComponents(*Struct->Struct);
		}
		else if (Property.IsA<FBoolProperty>())
		{
			Entry.Kind = EBFTuningKind::Bool;
		}
		else if (const FEnumProperty* Enum = CastField<FEnumProperty>(&Property))
		{
			Entry.Kind = EBFTuningKind::Enum;
			Entry.Enum = Enum->GetEnum();
		}
		else if (Byte && Byte->Enum)
		{
			Entry.Kind = EBFTuningKind::Enum;
			Entry.Enum = Byte->Enum;
		}
		else if (const FNumericProperty* Number = CastField<FNumericProperty>(&Property))
		{
			Entry.Kind = Number->IsInteger() ? EBFTuningKind::Integer : EBFTuningKind::Number;
		}
		else if (const FObjectPropertyBase* Reference = CastField<FObjectPropertyBase>(&Property))
		{
			Entry.ReadOnlyText = GetNameSafe(Reference->GetObjectPropertyValue(Memory));
		}
		else
		{
			Property.ExportTextItem_Direct(Entry.ReadOnlyText, Memory, nullptr, &Walk.Object, PPF_None);
			Entry.ReadOnlyText.LeftInline(80);
		}
		BFTuningNames::Describe(Walk.Object, Entry);
	}

	void WalkValue(const FWalk& Walk, const FProperty& Property, void* Memory);

	void WalkMembers(const FWalk& Walk, const UStruct& Struct, void* Memory)
	{
		for (TFieldIterator<FProperty> It(&Struct); It; ++It)
		{
			if (!It->HasAnyPropertyFlags(CPF_Edit) || It->HasAnyPropertyFlags(CPF_Deprecated) || It->GetOwnerClass() == UDataAsset::StaticClass())
			{
				continue;
			}
			FWalk Member = Walk;
			Member.Path.Add({ *It, INDEX_NONE });
			Member.Name += (Walk.Name.IsEmpty() ? TEXT("") : TEXT(".")) + It->GetName();
			Member.MetaProperty = nullptr;
			WalkValue(Member, **It, It->ContainerPtrToValuePtr<void>(Memory));
		}
	}

	void WalkValue(const FWalk& Walk, const FProperty& Property, void* Memory)
	{
		if (const FArrayProperty* Array = CastField<FArrayProperty>(&Property))
		{
			FScriptArrayHelper Helper(Array, Memory);
			for (int32 Index = 0; Index < Helper.Num(); ++Index)
			{
				FWalk Element = Walk;
				Element.Path.Add({ &Property, Index });
				Element.Name += FString::Printf(TEXT("[%d]"), Index);
				Element.MetaProperty = &Property;
				WalkValue(Element, *Array->Inner, Helper.GetRawPtr(Index));
			}
			return;
		}
		if (const FMapProperty* Map = CastField<FMapProperty>(&Property))
		{
			FScriptMapHelper Helper(Map, Memory);
			for (FScriptMapHelper::FIterator It(Helper); It; ++It)
			{
				FString Key;
				Map->KeyProp->ExportTextItem_Direct(Key, Helper.GetKeyPtr(It), nullptr, &Walk.Object, PPF_None);
				FWalk Element = Walk;
				Element.Path.Add({ &Property, It.GetInternalIndex() });
				Element.Name += FString::Printf(TEXT("[%s]"), *Key.Replace(TEXT("(TagName=\""), TEXT("")).Replace(TEXT("\")"), TEXT("")));
				Element.MetaProperty = &Property;
				WalkValue(Element, *Map->ValueProp, Helper.GetValuePtr(It));
			}
			return;
		}
		const FStructProperty* Struct = CastField<FStructProperty>(&Property);
		if (Struct && FindComponents(*Struct->Struct).IsEmpty() && !IsShownWhole(*Struct->Struct))
		{
			WalkMembers(Walk, *Struct->Struct, Memory);
			return;
		}
		AddEntry(Walk, Property, Memory);
	}

	const FProperty* GetValueProperty(const FBFTuningStep& Step)
	{
		if (Step.Index == INDEX_NONE)
		{
			return Step.Property;
		}
		const FArrayProperty* Array = CastField<FArrayProperty>(Step.Property);
		return Array ? Array->Inner : CastFieldChecked<FMapProperty>(Step.Property)->ValueProp;
	}

	void AddRigValue(UObject& Node, const FRigValue& RigValue, TArray<FBFTuningEntry>& OutEntries)
	{
		FWalk Walk = { Node, OutEntries };
		const UStruct* Struct = Node.GetClass();
		void* Memory = &Node;
		const FProperty* Property = nullptr;
		for (const FName Name : RigValue.Path)
		{
			Property = Struct ? FindFProperty<FProperty>(Struct, Name) : nullptr;
			if (!Property)
			{
				UE_LOG(LogBFTuning, Error, TEXT("BFTuning found no %s in %s"), *Name.ToString(), *Node.GetPathName());
				return;
			}
			Memory = Property->ContainerPtrToValuePtr<void>(Memory);
			Walk.Path.Add({ Property, INDEX_NONE });
			Walk.Name += (Walk.Name.IsEmpty() ? TEXT("") : TEXT(".")) + Name.ToString();
			const FStructProperty* Inner = CastField<FStructProperty>(Property);
			Struct = Inner ? Inner->Struct.Get() : nullptr;
		}
		// The session tells the values apart by their asset and name. It could not put a second one back.
		const FString Asset = Node.GetPackage()->GetName();
		if (OutEntries.ContainsByPredicate([&Asset, &Walk](const FBFTuningEntry& Entry) { return Entry.Asset == Asset && Entry.Property == Walk.Name; }))
		{
			UE_LOG(LogBFTuning, Error, TEXT("BFTuning left out %s of %s: the rig has another node of its class"), *Walk.Name, *Node.GetPathName());
			return;
		}
		AddEntry(Walk, *Property, Memory);
		OutEntries.Last().Min = RigValue.Min;
		OutEntries.Last().Max = RigValue.Max;
	}

	bool HasRigValues(const UObject& Object)
	{
		return GetRigValues().ContainsByPredicate([&Object](const FRigValue& Value) { return Value.NodeClass == Object.GetClass()->GetFName(); });
	}

	double ReadNumber(const FNumericProperty& Property, const void* Memory)
	{
		return Property.IsFloatingPoint() ? Property.GetFloatingPointPropertyValue(Memory) : static_cast<double>(Property.GetSignedIntPropertyValue(Memory));
	}

	void WriteNumber(const FNumericProperty& Property, void* Memory, double Number)
	{
		if (Property.IsFloatingPoint())
		{
			Property.SetFloatingPointPropertyValue(Memory, Number);
			return;
		}
		Property.SetIntPropertyValue(Memory, static_cast<int64>(FMath::RoundToDouble(Number)));
	}

	// The engine's FReferenceFinder does not look into the instance data of a StateTree, where the attacks are.
	class FReferences : public FReferenceCollector
	{
	public:
		explicit FReferences(TArray<UObject*>& InFound) : Found(InFound) {}

		void Add(UObject& Object)
		{
			AddPropertyReferencesWithStructARO(Object.GetClass(), &Object, &Object);
			Object.CallAddReferencedObjects(*this);
		}

		virtual bool IsIgnoringArchetypeRef() const override { return false; }
		virtual bool IsIgnoringTransient() const override { return false; }

	protected:
		virtual void HandleObjectReference(UObject*& Object, const UObject*, const FProperty*) override
		{
			if (Object)
			{
				Found.Add(Object);
			}
		}

	private:
		TArray<UObject*>& Found;
	};

	bool IsSettings(const UObject& Object)
	{
		return Object.IsA<UDataAsset>() && Object.GetClass()->GetOutermost() == ABFCharacterBase::StaticClass()->GetOutermost();
	}

	bool ShouldFollow(const UObject& Object, const UWorld& World)
	{
		if (Object.IsIn(&World))
		{
			return true;
		}
		const FString Package = Object.GetPackage()->GetName();
		if (!Package.StartsWith(ProjectContent) || Package.Contains(TrialFolder))
		{
			return false;
		}
		return !Object.IsA<UBlueprint>() && !Object.IsA<UTexture>() && !Object.IsA<UStreamableRenderAsset>() && !Object.IsA<UAnimSequence>() && !Object.IsA<UMaterialInterface>()
			&& !Object.IsA<USoundBase>() && !Object.IsA<UWorld>();
	}
}

void* FBFTuningEntry::FindMemory() const
{
	void* Memory = Object.Get();
	const void* const Container = Memory;
	for (int32 StepIndex = 0; Memory && StepIndex < Path.Num(); ++StepIndex)
	{
		const FBFTuningStep& Step = Path[StepIndex];
		if (Step.Index == INDEX_NONE)
		{
			Memory = Step.Property->ContainerPtrToValuePtr<void>(Memory);
		}
		else if (const FArrayProperty* Array = CastField<FArrayProperty>(Step.Property))
		{
			FScriptArrayHelper Helper(Array, Memory);
			Memory = Helper.IsValidIndex(Step.Index) ? Helper.GetRawPtr(Step.Index) : nullptr;
		}
		else
		{
			FScriptMapHelper Helper(CastFieldChecked<FMapProperty>(Step.Property), Memory);
			Memory = Helper.IsValidIndex(Step.Index) ? Helper.GetValuePtr(Step.Index) : nullptr;
		}
	}
	return Memory == Container ? nullptr : Memory;
}

bool FBFTuningEntry::IsFloat(int32 Component) const
{
	return (Kind == EBFTuningKind::Numbers ? Components[Component] : GetValueProperty(Path.Last()))->IsA<FFloatProperty>();
}

bool FBFTuningEntry::Read(FBFTuningValue& OutValue) const
{
	const void* Memory = FindMemory();
	if (!Memory || Kind == EBFTuningKind::ReadOnly)
	{
		return false;
	}
	OutValue.Numbers.Reset();
	const FProperty& Leaf = *GetValueProperty(Path.Last());
	if (Kind == EBFTuningKind::Numbers)
	{
		for (const FNumericProperty* Component : Components)
		{
			OutValue.Numbers.Add(ReadNumber(*Component, Component->ContainerPtrToValuePtr<void>(Memory)));
		}
		return true;
	}
	if (const FBoolProperty* Bool = CastField<FBoolProperty>(&Leaf))
	{
		OutValue.Numbers.Add(Bool->GetPropertyValue(Memory) ? 1.0 : 0.0);
		return true;
	}
	const FEnumProperty* EnumProperty = CastField<FEnumProperty>(&Leaf);
	OutValue.Numbers.Add(ReadNumber(EnumProperty ? *EnumProperty->GetUnderlyingProperty() : *CastFieldChecked<FNumericProperty>(&Leaf), Memory));
	return true;
}

bool FBFTuningEntry::Write(const FBFTuningValue& Value) const
{
	void* Memory = FindMemory();
	if (!Memory || Kind == EBFTuningKind::ReadOnly || Value.Numbers.Num() != (Kind == EBFTuningKind::Numbers ? Components.Num() : 1))
	{
		return false;
	}
	const FProperty& Leaf = *GetValueProperty(Path.Last());
	if (Kind == EBFTuningKind::Numbers)
	{
		for (int32 Index = 0; Index < Components.Num(); ++Index)
		{
			WriteNumber(*Components[Index], Components[Index]->ContainerPtrToValuePtr<void>(Memory), Value.Numbers[Index]);
		}
		return true;
	}
	if (const FBoolProperty* Bool = CastField<FBoolProperty>(&Leaf))
	{
		Bool->SetPropertyValue(Memory, Value.Get() != 0.0);
		return true;
	}
	const FEnumProperty* EnumProperty = CastField<FEnumProperty>(&Leaf);
	WriteNumber(EnumProperty ? *EnumProperty->GetUnderlyingProperty() : *CastFieldChecked<FNumericProperty>(&Leaf), Memory, Value.Get());
	return true;
}

namespace BFTuningCatalog
{
	static TArray<UObject*> FindObjects(UWorld& World, TFunctionRef<bool(const UObject&)> Keep)
	{
		TArray<UObject*> ToVisit;
		TSet<UObject*> Seen;
		const auto Visit = [&ToVisit, &Seen, &World](UObject* Object)
		{
			bool bSeen = false;
			if (Object && ShouldFollow(*Object, World))
			{
				Seen.Add(Object, &bSeen);
				if (!bSeen)
				{
					ToVisit.Add(Object);
				}
			}
		};
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			Visit(*It);
		}
		// Cues are found by their tag, so nothing in the world refers to them, and they are not loaded before they run once.
		if (UGameplayCueManager* Cues = UAbilitySystemGlobals::Get().GetGameplayCueManager())
		{
			if (const UGameplayCueSet* CueSet = Cues->GetRuntimeCueSet())
			{
				for (const FGameplayCueNotifyData& Cue : CueSet->GameplayCueData)
				{
					Visit(Cue.LoadedGameplayCueClass ? Cue.LoadedGameplayCueClass.Get() : Cue.GameplayCueNotifyObj.TryLoad());
				}
			}
		}
		TArray<UObject*> Assets;
		while (!ToVisit.IsEmpty())
		{
			UObject* Object = ToVisit.Pop(EAllowShrinking::No);
			if (Keep(*Object) && !Object->HasAnyFlags(RF_ClassDefaultObject))
			{
				Assets.Add(Object);
			}
			TArray<UObject*> References;
			FReferences(References).Add(*Object);
			for (UObject* Reference : References)
			{
				Visit(Reference);
			}
			if (const UClass* Class = Cast<UClass>(Object))
			{
				Visit(Class->GetDefaultObject(false));
			}
			Visit(Object->GetClass());
		}
		Assets.Sort([](const UObject& A, const UObject& B) { return A.GetPathName() < B.GetPathName(); });
		return Assets;
	}

	TArray<UObject*> FindAssets(UWorld& World)
	{
		return FindObjects(World, &IsSettings);
	}

	void AddRigValues(UObject& Node, TArray<FBFTuningEntry>& OutEntries)
	{
		for (const FRigValue& RigValue : GetRigValues())
		{
			if (RigValue.NodeClass == Node.GetClass()->GetFName())
			{
				AddRigValue(Node, RigValue, OutEntries);
			}
		}
	}

	void AddAsset(UObject& Asset, TArray<FBFTuningEntry>& OutEntries)
	{
		WalkMembers({ Asset, OutEntries }, *Asset.GetClass(), &Asset);
	}

	void AddAttributes(const TSubclassOf<UGameplayEffect>& EffectClass, TArray<FBFTuningEntry>& OutEntries)
	{
		UGameplayEffect* Effect = EffectClass ? EffectClass->GetDefaultObject<UGameplayEffect>() : nullptr;
		const FArrayProperty* Modifiers = FindFProperty<FArrayProperty>(UGameplayEffect::StaticClass(), GET_MEMBER_NAME_CHECKED(UGameplayEffect, Modifiers));
		const FProperty* Magnitude = FindFProperty<FProperty>(FGameplayModifierInfo::StaticStruct(), GET_MEMBER_NAME_CHECKED(FGameplayModifierInfo, ModifierMagnitude));
		const FProperty* Scalable = FindFProperty<FProperty>(FGameplayEffectModifierMagnitude::StaticStruct(), TEXT("ScalableFloatMagnitude"));
		const FProperty* Value = FindFProperty<FProperty>(FScalableFloat::StaticStruct(), GET_MEMBER_NAME_CHECKED(FScalableFloat, Value));
		if (!Effect || !Modifiers || !Magnitude || !Scalable || !Value)
		{
			return;
		}
		static const TMap<FGameplayAttribute, double> Tunable = { { UBFCombatAttributeSet::GetMaxHPAttribute(), 1.0 }, { UBFCombatAttributeSet::GetAttackPowerAttribute(), 0.0 },
			{ UBFPlayerAttributeSet::GetMaxStaminaAttribute(), 1.0 } };
		for (int32 Index = 0; Index < Effect->Modifiers.Num(); ++Index)
		{
			const FGameplayModifierInfo& Modifier = Effect->Modifiers[Index];
			const double* Min = Tunable.Find(Modifier.Attribute);
			if (!Min || Modifier.ModifierMagnitude.GetMagnitudeCalculationType() != EGameplayEffectMagnitudeCalculation::ScalableFloat)
			{
				continue;
			}
			FBFTuningEntry& Entry = OutEntries.AddDefaulted_GetRef();
			Entry.Object = Effect;
			Entry.Asset = Effect->GetPackage()->GetName();
			Entry.Attribute = *Modifier.Attribute.GetName();
			Entry.Property = Modifier.Attribute.GetName();
			Entry.Kind = EBFTuningKind::Number;
			Entry.Min = *Min;
			Entry.Path = { { Modifiers, INDEX_NONE }, { Modifiers, Index }, { Magnitude, INDEX_NONE }, { Scalable, INDEX_NONE }, { Value, INDEX_NONE } };
			BFTuningNames::Describe(*Effect, Entry);
		}
	}

	TArray<FBFTuningEntry> Build(UWorld& World)
	{
		TArray<FBFTuningEntry> Entries;
		TArray<TSubclassOf<UGameplayEffect>> Effects;
		for (TActorIterator<ABFCharacterBase> It(&World); It; ++It)
		{
			for (const TSubclassOf<UGameplayEffect>& Effect : It->StartupEffects)
			{
				Effects.AddUnique(Effect);
			}
		}
		for (const TSubclassOf<UGameplayEffect>& Effect : Effects)
		{
			AddAttributes(Effect, Entries);
		}
		const TArray<UObject*> Assets = FindObjects(World, [](const UObject& Object) { return IsSettings(Object) || HasRigValues(Object); });
		for (UObject* Asset : Assets)
		{
			if (HasRigValues(*Asset))
			{
				AddRigValues(*Asset, Entries);
				continue;
			}
			AddAsset(*Asset, Entries);
		}
		UE_LOG(LogBFTuning, Log, TEXT("BFTuning catalog assets=%d effects=%d values=%d tunable=%d"), Assets.Num(), Effects.Num(), Entries.Num(),
			static_cast<int32>(Algo::CountIf(Entries, [](const FBFTuningEntry& Entry) { return Entry.CanTune(); })));
		return Entries;
	}

	bool Matches(const FBFTuningEntry& Entry, const FString& Search)
	{
		const FString Text = Entry.Label + TEXT(" ") + Entry.GetAssetName() + TEXT(" ") + Entry.Property;
		TArray<FString> Words;
		Search.ParseIntoArrayWS(Words);
		return Algo::AllOf(Words, [&Text](const FString& Word) { return Text.Contains(Word); });
	}

	const TCHAR* GetName(EBFTuningCategory Category)
	{
		switch (Category)
		{
		case EBFTuningCategory::Dragon: return TEXT("드래곤");
		case EBFTuningCategory::Player: return TEXT("플레이어");
		case EBFTuningCategory::Camera: return TEXT("카메라");
		case EBFTuningCategory::HitFeel: return TEXT("타격감");
		case EBFTuningCategory::UIAndSound: return TEXT("UI와 소리");
		default: return TEXT("기타");
		}
	}

	const TCHAR* GetName(EBFTuningTiming Timing)
	{
		switch (Timing)
		{
		case EBFTuningTiming::Now: return TEXT("바로");
		case EBFTuningTiming::NextAction: return TEXT("다음 동작부터");
		case EBFTuningTiming::Never: return TEXT("먹지 않음");
		default: return TEXT("모름");
		}
	}

	FString GetEnumName(const UEnum& Enum, int64 Value)
	{
		const FString Korean = BFTuningNames::FindEnumName(Enum.GetNameByValue(Value));
		return Korean.IsEmpty() ? Enum.GetNameStringByValue(Value) : Korean;
	}
}
