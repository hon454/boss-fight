#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Styling/SlateBrush.h"
#include "BFControlsGuideRules.generated.h"

class UInputAction;
struct FEnhancedActionKeyMapping;

// How the controls guide draws one key: a label on a picture. The picture is a brush so that a key cap can stretch with its label.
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

	// Off for a picture that already shows its key (the mouse, Menu, View). The label stays in the table for the tests and the log.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Key")
	bool bShowLabel = true;

	// Moves the label off the middle of the picture, in layout pixels, where the picture's free space is not in the middle: under the
	// press arrow of LS and RS, low in the triggers.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Key")
	FVector2D LabelOffset = FVector2D::ZeroVector;

	// The label's font size where the picture's free space is smaller than the face buttons' (the space under the press arrow of LS and
	// RS). 0 keeps the size the glyph widget was built with.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Key", meta = (ClampMin = 0))
	int32 LabelSize = 0;

	// Written as plain text at the size of the action names, with no picture under it. GetGlyph sets it, not the table: a mouse key
	// the table gives no picture is text, so a key cap only ever carries a keyboard key.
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

	// Whether the guide writes the key as plain text when the table has no picture of it: every mouse button and mouse axis. A mouse key
	// with its own picture in the table is drawn as that picture (spec Q-017 AC3).
	BOSSFIGHT_API bool IsTextOnlyKey(const FKey& Key);

	// The table's glyph for the key. A key the table lacks shows its engine display name on the keyboard or the gamepad brush. bTextOnly
	// is IsTextOnlyKey for a key without its own picture in the table, and false for a key with one.
	BOSSFIGHT_API FBFKeyGlyph GetGlyph(const FKey& Key, TConstArrayView<FBFKeyGlyph> Table, const FSlateBrush& KeyboardBrush, const FSlateBrush& GamepadBrush);

	BOSSFIGHT_API TArray<FBFControlsGuideRowView> BuildRowViews(TConstArrayView<FEnhancedActionKeyMapping> Mappings, TConstArrayView<FBFKeyGlyph> Table,
		const FSlateBrush& KeyboardBrush, const FSlateBrush& GamepadBrush);
}
