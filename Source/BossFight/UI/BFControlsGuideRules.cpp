#include "UI/BFControlsGuideRules.h"

#include "EnhancedActionKeyMapping.h"
#include "InputAction.h"

TArray<FBFControlsGuideRow> BFControlsGuideRules::BuildRows(TConstArrayView<FEnhancedActionKeyMapping> Mappings)
{
	TArray<FBFControlsGuideRow> Rows;
	for (const FEnhancedActionKeyMapping& Mapping : Mappings)
	{
		const UInputAction* Action = Mapping.Action;
		if (!Action)
		{
			continue;
		}
		FBFControlsGuideRow* Row = Rows.FindByPredicate([Action](const FBFControlsGuideRow& Existing) { return Existing.Action == Action; });
		if (!Row)
		{
			Row = &Rows.AddDefaulted_GetRef();
			Row->Action = Action;
		}
		if (Mapping.Key.IsValid())
		{
			(Mapping.Key.IsGamepadKey() ? Row->GamepadKeys : Row->KeyboardKeys).AddUnique(Mapping.Key);
		}
	}
	return Rows;
}

FText BFControlsGuideRules::GetActionName(const UInputAction& Action)
{
	return Action.ActionDescription.IsEmpty() ? FText::FromName(Action.GetFName()) : Action.ActionDescription;
}

FKey BFControlsGuideRules::FindKey(TConstArrayView<FEnhancedActionKeyMapping> Mappings, const UInputAction& Action, bool bGamepad)
{
	for (const FEnhancedActionKeyMapping& Mapping : Mappings)
	{
		if (Mapping.Action == &Action && Mapping.Key.IsGamepadKey() == bGamepad)
		{
			return Mapping.Key;
		}
	}
	return EKeys::Invalid;
}

bool BFControlsGuideRules::IsTextOnlyKey(const FKey& Key)
{
	// The same split as BuildRows: the keyboard and mouse column is all text, the gamepad column all pictures.
	return !Key.IsGamepadKey();
}

bool BFControlsGuideRules::SeparatesKeys(const FBFKeyGlyph& Previous, const FBFKeyGlyph& Next)
{
	return Previous.bTextOnly && Next.bTextOnly;
}

FBFKeyGlyph BFControlsGuideRules::GetGlyph(const FKey& Key, TConstArrayView<FBFKeyGlyph> Table, const FSlateBrush& KeyboardBrush, const FSlateBrush& GamepadBrush)
{
	FBFKeyGlyph Glyph;
	if (const FBFKeyGlyph* Found = Table.FindByPredicate([&Key](const FBFKeyGlyph& Each) { return Each.Key == Key; }))
	{
		Glyph = *Found;
	}
	else
	{
		Glyph.Key = Key;
		Glyph.Label = Key.GetDisplayName(false);
		Glyph.Brush = Key.IsGamepadKey() ? GamepadBrush : KeyboardBrush;
	}
	Glyph.bTextOnly = IsTextOnlyKey(Key);
	return Glyph;
}

TArray<FBFControlsGuideRowView> BFControlsGuideRules::BuildRowViews(TConstArrayView<FEnhancedActionKeyMapping> Mappings, TConstArrayView<FBFKeyGlyph> Table,
	const FSlateBrush& KeyboardBrush, const FSlateBrush& GamepadBrush)
{
	TArray<FBFControlsGuideRowView> Views;
	for (const FBFControlsGuideRow& Row : BuildRows(Mappings))
	{
		FBFControlsGuideRowView& View = Views.AddDefaulted_GetRef();
		View.ActionName = GetActionName(*Row.Action);
		for (const FKey& Key : Row.KeyboardKeys)
		{
			View.KeyboardKeys.Add(GetGlyph(Key, Table, KeyboardBrush, GamepadBrush));
		}
		for (const FKey& Key : Row.GamepadKeys)
		{
			View.GamepadKeys.Add(GetGlyph(Key, Table, KeyboardBrush, GamepadBrush));
		}
	}
	return Views;
}
