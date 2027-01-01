#include "BFTuningPanel.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BFCheatSubsystem.h"
#include "BFSoundSwitches.h"
#include "BFTuningApply.h"
#include "BFTuningNames.h"
#include "BFTuningStyle.h"
#include "BFTuningSubsystem.h"
#include "BFTuningValues.h"
#include "BFTuningWidgets.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Player/BFIntroSubsystem.h"
#include "Slate/SGameLayerManager.h"
#include "SlateIM.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"

namespace
{
	constexpr float SmallWindowWidth = 360.f;
	constexpr float ControlWidth = 128.f;
	constexpr float CheatControlWidth = 150.f;
	const FVector2f SearchWindowSize(1080.f, 660.f);
	constexpr float SearchWindowMinWidth = 560.f;
	constexpr float WindowMargin = 14.f;
	// The sizes above are for this height.
	constexpr float DesignHeight = 1080.f;

	void BeginRow(const FMargin& Padding = FMargin(10.f, 3.f))
	{
		SlateIM::Padding(Padding);
		SlateIM::HAlign(HAlign_Fill);
		SlateIM::BeginHorizontalStack();
	}

	void EndRow()
	{
		SlateIM::EndHorizontalStack();
	}

	void Text(const FString& Text, const FLinearColor& Color, const FTextBlockStyle& Style, const FMargin& Padding = FMargin(0.f))
	{
		SlateIM::Padding(Padding);
		SlateIM::VAlign(VAlign_Center);
		SlateIM::Text(Text, { .Color = Color, .Style = &Style });
	}

	// Takes the room that is left, so what follows stands at the right.
	void FillText(const FString& Label, const FLinearColor& Color, const FTextBlockStyle& Style)
	{
		SlateIM::Fill();
		SlateIM::HAlign(HAlign_Fill);
		Text(Label, Color, Style);
	}

	bool Button(const FString& Label, const FButtonStyle& Style, const FMargin& Padding = FMargin(3.f, 0.f))
	{
		SlateIM::Padding(Padding);
		SlateIM::VAlign(VAlign_Center);
		return SlateIM::Button(Label, { .Style = &Style });
	}

	void DrawLine()
	{
		SlateIM::Padding(FMargin(0.f, 4.f));
		SlateIM::HAlign(HAlign_Fill);
		SlateIM::Image(&FBFTuningStyle::Get().Line, { .ColorAndOpacity = FLinearColor::White, .DesiredSize = FVector2D(1.0, 1.0) });
	}

	bool CheckRow(const FString& Label, bool& bState)
	{
		const FBFTuningStyle& Style = FBFTuningStyle::Get();
		BeginRow();
		FillText(Label, Style.Bright, Style.Text);
		SlateIM::Padding(FMargin(0.f));
		SlateIM::VAlign(VAlign_Center);
		const bool bChanged = SlateIM::CheckBox(bState, { .CheckBoxStyle = &Style.Check });
		EndRow();
		return bChanged;
	}

	TSharedRef<SWidget> MakeVitalBox(const TFunction<UAbilitySystemComponent*()>& GetASC, const FGameplayAttribute& Current, const FGameplayAttribute& Max, double Min, TFunction<void(double)> Set)
	{
		const auto Read = [GetASC](const FGameplayAttribute& Attribute) { const UAbilitySystemComponent* ASC = GetASC(); return ASC ? static_cast<double>(ASC->GetNumericAttribute(Attribute)) : 0.0; };
		BFTuningWidgets::FBFNumberBox Box;
		Box.Get = [Read, Current] { return Read(Current); };
		Box.Set = MoveTemp(Set);
		Box.Format = [Read, Max](double Number)
		{
			FNumberFormattingOptions Options;
			Options.MaximumFractionalDigits = 0;
			return FText::Format(INVTEXT("{0} / {1}"), FText::AsNumber(Number, &Options), FText::AsNumber(Read(Max), &Options));
		};
		Box.GetSliderRange = [Read, Max, Min] { return FVector2d(Min, FMath::Max(Read(Max), Min + 1.0)); };
		Box.Min = Min;
		Box.Step = 1.0;
		return SNew(SBox).WidthOverride(CheatControlWidth)[ BFTuningWidgets::MakeNumberBox(Box) ];
	}

	// A wrap of SlateIM starts at the left.
	TSharedRef<SWidget> MakeTags(const TArray<FString>& Names)
	{
		const FBFTuningStyle& Style = FBFTuningStyle::Get();
		const TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true).HAlign(HAlign_Right);
		for (const FString& Name : Names)
		{
			Box->AddSlot().Padding(2.f)
			[
				SNew(SBorder).BorderImage(&Style.Tag).Padding(FMargin(7.f, 1.f))
				[
					SNew(STextBlock).TextStyle(&Style.Small).ColorAndOpacity(Style.Accent).Text(FText::FromString(Name))
				]
			];
		}
		return Box;
	}
}

FBFTuningPanel::FBFTuningPanel(UBFTuningSubsystem& InTuning)
	: FSlateIMWidgetBase(TEXT("BFTuningPanel"))
	, Owner(&InTuning)
{
}

void FBFTuningPanel::ForgetEntries()
{
	Controls.Reset();
	Lines.Reset();
	List.Reset();
	LinesKey.Reset();
	Message.Reset();
}

void FBFTuningPanel::DrawWidget(float DeltaTime)
{
	UBFTuningSubsystem* Tuning = Owner.Get();
	// The widgets of a local player are under the menus and the black of a retry. A layer of the game is over them.
	UGameViewportClient* Client = Tuning ? Tuning->GetWorld()->GetGameViewport() : nullptr;
	if (!Client || !SlateIM::CanUpdateSlateIM())
	{
		return;
	}
	FVector2D Viewport;
	Client->GetViewportSize(Viewport);
	const float ScreenScale = FMath::Max(static_cast<float>(Viewport.Y) / DesignHeight, 1.f);
	// The scale of the window differs between a view of the editor, a new window of PIE and a package. GetDPIScale gives that of the monitor.
	const TSharedPtr<IGameLayerManager> Layers = Client->GetGameLayerManager();
	const float LayerScale = Layers ? Layers->GetViewportWidgetHostGeometry().Scale : 1.f;
	const float Scale = ScreenScale / FMath::Max(LayerScale, 0.1f);

	if (SlateIM::BeginViewportRoot(GetWidgetName(), Client, SlateIM::FViewportParams{ .Layout = { .Anchors = FAnchors(1.f, 0.f), .Offset = FVector2f(-WindowMargin, WindowMargin), .Alignment = FVector2f(1.f, 0.f), .Scale = Scale } }))
	{
		DrawSmallWindow(*Tuning);
	}
	SlateIM::EndRoot();

	if (bSearchOpen)
	{
		// In the middle, but never under the small window: a narrow view of the editor has no room for both.
		const float ScreenWidth = static_cast<float>(Viewport.X) / ScreenScale;
		const float FreeRight = ScreenWidth - SmallWindowWidth - 2.f * WindowMargin;
		const float Width = FMath::Clamp(FreeRight - WindowMargin, SearchWindowMinWidth, SearchWindowSize.X);
		const float ToLeft = FMath::Max((ScreenWidth + Width) * 0.5f - FreeRight, 0.f);
		if (SlateIM::BeginViewportRoot(TEXT("BFTuningSearch"), Client, SlateIM::FViewportParams{ .Layout = { .Anchors = FAnchors(0.5f, 0.5f), .Offset = FVector2f(-ToLeft, 0.f), .Alignment = FVector2f(0.5f, 0.5f), .ZOrder = 9999, .Scale = Scale } }))
		{
			DrawSearchWindow(*Tuning, Width);
		}
		SlateIM::EndRoot();
	}
}

void FBFTuningPanel::DrawControl(const FString& Key, TFunctionRef<TSharedRef<SWidget>()> Make)
{
	TSharedRef<SWidget>* Control = Controls.Find(Key);
	if (!Control)
	{
		Control = &Controls.Add(Key, Make());
	}
	SlateIM::Padding(FMargin(0.f));
	SlateIM::VAlign(VAlign_Center);
	SlateIM::Widget(*Control);
}

void FBFTuningPanel::DrawSmallWindow(UBFTuningSubsystem& Tuning)
{
	SlateIM::MinWidth(SmallWindowWidth);
	SlateIM::MaxWidth(SmallWindowWidth);
	SlateIM::BeginBorder(&FBFTuningStyle::Get().Window, { .ContentPadding = FMargin(0.f, 6.f) });
	DrawHeader(Tuning);
	DrawSound();
	DrawCameraView(Tuning);
	DrawLine();
	DrawPins(Tuning);
	DrawLine();
	if (UBFCheatSubsystem* Cheats = Tuning.GetWorld()->GetSubsystem<UBFCheatSubsystem>())
	{
		DrawCheats(*Cheats);
		DrawLine();
		DrawAttack(Tuning, *Cheats);
	}
	SlateIM::EndBorder();
}

void FBFTuningPanel::DrawHeader(UBFTuningSubsystem& Tuning)
{
	const FBFTuningStyle& Style = FBFTuningStyle::Get();
	const int32 Count = Tuning.GetSession().GetChanges().Num();
	BeginRow();
	Text(TEXT("조정"), Style.Bright, Style.Title);
	SlateIM::Fill();
	SlateIM::HAlign(HAlign_Fill);
	Text(Count > 0 ? FString::Printf(TEXT("%d개 바꿈"), Count) : FString(), Style.Accent, Style.Text, FMargin(8.f, 0.f));
	if (Button(TEXT("+ 값 찾기"), bSearchOpen ? Style.ButtonOn : Style.Button))
	{
		bSearchOpen = !bSearchOpen;
	}
	if (Button(TEXT("내보내기"), Style.ButtonAccent, FMargin(3.f, 0.f, 0.f, 0.f)))
	{
		Message = Tuning.Export(Memo);
	}
	EndRow();
	if (Count > 0)
	{
		BeginRow();
		SlateIM::Fill();
		SlateIM::HAlign(HAlign_Fill);
		SlateIM::Padding(FMargin(0.f));
		SlateIM::EditableText(Memo, { .HintText = TEXT("메모 한 줄"), .Style = &Style.Field });
		if (Button(TEXT("모두 되돌리기"), Style.Button, FMargin(6.f, 0.f, 0.f, 0.f)))
		{
			Tuning.GetSession().RevertAll();
		}
		EndRow();
	}
	if (!Message.IsEmpty())
	{
		BeginRow();
		FillText(Message, Style.Dim, Style.Small);
		EndRow();
	}
}

void FBFTuningPanel::DrawSound()
{
	struct FSwitch
	{
		EBFSoundSwitch Switch;
		const TCHAR* Name;
		const TCHAR* Note;
	};
	const FBFTuningStyle& Style = FBFTuningStyle::Get();
	BeginRow();
	FillText(TEXT("소리"), Style.Bright, Style.Text);
	for (const FSwitch& Each : { FSwitch{ EBFSoundSwitch::Speaker, TEXT("스피커"), TEXT("꺼도 녹음에는 소리가 남습니다") },
		FSwitch{ EBFSoundSwitch::BGM, TEXT("BGM"), TEXT("게임의 음악입니다. 꺼도 곡은 계속 나아갑니다") },
		FSwitch{ EBFSoundSwitch::SFX, TEXT("SFX"), TEXT("음악 말고 게임의 모든 소리입니다") } })
	{
		const bool bOn = BFSoundSwitches::IsOn(Each.Switch);
		SlateIM::SetToolTip(FString::Printf(TEXT("%s: %s\n%s"), Each.Name, bOn ? TEXT("켜짐. 누르면 끕니다") : TEXT("꺼짐. 누르면 켭니다"), Each.Note));
		if (Button(Each.Name, bOn ? Style.ButtonOn : Style.ButtonOff, FMargin(3.f, 0.f, 0.f, 0.f)))
		{
			BFSoundSwitches::Set(Each.Switch, !bOn);
		}
	}
	EndRow();
}

void FBFTuningPanel::DrawCameraView(UBFTuningSubsystem& Tuning)
{
	struct FView
	{
		EBFCameraView View;
		const TCHAR* Name;
		const TCHAR* Note;
	};
	FBFCameraViews& Views = Tuning.GetCameraViews();
	if (!Views.HasRigs())
	{
		return;
	}
	const FBFTuningStyle& Style = FBFTuningStyle::Get();
	const TOptional<EBFCameraView> Chosen = Views.GetChosen(Tuning.GetSession());
	BeginRow();
	FillText(TEXT("시야각"), Style.Bright, Style.Text);
	for (const FView& Each : { FView{ EBFCameraView::Original, TEXT("63"), TEXT("63도, 저장된 자리입니다") },
		FView{ EBFCameraView::Before75, TEXT("75"), TEXT("75도, 바꾸기 전의 자리입니다") },
		FView{ EBFCameraView::Before90, TEXT("90"), TEXT("90도, 바꾸기 전의 자리입니다. 기사와 드래곤이 작게 보입니다") } })
	{
		SlateIM::SetToolTip(FString::Printf(TEXT("%s\n자유와 록온에 함께 걸립니다"), Each.Note));
		if (Button(Each.Name, Chosen == Each.View ? Style.ButtonOn : Style.Button, FMargin(3.f, 0.f, 0.f, 0.f)))
		{
			Views.Choose(Tuning.GetSession(), Each.View);
		}
	}
	EndRow();
}

const UBFBossAttackDefinition* FBFTuningPanel::GetChosenAttack(UBFTuningSubsystem& Tuning) const
{
	const TArray<TWeakObjectPtr<const UBFBossAttackDefinition>>& Attacks = Tuning.GetAttacks();
	return Attacks.IsValidIndex(ChosenAttack) ? Attacks[ChosenAttack].Get() : nullptr;
}

void FBFTuningPanel::DrawPins(UBFTuningSubsystem& Tuning)
{
	// A pin taken away in the search window during this frame would shift the lines below it.
	const TArray<FString> Pins = Tuning.GetPins();
	for (const FString& Pin : Pins)
	{
		DrawPin(Tuning, Pin);
	}
	if (Pins.IsEmpty())
	{
		BeginRow();
		Text(TEXT("값 찾기에서 자주 쓰는 값을 꽂는다"), FBFTuningStyle::Get().Dim, FBFTuningStyle::Get().Small);
		EndRow();
	}
}

void FBFTuningPanel::DrawPin(UBFTuningSubsystem& Tuning, const FString& PinId)
{
	const FBFTuningStyle& Style = FBFTuningStyle::Get();
	const bool bChosen = PinId == BFTuningNames::ChosenAttackPlayRate;
	const UBFBossAttackDefinition* Attack = bChosen ? GetChosenAttack(Tuning) : nullptr;
	const FBFTuningEntry* Entry = Tuning.FindEntry(Attack ? Attack->GetPackage()->GetName() + TEXT(":PlayRate") : PinId);
	if (!Entry)
	{
		// The value belongs to a fight that is not in this level.
		return;
	}
	const FString Id = Entry->GetId();
	const FString Override = BFTuningApply::FindOverride(*Entry);
	BeginRow();
	SlateIM::SetToolTip(BFTuningWidgets::DescribeSource(*Entry) + TEXT("\n먹는 때: ") + BFTuningCatalog::GetName(Entry->Timing) + (Entry->Note.IsEmpty() ? TEXT("") : TEXT("\n")) + Entry->Note);
	FillText(bChosen ? TEXT("고른 공격의 재생 속도") : Entry->Label, Style.Bright, Style.Text);
	// The chosen attack can have a pin of its own, and one widget cannot stand in two lines.
	DrawControl(PinId + Id, [&Tuning, Entry] { return BFTuningWidgets::MakeValue(Tuning, *Entry, Entry->Kind == EBFTuningKind::Numbers ? 200.f : ControlWidth); });
	EndRow();
	if (!Entry->bDial)
	{
		// The name of a property alone does not say which of the attacks it belongs to.
		BeginRow(FMargin(10.f, 0.f, 10.f, 3.f));
		FillText(BFTuningWidgets::DescribeSource(*Entry), Style.Dim, Style.Small);
		EndRow();
	}
	if (!Override.IsEmpty())
	{
		BeginRow();
		FillText(Override, Style.Accent, Style.Small);
		EndRow();
	}
}

void FBFTuningPanel::DrawCheats(UBFCheatSubsystem& Cheats)
{
	const FBFTuningStyle& Style = FBFTuningStyle::Get();
	const TWeakObjectPtr<UBFCheatSubsystem> Weak(&Cheats);
	BeginRow();
	if (Button(bCheatsOpen ? TEXT("▼  치트") : TEXT("▶  치트"), Style.ButtonBare, FMargin(0.f)))
	{
		bCheatsOpen = !bCheatsOpen;
	}
	SlateIM::Fill();
	SlateIM::HAlign(HAlign_Fill);
	TArray<FString> Names = Cheats.GetActiveNames();
	// The button of the repeat shows that it is on.
	Names.Remove(Cheats.GetRepeatName());
	DrawControl(TEXT("tags ") + FString::Join(Names, TEXT("|")), [&Names] { return MakeTags(Names); });
	EndRow();
	if (!bCheatsOpen)
	{
		return;
	}

	const auto Head = [&Style](const TCHAR* Name)
	{
		BeginRow(FMargin(10.f, 6.f, 10.f, 1.f));
		FillText(Name, Style.Dim, Style.Small);
		EndRow();
	};
	const auto VitalRow = [&](const TCHAR* Key, const TCHAR* Label, bool bPlayer, const FGameplayAttribute& Current, const FGameplayAttribute& Max, double Min, TFunction<void(double)> Set)
	{
		BeginRow();
		FillText(Label, Style.Bright, Style.Text);
		DrawControl(Key, [&]
		{
			return MakeVitalBox([Weak, bPlayer]
			{
				const AActor* Character = !Weak.IsValid() ? nullptr : bPlayer ? static_cast<AActor*>(Weak->FindPlayer()) : Weak->FindBoss();
				return BFTuningValues::FindAbilitySystem(Character);
			}, Current, Max, Min, MoveTemp(Set));
		});
		EndRow();
	};
	const auto EndButtons = [&Style](const TCHAR* Fill, bool& bFill, bool& bKill)
	{
		BeginRow(FMargin(10.f, 4.f));
		bFill = Button(Fill, Style.Button, FMargin(0.f));
		FillText(FString(), Style.Bright, Style.Text);
		bKill = Button(TEXT("즉사"), Style.ButtonDanger, FMargin(0.f));
		EndRow();
	};

	Head(TEXT("기사"));
	VitalRow(TEXT("cheat.player.hp"), TEXT("지금 HP"), true, UBFCombatAttributeSet::GetHPAttribute(), UBFCombatAttributeSet::GetMaxHPAttribute(), 1.0, [Weak](double Number) { Weak->SetPlayerHP(Number); });
	VitalRow(TEXT("cheat.player.stamina"), TEXT("지금 Stamina"), true, UBFPlayerAttributeSet::GetStaminaAttribute(), UBFPlayerAttributeSet::GetMaxStaminaAttribute(), 0.0, [Weak](double Number) { Weak->SetPlayerStamina(Number); });
	BeginRow();
	FillText(TEXT("무적"), Style.Bright, Style.Text);
	DrawControl(TEXT("cheat.invulnerability"), [Weak]
	{
		return SNew(SBox).WidthOverride(CheatControlWidth)[ BFTuningWidgets::MakeDropdown({ TEXT("꺼짐"), TEXT("피해 없음"), TEXT("맞지 않음") }, [Weak] { return Weak.IsValid() ? static_cast<int32>(Weak->GetInvulnerability()) : 0; },
			[Weak](int32 Index) { Weak->SetInvulnerability(static_cast<EBFInvulnerability>(Index)); }, [Weak] { return Weak.IsValid() && Weak->GetInvulnerability() != EBFInvulnerability::Off; }) ];
	});
	EndRow();
	bool bStamina = Cheats.IsStaminaUnlimited();
	if (CheckRow(TEXT("Stamina 무한"), bStamina))
	{
		Cheats.SetStaminaUnlimited(bStamina);
	}
	bool bFlask = Cheats.IsFlaskUnlimited();
	if (CheckRow(TEXT("Flask 무한"), bFlask))
	{
		Cheats.SetFlaskUnlimited(bFlask);
	}
	bool bFill = false;
	bool bKill = false;
	EndButtons(TEXT("모두 채우기"), bFill, bKill);
	if (bFill)
	{
		Cheats.FillPlayer();
	}
	if (bKill)
	{
		Cheats.KillPlayer();
	}

	Head(TEXT("드래곤"));
	VitalRow(TEXT("cheat.boss.hp"), TEXT("지금 HP"), false, UBFCombatAttributeSet::GetHPAttribute(), UBFCombatAttributeSet::GetMaxHPAttribute(), 1.0, [Weak](double Number) { Weak->SetBossHP(Number); });
	bool bUndying = Cheats.IsBossUndying();
	if (CheckRow(TEXT("안 죽음 (HP 1에서 멈춤)"), bUndying))
	{
		Cheats.SetBossUndying(bUndying);
	}
	bool bHeldStill = Cheats.IsBossHeldStill();
	if (CheckRow(TEXT("가만히 있기 (AI 끄기)"), bHeldStill))
	{
		Cheats.SetBossHeldStill(bHeldStill);
	}
	EndButtons(TEXT("HP 채우기"), bFill, bKill);
	if (bFill)
	{
		Cheats.FillBoss();
	}
	if (bKill)
	{
		Cheats.KillBoss();
	}

	Head(TEXT("판 전체"));
	BeginRow();
	FillText(TEXT("게임 속도"), Style.Bright, Style.Text);
	for (const TPair<const TCHAR*, float>& Speed : { TPair<const TCHAR*, float>(TEXT("1/4"), 0.25f), TPair<const TCHAR*, float>(TEXT("1/2"), 0.5f), TPair<const TCHAR*, float>(TEXT("1배"), 1.f) })
	{
		if (Button(Speed.Key, FMath::IsNearlyEqual(Cheats.GetGameSpeed(), Speed.Value) ? Style.ButtonOn : Style.Button, FMargin(1.f, 0.f, 0.f, 0.f)))
		{
			Cheats.SetGameSpeed(Speed.Value);
		}
	}
	EndRow();
	bool bHits = Cheats.AreHitsShown();
	if (CheckRow(TEXT("공격 판정 보기"), bHits))
	{
		Cheats.SetHitsShown(bHits);
	}
	bool bStepTurn = Cheats.IsStepTurnOn();
	if (CheckRow(TEXT("록온 중 45도부터 스텝으로 돌기"), bStepTurn))
	{
		Cheats.SetStepTurnOn(bStepTurn);
	}
	const UBFIntroSubsystem* Intro = Cheats.GetWorld()->GetSubsystem<UBFIntroSubsystem>();
	bool bSkipped = !Intro || Intro->GetPhase() == EBFIntroPhase::Done;
	if (CheckRow(TEXT("등장 장면 건너뛰기"), bSkipped) && bSkipped)
	{
		Cheats.SkipIntro();
	}
}

void FBFTuningPanel::DrawAttack(UBFTuningSubsystem& Tuning, UBFCheatSubsystem& Cheats)
{
	const FBFTuningStyle& Style = FBFTuningStyle::Get();
	const TWeakObjectPtr<UBFCheatSubsystem> Weak(&Cheats);
	// The console can choose the attack too.
	const int32 Repeated = Cheats.GetRepeatedAttack() ? Tuning.GetAttacks().IndexOfByKey(Cheats.GetRepeatedAttack()) : INDEX_NONE;
	ChosenAttack = Repeated == INDEX_NONE ? ChosenAttack : Repeated;
	BeginRow(FMargin(10.f, 2.f));
	SlateIM::Fill();
	SlateIM::HAlign(HAlign_Fill);
	DrawControl(TEXT("attack"), [this, &Tuning, Weak]
	{
		TArray<FString> Names;
		for (const TWeakObjectPtr<const UBFBossAttackDefinition>& Attack : Tuning.GetAttacks())
		{
			Names.Add(Attack.IsValid() ? BFTuningNames::GetAttackName(Attack->GetName()) : FString());
		}
		return SNew(SBox).WidthOverride(158.f)[ BFTuningWidgets::MakeDropdown(Names, [this] { return ChosenAttack; }, [this, Weak, WeakTuning = TWeakObjectPtr<UBFTuningSubsystem>(&Tuning)](int32 Index)
		{
			ChosenAttack = Index;
			if (Weak.IsValid() && WeakTuning.IsValid() && Weak->GetRepeatedAttack())
			{
				Weak->RepeatAttack(GetChosenAttack(*WeakTuning));
			}
		}) ];
	});
	const bool bRepeats = Cheats.GetRepeatedAttack() != nullptr;
	if (Button(TEXT("이 공격 반복"), bRepeats ? Style.ButtonOn : Style.Button))
	{
		Cheats.RepeatAttack(bRepeats ? nullptr : GetChosenAttack(Tuning));
	}
	if (Button(TEXT("자리로"), Style.Button, FMargin(3.f, 0.f, 0.f, 0.f)))
	{
		Cheats.BackToStart();
	}
	EndRow();
}

void FBFTuningPanel::UpdateLines(UBFTuningSubsystem& Tuning)
{
	const FBFTuningSession& Session = Tuning.GetSession();
	FString Key = FString::Printf(TEXT("%d|%d|%s"), Category ? static_cast<int32>(*Category) : -1, bChangedOnly ? 1 : 0, *Search);
	if (bChangedOnly)
	{
		// While the mouse drags a value over its original, its line stays.
		if (!Lines.IsEmpty() && FSlateApplication::Get().GetMouseCaptureWindow())
		{
			return;
		}
		Key += FString::JoinBy(Session.GetChanges(), TEXT("|"), [](const FBFTuningChange& Change) { return Change.Entry.GetId(); });
	}
	if (Key == LinesKey)
	{
		return;
	}
	LinesKey = Key;
	Lines.Reset();
	ValueLineCount = 0;
	FString Asset;
	for (const FBFTuningEntry& Entry : Tuning.GetEntries())
	{
		if ((Category && Entry.Category != *Category) || (bChangedOnly && !Session.Find(Entry.GetId())) || !BFTuningCatalog::Matches(Entry, Search))
		{
			continue;
		}
		if (Entry.Asset != Asset)
		{
			Asset = Entry.Asset;
			Lines.Add(MakeShared<FLine>(FLine{ Entry.GetAssetName(), {} }));
		}
		Lines.Add(MakeShared<FLine>(FLine{ FString(), Entry }));
		++ValueLineCount;
	}
	List->RequestListRefresh();
	List->ScrollToTop();
}

// A button of SlateIM keeps its text in the middle.
TSharedRef<SWidget> FBFTuningPanel::MakeCategories()
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	const auto Add = [this, &Box](const TCHAR* Name, TOptional<EBFTuningCategory> Each, bool bOnlyChanged)
	{
		const auto IsChosen = [this, Each, bOnlyChanged] { return Category == Each && (Each || bChangedOnly == bOnlyChanged); };
		const auto AddButton = [&](const FButtonStyle& ButtonStyle, bool bShownWhenChosen)
		{
			Box->AddSlot().AutoHeight().Padding(0.f, 1.f)
			[
				SNew(SButton)
				.ButtonStyle(&ButtonStyle)
				.HAlign(HAlign_Left)
				.Visibility_Lambda([IsChosen, bShownWhenChosen] { return IsChosen() == bShownWhenChosen ? EVisibility::Visible : EVisibility::Collapsed; })
				.OnClicked_Lambda([this, Each, bOnlyChanged]
				{
					Category = Each;
					bChangedOnly = Each ? bChangedOnly : bOnlyChanged;
					return FReply::Handled();
				})
				[
					SNew(STextBlock).TextStyle(&FBFTuningStyle::Get().Text).ColorAndOpacity(FSlateColor::UseForeground()).Text(FText::FromString(Name))
				]
			];
		};
		AddButton(FBFTuningStyle::Get().ButtonOn, true);
		AddButton(FBFTuningStyle::Get().ButtonBare, false);
	};
	Add(TEXT("전체"), {}, false);
	for (const EBFTuningCategory Each : { EBFTuningCategory::Dragon, EBFTuningCategory::Player, EBFTuningCategory::Camera, EBFTuningCategory::HitFeel, EBFTuningCategory::UIAndSound })
	{
		Add(BFTuningCatalog::GetName(Each), Each, false);
	}
	Add(TEXT("바꾼 것"), {}, true);
	return SNew(SBox).WidthOverride(138.f)[ Box ];
}

void FBFTuningPanel::DrawSearchWindow(UBFTuningSubsystem& Tuning, float Width)
{
	const FBFTuningStyle& Style = FBFTuningStyle::Get();
	if (!List)
	{
		SAssignNew(List, SListView<FLinePtr>)
			.ListItemsSource(&Lines)
			.SelectionMode(ESelectionMode::None)
			.OnGenerateRow_Lambda([this, &Style](FLinePtr Line, const TSharedRef<STableViewBase>& Table)
			{
				const TSharedRef<SWidget> Content = !Line->Head.IsEmpty() || !Owner.IsValid()
					? StaticCastSharedRef<SWidget>(SNew(STextBlock).TextStyle(&Style.Small).ColorAndOpacity(Style.Dim).Text(FText::FromString(Line->Head)))
					: BFTuningWidgets::MakeRow(*Owner, Line->Entry, RowValueWidth);
				return SNew(STableRow<FLinePtr>, Table).Style(&Style.Row).Padding(Line->Head.IsEmpty() ? FMargin(4.f, 4.f) : FMargin(4.f, 12.f, 4.f, 2.f))[ Content ];
			});
	}
	const float ValueWidth = FMath::Max(Width * 0.25f, 150.f);
	if (!FMath::IsNearlyEqual(ValueWidth, RowValueWidth))
	{
		RowValueWidth = ValueWidth;
		List->RebuildList();
	}
	UpdateLines(Tuning);

	SlateIM::MinWidth(Width);
	SlateIM::MaxWidth(Width);
	SlateIM::MinHeight(SearchWindowSize.Y);
	SlateIM::MaxHeight(SearchWindowSize.Y);
	SlateIM::BeginBorder(&Style.Window, { .ContentPadding = FMargin(0.f, 8.f) });
	BeginRow(FMargin(12.f, 2.f));
	SlateIM::Fill();
	SlateIM::HAlign(HAlign_Fill);
	SlateIM::Padding(FMargin(0.f));
	SlateIM::EditableText(Search, { .HintText = TEXT("이름으로 찾기"), .Style = &Style.Field });
	if (Button(TEXT("바꾼 것만"), bChangedOnly ? Style.ButtonOn : Style.Button, FMargin(8.f, 0.f, 0.f, 0.f)))
	{
		bChangedOnly = !bChangedOnly;
	}
	if (Button(TEXT("Esc 닫기"), Style.Button, FMargin(8.f, 0.f, 0.f, 0.f)))
	{
		bSearchOpen = false;
	}
	EndRow();
	DrawLine();

	SlateIM::Fill();
	SlateIM::HAlign(HAlign_Fill);
	SlateIM::Padding(FMargin(6.f, 0.f));
	SlateIM::BeginHorizontalStack();
	SlateIM::VAlign(VAlign_Top);
	SlateIM::Padding(FMargin(0.f));
	if (!Categories)
	{
		Categories = MakeCategories();
	}
	SlateIM::Widget(Categories.ToSharedRef());
	SlateIM::Fill();
	SlateIM::HAlign(HAlign_Fill);
	SlateIM::VAlign(VAlign_Fill);
	SlateIM::Padding(FMargin(10.f, 0.f, 0.f, 0.f));
	SlateIM::Widget(List.ToSharedRef());
	SlateIM::EndHorizontalStack();

	DrawLine();
	BeginRow(FMargin(12.f, 2.f));
	FillText(FString::Printf(TEXT("값 %d개. 꽂은 값은 작은 창에 남는다. [ ] 안은 바꾼 값이 먹는 때다"), ValueLineCount), Style.Dim, Style.Small);
	EndRow();
	SlateIM::EndBorder();
}
