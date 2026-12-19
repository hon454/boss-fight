#pragma once

#include "MVVMViewModelBase.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateColor.h"
#include "UI/BFResultSettings.h"
#include "BFResultBannerViewModel.generated.h"

UCLASS(BlueprintType)
class BOSSFIGHT_API UBFResultBannerViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void Play(const FBFResultBannerStyle& InStyle);
	void Advance(float DeltaSeconds);
	void Stop();

	bool IsPlaying() const { return bPlaying; }
	bool IsFinished() const;
	float GetElapsedSeconds() const { return ElapsedSeconds; }
	const FBFResultBannerTiming& GetTiming() const { return Timing; }
	const FText& GetText() const { return Text; }
	float GetOpacity() const { return Opacity; }
	float GetTextScaleValue() const { return TextScale.X; }
	bool IsVisible() const { return bVisible; }

private:
	void Apply();

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Banner", meta = (AllowPrivateAccess = true))
	FText Text;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Banner", meta = (AllowPrivateAccess = true))
	FSlateFontInfo Font;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Banner", meta = (AllowPrivateAccess = true))
	FSlateColor TextColor;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Banner", meta = (AllowPrivateAccess = true))
	FLinearColor BandColor = FLinearColor::Transparent;

	// Band height in widget units on a 1080 unit high screen.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Banner", meta = (AllowPrivateAccess = true))
	float BandHeight = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Banner", meta = (AllowPrivateAccess = true))
	float Opacity = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Banner", meta = (AllowPrivateAccess = true))
	FVector2D TextScale = FVector2D::UnitVector;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Result Banner", meta = (AllowPrivateAccess = true))
	bool bVisible = false;

	FBFResultBannerStyle Style;
	FBFResultBannerTiming Timing;
	float ElapsedSeconds = 0.f;
	bool bPlaying = false;
};
