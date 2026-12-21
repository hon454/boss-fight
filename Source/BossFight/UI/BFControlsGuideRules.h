#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Styling/SlateBrush.h"
#include "BFControlsGuideRules.generated.h"

class UInputAction;
struct FEnhancedActionKeyMapping;

// How the controls guide draws one key: a label on a picture, or the label alone (bTextOnly). The picture is a brush so that a pill base
// can stretch with its label.
USTRUCT(BlueprintType)
struct BOSSFIGHT_API FBFKeyGlyph
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Key")
	FKey Key;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Key")
	FText Label;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Key")
	FSlateBrush Brush;

	// Room the label keeps on its picture, added to the glyph widget's own label padding: wider sides stretch a cap whose top corners
	// curve in, and a larger bottom lifts the label onto a button drawn above the picture's middle (the sticks).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Key")
	FMargin LabelInset;

	// The label's font size on this picture, for a button too small for the glyph widget's own size (the sticks). 0 keeps the widget's.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Key", meta = (ClampMin = 0.0))
	float LabelSize = 0.f;

	// Written as plain text in the style of the gamepad buttons' labels, with no picture under it. GetGlyph sets it from the key, not the table:
	// keyboard and mouse keys are text, so a picture only ever carries a gamepad button.
	UPROPERTY(BlueprintReadOnly, Category = "Key")
	bool bTextOnly = false;
};

// One line of the controls guide: an action's name with its keyboard and mouse keys and its gamepad buttons.
USTRUCT(BlueprintType)
struct BOSSFIGHT_API FBFControlsGuideRowView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Controls Guide")
	FText ActionName;

	UPROPERTY(BlueprintReadOnly, Category = "Controls Guide")
	TArray<FBFKeyGlyph> KeyboardKeys;

	UPROPERTY(BlueprintReadOnly, Category = "Controls Guide")
	TArray<FBFKeyGlyph> GamepadKeys;
};

// One action of the controls guide and its keys, split by device.
struct FBFControlsGuideRow
{
	const UInputAction* Action = nullptr;
	TArray<FKey> KeyboardKeys;
	TArray<FKey> GamepadKeys;
};

namespace BFControlsGuideRules
{
	// One row per action of the mapping list, in the order the actions first appear. A key mapped twice to an action counts once.
	BOSSFIGHT_API TArray<FBFControlsGuideRow> BuildRows(TConstArrayView<FEnhancedActionKeyMapping> Mappings);

	// The action's description, or its asset name when it has none.
	BOSSFIGHT_API FText GetActionName(const UInputAction& Action);

	// The action's first key on the device, or an invalid key when it has none there.
	BOSSFIGHT_API FKey FindKey(TConstArrayView<FEnhancedActionKeyMapping> Mappings, const UInputAction& Action, bool bGamepad);

	// Whether the guide writes the key as plain text rather than on a picture: every keyboard key, mouse button and mouse axis, that is
	// every key but a gamepad key.
	BOSSFIGHT_API bool IsTextOnlyKey(const FKey& Key);

	// Whether a separator stands between two neighbouring keys of one column: it does between two keys written as text, so that the keys
	// of one action (W S A D, Q and Middle Mouse Button) do not run together. Pictures keep their own outline and need none.
	BOSSFIGHT_API bool SeparatesKeys(const FBFKeyGlyph& Previous, const FBFKeyGlyph& Next);

	// The table's glyph for the key. A key the table lacks shows its engine display name on the keyboard or the gamepad brush. Either way
	// bTextOnly follows IsTextOnlyKey.
	BOSSFIGHT_API FBFKeyGlyph GetGlyph(const FKey& Key, TConstArrayView<FBFKeyGlyph> Table, const FSlateBrush& KeyboardBrush, const FSlateBrush& GamepadBrush);

	BOSSFIGHT_API TArray<FBFControlsGuideRowView> BuildRowViews(TConstArrayView<FEnhancedActionKeyMapping> Mappings, TConstArrayView<FBFKeyGlyph> Table,
		const FSlateBrush& KeyboardBrush, const FSlateBrush& GamepadBrush);
}
