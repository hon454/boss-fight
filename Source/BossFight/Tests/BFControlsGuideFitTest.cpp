#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "BossFight.h"
#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontCache.h"
#include "Fonts/FontTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageCore.h"
#include "InputMappingContext.h"
#include "Layout/ArrangedChildren.h"
#include "UI/BFControlsGuideRowWidget.h"
#include "UI/BFControlsGuideRules.h"
#include "UI/BFKeyGlyphWidget.h"
#include "UI/BFPauseMenuSettings.h"

// Spec Q-020 AC2: the label of every gamepad button the guide shows lies inside its picture's button, clear of the outline (the stick's
// lower ring, the cap's curved top corners), shrunk at most to MinLabelSize; AC1: the keys of a row fit their column. The real widgets
// are laid out by Slate at the 1920 x 1080 design scale.
// The label's ink is the font cache's glyph bitmaps placed as the Slate batcher places them; the button's inside is read off the kit
// texture's source pixels, mapped through the brush as Slate draws it (a box brush keeps its margins at the texture's size).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFControlsGuideLabelFitTest, "BossFight.UI.Pause.ControlsGuide.Fit.Labels",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFControlsGuideColumnFitTest, "BossFight.UI.Pause.ControlsGuide.Fit.Columns",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFControlsGuideFitTestData
{
	const TCHAR* SettingsPath = TEXT("/Game/_BossFight/UI/Pause/DA_PauseMenu.DA_PauseMenu");
	const TCHAR* MappingContextPath = TEXT("/Game/_BossFight/Input/IMC_Player.IMC_Player");
	const TCHAR* GlyphClassPath = TEXT("/Game/_BossFight/UI/Pause/WBP_KeyGlyph.WBP_KeyGlyph_C");
	const TCHAR* RowClassPath = TEXT("/Game/_BossFight/UI/Pause/WBP_ControlsGuideRow.WBP_ControlsGuideRow_C");

	// The ink keeps this far from the outline, in 1920 x 1080 units.
	constexpr float Clearance = 1.f;
	// A label may shrink below the glyph widget's 14 pt to fit a small button, down to this (spec Q-020 AC2: close to 14 pt).
	constexpr float MinLabelSize = 12.f;
	constexpr float SampleStep = 0.5f;
	// A pixel inside a kit button: the dark fill (alpha 204 to 244, colour 0 to 3 of 255). The outline is light (about 125, 125, 101) and
	// the shadow around the button is at most alpha 59.
	constexpr uint8 InsideMinAlpha = 150;
	constexpr uint8 InsideMaxColour = 48;
	// The keyboard and mouse keys stay this far from the gamepad column.
	constexpr float ColumnGap = 24.f;

	UWorld* FindEditorWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::Editor && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	bool FindGeometry(const TSharedRef<SWidget>& Widget, const FGeometry& Geometry, const SWidget* Target, FGeometry& OutGeometry)
	{
		if (&Widget.Get() == Target)
		{
			OutGeometry = Geometry;
			return true;
		}
		FArrangedChildren Children(EVisibility::All);
		Widget->ArrangeChildren(Geometry, Children);
		for (int32 Index = 0; Index < Children.Num(); ++Index)
		{
			if (FindGeometry(Children[Index].Widget, Children[Index].Geometry, Target, OutGeometry))
			{
				return true;
			}
		}
		return false;
	}

	FBox2f LocalBox(const FGeometry& Geometry)
	{
		const FVector2f Min = FVector2f(Geometry.LocalToAbsolute(FVector2f::ZeroVector));
		return FBox2f(Min, Min + FVector2f(Geometry.GetLocalSize()));
	}

	// A font atlas that keeps its pixels on the CPU only, so that the test can read the glyphs as Slate rasterises them.
	class FReadableFontAtlas : public FSlateFontAtlas
	{
	public:
		FReadableFontAtlas(uint32 Size, ESlateFontAtlasContentType ContentType)
			: FSlateFontAtlas(Size, Size, ContentType, ESlateTextureAtlasPaddingStyle::PadWithZero)
		{
		}
		virtual FSlateShaderResource* GetSlateTexture() const override { return nullptr; }
		virtual FTextureResource* GetEngineTexture() override { return nullptr; }
		virtual void ConditionalUpdateTexture() override {}
		virtual void ReleaseResources() override {}
	};

	class FReadableFontAtlasFactory : public ISlateFontAtlasFactory
	{
	public:
		static constexpr int32 AtlasSize = 1024;
		virtual FIntPoint GetAtlasSize(ESlateFontAtlasContentType ContentType) const override { return FIntPoint(AtlasSize, AtlasSize); }
		virtual TSharedRef<FSlateFontAtlas> CreateFontAtlas(ESlateFontAtlasContentType ContentType) const override
		{
			const TSharedRef<FSlateFontAtlas> Atlas = MakeShared<FReadableFontAtlas>(AtlasSize, ContentType);
			Atlases.Add(Atlas);
			return Atlas;
		}
		virtual TSharedPtr<ISlateFontTexture> CreateNonAtlasedTexture(const uint32 Width, const uint32 Height, ESlateFontAtlasContentType ContentType,
			const TArray<uint8>& RawData) const override
		{
			return nullptr;
		}
		// In the order the font cache made them, which is the order of its texture indices while it makes no other texture.
		mutable TArray<TSharedRef<FSlateFontAtlas>> Atlases;
	};

	// A font cache that rasterises into readable atlases. It lives until the editor exits: FSlateFontCache's SDF generator registers a
	// console variable sink that its destructor leaves registered (FAutoConsoleVariableSink unregisters nothing), so a destroyed cache
	// crashes the editor at the next console variable change, as starting PIE makes.
	struct FReadableFontCache
	{
		TSharedRef<FReadableFontAtlasFactory> Factory = MakeShared<FReadableFontAtlasFactory>();
		TSharedRef<FSlateFontCache> Cache = MakeShared<FSlateFontCache>(Factory, ESlateTextureAtlasThreadId::Game);
	};

	FReadableFontCache& GetReadableFontCache()
	{
		static FReadableFontCache* const Instance = new FReadableFontCache();
		return *Instance;
	}

	// A glyph pixel at least this covered is ink.
	constexpr uint8 InkMinCoverage = 64;

	// The label's ink, as the top left corners of its inked pixels in its text block: the glyphs Slate rasterises for the shaped line,
	// placed as FSlateElementBatcher places them (MaxHeight + TextBaseline below the line's top) and centred in the block as the text
	// block centres one line.
	bool ReadInk(const FText& Text, const FSlateFontInfo& Font, float BlockWidth, TArray<FVector2f>& OutPixels, FString& OutError)
	{
		FReadableFontCache& Readable = GetReadableFontCache();
		const TSharedRef<FReadableFontAtlasFactory>& Factory = Readable.Factory;
		const TSharedRef<FSlateFontCache>& FontCache = Readable.Cache;
		const FShapedGlyphSequenceRef Sequence = FontCache->ShapeBidirectionalText(Text.ToString(), Font, 1.f, TextBiDi::ETextDirection::LeftToRight,
			GetDefaultTextShapingMethod());
		const float BaselineY = static_cast<float>(Sequence->GetMaxTextHeight() + Sequence->GetTextBaseline());
		float PenX = (BlockWidth - static_cast<float>(Sequence->GetMeasuredWidth())) * 0.5f;
		for (const FShapedGlyphEntry& Glyph : Sequence->GetGlyphsToRender())
		{
			const FShapedGlyphFontAtlasData Atlas = Glyph.bIsVisible ? FontCache->GetShapedGlyphFontAtlasData(Glyph, FFontOutlineSettings::NoOutline)
				: FShapedGlyphFontAtlasData();
			if (Atlas.Valid && Atlas.USize > 0 && Atlas.VSize > 0)
			{
				if (!Factory->Atlases.IsValidIndex(Atlas.TextureIndex) || Factory->Atlases[Atlas.TextureIndex]->GetContentType() != ESlateFontAtlasContentType::Alpha)
				{
					OutError = FString::Printf(TEXT("glyph %u is in texture %d, not in a coverage atlas of the test"), Glyph.GlyphIndex, Atlas.TextureIndex);
					return false;
				}
				const FSlateFontAtlas& Page = *Factory->Atlases[Atlas.TextureIndex];
				TArray<uint8> Coverage;
				Page.GetAtlasDataCopy(Coverage);
				const FVector2f TopLeft(PenX + Glyph.XOffset + Atlas.HorizontalOffset, BaselineY + Glyph.YOffset - Atlas.VerticalOffset);
				for (int32 Y = 0; Y < Atlas.VSize; ++Y)
				{
					for (int32 X = 0; X < Atlas.USize; ++X)
					{
						const int64 Index = static_cast<int64>(Atlas.StartV + Y) * Page.GetWidth() + Atlas.StartU + X;
						if (Coverage.IsValidIndex(Index) && Coverage[Index] >= InkMinCoverage)
						{
							OutPixels.Add(TopLeft + FVector2f(X, Y));
						}
					}
				}
			}
			PenX += Glyph.XAdvance;
		}
		return true;
	}

	// Where a point of the drawn picture falls on its texture, 0 to 1 on one axis, as FSlateElementBatcher draws an image (stretched) or a
	// box (the margins keep the texture's own size and the middle stretches).
	float ToTexture(float Local, float Size, float TextureSize, float MarginStart, float MarginEnd, bool bBox)
	{
		if (!bBox)
		{
			return Local / Size;
		}
		float Start = TextureSize * MarginStart;
		float End = Size - TextureSize * MarginEnd;
		if (End < Start)
		{
			Start = End = Size * 0.5f;
		}
		if (Local < Start)
		{
			return Start > 0.f ? Local / Start * MarginStart : 0.f;
		}
		if (Local < End)
		{
			return MarginStart + (Local - Start) / (End - Start) * (1.f - MarginStart - MarginEnd);
		}
		return (Size - End) > 0.f ? 1.f - MarginEnd + (Local - End) / (Size - End) * MarginEnd : 1.f;
	}

	struct FPicture
	{
		TArray<FColor> Pixels;
		int32 Width = 0;
		int32 Height = 0;
		bool bBox = false;
		FMargin Margin;
	};

	bool ReadPicture(const FSlateBrush& Brush, FPicture& Out)
	{
		UTexture2D* Texture = Cast<UTexture2D>(Brush.GetResourceObject());
		FImage Source;
		if (!Texture || !Texture->Source.IsValid() || !Texture->Source.GetMipImage(Source, 0))
		{
			return false;
		}
		FImage Pixels;
		// The source's own bytes, in its own gamma: the values the kit's pictures were made with.
		Source.CopyTo(Pixels, ERawImageFormat::BGRA8, Source.GammaSpace);
		Out.Pixels = TArray<FColor>(Pixels.AsBGRA8());
		Out.Width = Pixels.SizeX;
		Out.Height = Pixels.SizeY;
		Out.bBox = Brush.GetDrawType() == ESlateBrushDrawType::Box;
		Out.Margin = Brush.GetMargin();
		return true;
	}

	bool IsInside(const FPicture& Picture, const FVector2f& Local, const FVector2f& Size)
	{
		const FVector2f TextureSize(Picture.Width, Picture.Height);
		const float U = ToTexture(Local.X, Size.X, TextureSize.X, Picture.Margin.Left, Picture.Margin.Right, Picture.bBox);
		const float V = ToTexture(Local.Y, Size.Y, TextureSize.Y, Picture.Margin.Top, Picture.Margin.Bottom, Picture.bBox);
		if (U < 0.f || U >= 1.f || V < 0.f || V >= 1.f)
		{
			return false;
		}
		const int32 X = FMath::Clamp(FMath::FloorToInt32(U * TextureSize.X), 0, Picture.Width - 1);
		const int32 Y = FMath::Clamp(FMath::FloorToInt32(V * TextureSize.Y), 0, Picture.Height - 1);
		const FColor Pixel = Picture.Pixels[Y * Picture.Width + X];
		return Pixel.A >= InsideMinAlpha && FMath::Max3(Pixel.R, Pixel.G, Pixel.B) <= InsideMaxColour;
	}
}

bool FBFControlsGuideLabelFitTest::RunTest(const FString& Parameters)
{
	using namespace BFControlsGuideFitTestData;

	const UBFPauseMenuSettings* Settings = LoadObject<UBFPauseMenuSettings>(nullptr, SettingsPath);
	const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, MappingContextPath);
	const UClass* GlyphClass = LoadObject<UClass>(nullptr, GlyphClassPath);
	UWorld* World = FindEditorWorld();
	if (!TestNotNull(TEXT("DA_PauseMenu loads"), Settings) || !TestNotNull(TEXT("IMC_Player loads"), Context) || !TestNotNull(TEXT("WBP_KeyGlyph loads"), GlyphClass)
		|| !TestNotNull(TEXT("The editor world"), World)
		|| !TestTrue(TEXT("Slate runs"), FSlateApplication::IsInitialized()))
	{
		return false;
	}

	// The gamepad buttons the guide shows, each once.
	TArray<FBFKeyGlyph> Shown;
	for (const FBFControlsGuideRowView& View : BFControlsGuideRules::BuildRowViews(Context->GetMappings(), Settings->KeyGlyphs, Settings->KeyboardKeyBrush,
		Settings->GamepadKeyBrush))
	{
		for (const FBFKeyGlyph& Each : View.GamepadKeys)
		{
			if (!Shown.ContainsByPredicate([&Each](const FBFKeyGlyph& Other) { return Other.Key == Each.Key; }))
			{
				Shown.Add(Each);
			}
		}
	}
	TestTrue(FString::Printf(TEXT("The guide shows gamepad buttons (%d)"), Shown.Num()), Shown.Num() > 0);

	int32 Checked = 0;
	for (const FBFKeyGlyph& Entry : Shown)
	{
		const FString Name = FString::Printf(TEXT("%s '%s'"), *Entry.Key.ToString(), *Entry.Label.ToString());
		FPicture Picture;
		if (!TestTrue(Name + TEXT(": its picture is a kit texture with source pixels"), ReadPicture(Entry.Brush, Picture)))
		{
			continue;
		}
		UBFKeyGlyphWidget* Glyph = CreateWidget<UBFKeyGlyphWidget>(World, const_cast<UClass*>(GlyphClass));
		if (!TestNotNull(Name + TEXT(": the glyph widget"), Glyph) || !TestNotNull(Name + TEXT(": the glyph's picture"), Glyph->GetBackground()))
		{
			continue;
		}
		Glyph->SetGlyph(Entry);
		// Held until the glyph is measured: the user widget keeps only a weak pointer to its Slate widget.
		const TSharedRef<SWidget> Root = Glyph->TakeWidget();
		Root->SlatePrepass(1.f);
		const FGeometry RootGeometry = FGeometry::MakeRoot(Root->GetDesiredSize(), FSlateLayoutTransform());
		FGeometry LabelGeometry;
		FGeometry PictureGeometry;
		const TSharedPtr<SWidget> LabelWidget = Glyph->GetLabelText()->GetCachedWidget();
		const TSharedPtr<SWidget> PictureWidget = Glyph->GetBackground()->GetCachedWidget();
		if (!TestTrue(Name + TEXT(": Slate lays out the label"), LabelWidget.IsValid() && FindGeometry(Root, RootGeometry, LabelWidget.Get(), LabelGeometry))
			|| !TestTrue(Name + TEXT(": Slate lays out the picture"), PictureWidget.IsValid() && FindGeometry(Root, RootGeometry, PictureWidget.Get(), PictureGeometry)))
		{
			continue;
		}

		TestTrue(FString::Printf(TEXT("%s: the label is at least %.0f pt (%.1f)"), *Name, MinLabelSize, Glyph->GetLabelFont().Size),
			Glyph->GetLabelFont().Size >= MinLabelSize);
		const FBox2f Label = LocalBox(LabelGeometry);
		const FBox2f Drawn = LocalBox(PictureGeometry);
		TArray<FVector2f> InkInLabel;
		FString InkError;
		const bool bRead = ReadInk(Glyph->GetLabel(), Glyph->GetLabelFont(), Label.GetSize().X, InkInLabel, InkError);
		if (!TestTrue(FString::Printf(TEXT("%s: the label's glyphs are read (%s)"), *Name, *InkError), bRead)
			|| !TestTrue(FString::Printf(TEXT("%s: the label has ink"), *Name), InkInLabel.Num() > 0))
		{
			continue;
		}
		// Ink pixels in the picture's space, and their bounds.
		TArray<FVector2f> Ink;
		FBox2f InkBounds(ForceInit);
		for (const FVector2f& Pixel : InkInLabel)
		{
			Ink.Add(Pixel + Label.Min - Drawn.Min);
			InkBounds += Ink.Last();
			InkBounds += Ink.Last() + FVector2f(1.f, 1.f);
		}
		const FVector2f Size = Drawn.GetSize();

		// Every point of every ink pixel, grown by the clearance, falls on the inside of the button.
		int32 Outside = 0;
		FVector2f FirstOutside = FVector2f::ZeroVector;
		for (const FVector2f& Pixel : Ink)
		{
			for (float Y = -Clearance; Y <= 1.f + Clearance; Y += SampleStep)
			{
				for (float X = -Clearance; X <= 1.f + Clearance; X += SampleStep)
				{
					if (!IsInside(Picture, Pixel + FVector2f(X, Y), Size) && Outside++ == 0)
					{
						FirstOutside = Pixel + FVector2f(X, Y);
					}
				}
			}
		}
		UE_LOG(LogBossFight, Log, TEXT("BFControlsGuideFit %s size=%.1f picture=%s label=%s ink=%s ink pixels=%d points outside=%d"), *Name,
			Glyph->GetLabelFont().Size, *Drawn.ToString(), *Label.ToString(), *InkBounds.ToString(), Ink.Num(), Outside);
		if (Outside > 0)
		{
			// The picture as the test reads it, one character per unit: '_' inside the button, '#' outside, 'x' and 'X' the label's ink.
			for (int32 Y = 0; Y < FMath::CeilToInt32(Size.Y); ++Y)
			{
				FString Line;
				for (int32 X = 0; X < FMath::CeilToInt32(Size.X); ++X)
				{
					const FVector2f Point(X + 0.5f, Y + 0.5f);
					const bool bInside = IsInside(Picture, Point, Size);
					const bool bInk = Ink.ContainsByPredicate([&Point](const FVector2f& Pixel) { return FBox2f(Pixel, Pixel + FVector2f(1.f, 1.f)).IsInsideOrOn(Point); });
					Line.AppendChar(bInk ? (bInside ? TEXT('x') : TEXT('X')) : (bInside ? TEXT('_') : TEXT('#')));
				}
				UE_LOG(LogBossFight, Log, TEXT("BFControlsGuideFit %s %02d %s"), *Name, Y, *Line);
			}
		}
		TestEqual(FString::Printf(TEXT("%s: the label's ink, %.0f clear of the outline, lies inside the button (picture %s, ink %s, first point outside %s)"),
			*Name, Clearance, *Drawn.ToString(), *InkBounds.ToString(), *FirstOutside.ToString()), Outside, 0);
		++Checked;
	}
	TestEqual(TEXT("Every gamepad button the guide shows was checked"), Checked, Shown.Num());
	return true;
}

bool FBFControlsGuideColumnFitTest::RunTest(const FString& Parameters)
{
	using namespace BFControlsGuideFitTestData;

	const UBFPauseMenuSettings* Settings = LoadObject<UBFPauseMenuSettings>(nullptr, SettingsPath);
	const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, MappingContextPath);
	const UClass* RowClass = LoadObject<UClass>(nullptr, RowClassPath);
	UWorld* World = FindEditorWorld();
	if (!TestNotNull(TEXT("DA_PauseMenu loads"), Settings) || !TestNotNull(TEXT("IMC_Player loads"), Context) || !TestNotNull(TEXT("WBP_ControlsGuideRow loads"), RowClass)
		|| !TestNotNull(TEXT("The editor world"), World) || !TestTrue(TEXT("Slate runs"), FSlateApplication::IsInitialized()))
	{
		return false;
	}

	const TArray<FBFControlsGuideRowView> Views = BFControlsGuideRules::BuildRowViews(Context->GetMappings(), Settings->KeyGlyphs, Settings->KeyboardKeyBrush,
		Settings->GamepadKeyBrush);
	TestTrue(TEXT("IMC_Player gives the guide rows"), Views.Num() > 0);
	for (const FBFControlsGuideRowView& View : Views)
	{
		UBFControlsGuideRowWidget* Row = CreateWidget<UBFControlsGuideRowWidget>(World, const_cast<UClass*>(RowClass));
		if (!TestNotNull(TEXT("The row widget"), Row))
		{
			continue;
		}
		Row->SetRow(View);
		// Held until the row is measured: the user widget keeps only a weak pointer to its Slate widget.
		const TSharedRef<SWidget> RowRoot = Row->TakeWidget();
		RowRoot->SlatePrepass(1.f);
		const FString Name = View.ActionName.ToString();
		const TPair<const TCHAR*, const TCHAR*> Columns[] = { { TEXT("KeyboardKeys"), TEXT("SizeBox_Keyboard") }, { TEXT("GamepadKeys"), TEXT("SizeBox_Gamepad") } };
		for (const TPair<const TCHAR*, const TCHAR*>& Column : Columns)
		{
			const UWidget* Keys = Row->GetWidgetFromName(Column.Key);
			const USizeBox* Box = Cast<USizeBox>(Row->GetWidgetFromName(Column.Value));
			if (!TestNotNull(FString::Printf(TEXT("%s: %s"), *Name, Column.Key), Keys) || !TestNotNull(FString::Printf(TEXT("%s: %s"), *Name, Column.Value), Box))
			{
				continue;
			}
			const float Width = Keys->GetDesiredSize().X;
			const bool bHasKeys = FCString::Strcmp(Column.Key, TEXT("KeyboardKeys")) == 0 ? View.KeyboardKeys.Num() > 0 : View.GamepadKeys.Num() > 0;
			UE_LOG(LogBossFight, Log, TEXT("BFControlsGuideFit row '%s' %s width=%.1f column=%.1f"), *Name, Column.Key, Width, Box->GetWidthOverride());
			if (bHasKeys)
			{
				TestTrue(FString::Printf(TEXT("%s: the %s are measured (%.1f)"), *Name, Column.Key, Width), Width > 0.f);
			}
			TestTrue(FString::Printf(TEXT("%s: the %s (%.1f) stay %.0f inside their column (%.1f)"), *Name, Column.Key, Width, ColumnGap, Box->GetWidthOverride()),
				Width + ColumnGap <= Box->GetWidthOverride());
		}
	}
	return true;
}

#endif
