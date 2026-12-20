#pragma once

#include "Blueprint/UserWidget.h"
#include "BFControlsGuideRowWidget.generated.h"

class UBFKeyGlyphWidget;
class UPanelWidget;
class UTextBlock;
struct FBFControlsGuideRowView;
struct FBFKeyGlyph;

// One line of the controls guide: the action's name, its keyboard and mouse keys, and its gamepad buttons.
UCLASS(Abstract)
class BOSSFIGHT_API UBFControlsGuideRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetRow(const FBFControlsGuideRowView& Row);

	FText GetActionName() const;
	TArray<FText> GetKeyboardLabels() const;
	TArray<FText> GetGamepadLabels() const;
	TArray<const UBFKeyGlyphWidget*> GetKeyboardGlyphs() const;
	TArray<const UBFKeyGlyphWidget*> GetGamepadGlyphs() const;

	// The separators between the keys of a column, left to right (BFControlsGuideRules::SeparatesKeys).
	TArray<const UTextBlock*> GetKeyboardSeparators() const;
	TArray<const UTextBlock*> GetGamepadSeparators() const;

	// A key drawn as a label on its picture.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	TSubclassOf<UBFKeyGlyphWidget> GlyphClass;

	// A key written as plain text (FBFKeyGlyph::bTextOnly).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	TSubclassOf<UBFKeyGlyphWidget> TextKeyClass;

	// Space between two keys of one column, and on each side of a separator.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide", meta = (ClampMin = 0.0))
	float KeySpacing = 0.f;

	// What stands between two keys written as text, in the font and colour of the key after it. Empty leaves only KeySpacing between them.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Controls Guide")
	FText KeySeparator;

private:
	void FillKeys(UPanelWidget* Panel, TConstArrayView<FBFKeyGlyph> Glyphs);
	static TArray<FText> GetLabels(const UPanelWidget* Panel);
	static TArray<const UBFKeyGlyphWidget*> GetGlyphs(const UPanelWidget* Panel);
	static TArray<const UTextBlock*> GetSeparators(const UPanelWidget* Panel);
	void AddKey(UPanelWidget* Panel, UWidget* Key, bool bFirst);

	UPROPERTY(BlueprintReadOnly, Category = "Controls Guide", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UTextBlock> ActionText;

	UPROPERTY(BlueprintReadOnly, Category = "Controls Guide", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UPanelWidget> KeyboardKeys;

	UPROPERTY(BlueprintReadOnly, Category = "Controls Guide", meta = (BindWidget, AllowPrivateAccess = true))
	TObjectPtr<UPanelWidget> GamepadKeys;
};
