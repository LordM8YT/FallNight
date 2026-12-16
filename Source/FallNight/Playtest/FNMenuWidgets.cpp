#include "FNMenuWidgets.h"

#include "FNAudio.h"
#include "FNBRPlayerController.h"
#include "FNHudWidget.h"
#include "FNPlaytestSessionSubsystem.h"
#include "FNSettings.h"
#include "FNCharacter.h"
#include "FNVersion.h"
#include "FNFeedback.h"
#include "FNGameState.h"
#include "FNPlayerState.h"
#include "Misc/Paths.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Styling/SlateTypes.h"

namespace
{
	const FLinearColor Dark(0.012f, 0.016f, 0.02f, 1.f);
	const FLinearColor PanelCol(0.015f, 0.02f, 0.025f, 0.78f);
	const FLinearColor PanelStrong(0.012f, 0.016f, 0.02f, 0.92f);
	const FLinearColor Accent(1.f, 0.6f, 0.16f, 1.f);
	const FLinearColor Muted(0.62f, 0.66f, 0.62f, 1.f);
	const FLinearColor Bone(0.92f, 0.9f, 0.84f, 1.f);

	FSlateBrush ColorBrush(const FLinearColor& C, float Corner = 2.f)
	{
		FSlateBrush B;
		// No resource + Image draws a solid quad in the tint colour.
		B.DrawAs = ESlateBrushDrawType::Image;
		B.TintColor = FSlateColor(C);
		return B;
	}

	FString OnOff(bool b) { return b ? FNLoc(TEXT("ON"), TEXT("PÅ")) : FNLoc(TEXT("OFF"), TEXT("AV")); }
	FString Pct(float V) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.f)); }
}

// ---------------------------------------------------------------- controls

void UFNMenuButton::Init(TFunction<void()> InOnPress)
{
	OnPress = MoveTemp(InOnPress);
	OnClicked.AddUniqueDynamic(this, &UFNMenuButton::HandleClicked);
	OnHovered.AddUniqueDynamic(this, &UFNMenuButton::HandleHovered);
	OnUnhovered.AddUniqueDynamic(this, &UFNMenuButton::HandleUnhovered);
}

void UFNMenuButton::HandleClicked()
{
	FNAudio::UIClick(GetWorld(), true);
	if (OnPress)
	{
		// Copy: the callback may rebuild the menu that owns this button.
		TFunction<void()> Fn = OnPress;
		Fn();
	}
}

void UFNMenuButton::HandleHovered()
{
	FNAudio::UIClick(GetWorld(), false);
	if (Label)
	{
		Label->SetColorAndOpacity(FSlateColor(Dark));
	}
}

void UFNMenuButton::HandleUnhovered()
{
	if (Label)
	{
		Label->SetColorAndOpacity(FSlateColor(Bone));
	}
}

void UFNMenuSlider::Init(TFunction<void(float)> InOnChange)
{
	OnChange = MoveTemp(InOnChange);
	OnValueChanged.AddUniqueDynamic(this, &UFNMenuSlider::HandleChanged);
}

void UFNMenuSlider::HandleChanged(float NewValue)
{
	if (OnChange)
	{
		OnChange(NewValue);
	}
}

// ---------------------------------------------------------------- base

TSharedRef<SWidget> UFNMenuBase::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		NotoFont = LoadObject<UObject>(nullptr, TEXT("/Game/UI/Foundation/Fonts/NotoSans.NotoSans"));
		OrbitronFont = LoadObject<UObject>(nullptr, TEXT("/Game/UI/Foundation/Fonts/Orbitron.Orbitron"));
		Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		BuildMenu();
	}
	return Super::RebuildWidget();
}

FSlateFontInfo UFNMenuBase::Font(int32 Size, bool bBold, bool bDisplay) const
{
	UObject* F = bDisplay && OrbitronFont ? OrbitronFont.Get() : NotoFont.Get();
	if (!F)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
	}
	return FSlateFontInfo(F, Size, bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
}

UTextBlock* UFNMenuBase::Text(const FString& Value, int32 Size, const FLinearColor& Color, bool bBold, bool bDisplay)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("T%d"), ++NameCounter));
	T->SetFont(Font(Size, bBold, bDisplay));
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetText(FText::FromString(Value));
	T->SetShadowOffset(FVector2D(1.f, 1.f));
	T->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, .6f));
	return T;
}

UBorder* UFNMenuBase::Panel(const FLinearColor& Color, const FMargin& InPadding)
{
	UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("P%d"), ++NameCounter));
	B->SetBrush(ColorBrush(FLinearColor::White, 3.f));
	B->SetBrushColor(Color);
	B->SetPadding(InPadding);
	return B;
}

UFNMenuButton* UFNMenuBase::Button(UPanelWidget* Parent, const FString& Label, TFunction<void()> OnPress, bool bLarge, float Width)
{
	UFNMenuButton* Btn = WidgetTree->ConstructWidget<UFNMenuButton>(UFNMenuButton::StaticClass(), *FString::Printf(TEXT("B%d"), ++NameCounter));
	FButtonStyle Style;
	Style.Normal = ColorBrush(FLinearColor(1.f, 1.f, 1.f, 0.07f));
	Style.Hovered = ColorBrush(Accent);
	Style.Pressed = ColorBrush(FLinearColor(Accent.R * .8f, Accent.G * .8f, Accent.B * .8f, 1.f));
	Style.Disabled = ColorBrush(FLinearColor(0.02f, 0.025f, 0.03f, 0.4f));
	Style.NormalPadding = FMargin(bLarge ? 22.f : 14.f, bLarge ? 12.f : 6.f);
	Style.PressedPadding = Style.NormalPadding;
	Btn->SetStyle(Style);
	UTextBlock* T = Text(Label, bLarge ? 19 : 13, Bone, true, bLarge);
	Btn->AddChild(T);
	if (UButtonSlot* BS = Cast<UButtonSlot>(T->Slot))
	{
		BS->SetHorizontalAlignment(bLarge ? HAlign_Left : HAlign_Center);
		BS->SetVerticalAlignment(VAlign_Center);
	}
	Btn->Label = T;
	Btn->Init(MoveTemp(OnPress));
	if (UVerticalBox* VB = Cast<UVerticalBox>(Parent))
	{
		UWidget* W = Width > 0.f ? static_cast<UWidget*>(Sized(Btn, Width, bLarge ? 54.f : 34.f)) : static_cast<UWidget*>(Btn);
		UVerticalBoxSlot* S = VB->AddChildToVerticalBox(W);
		S->SetPadding(FMargin(0, 0, 0, bLarge ? 8.f : 4.f));
		S->SetHorizontalAlignment(Width > 0.f ? HAlign_Left : HAlign_Fill);
	}
	else if (UHorizontalBox* HB = Cast<UHorizontalBox>(Parent))
	{
		UWidget* W = Width > 0.f ? static_cast<UWidget*>(Sized(Btn, Width, bLarge ? 54.f : 34.f)) : static_cast<UWidget*>(Btn);
		UHorizontalBoxSlot* S = HB->AddChildToHorizontalBox(W);
		S->SetPadding(FMargin(0, 0, 8.f, 0));
		S->SetVerticalAlignment(VAlign_Center);
	}
	return Btn;
}

USizeBox* UFNMenuBase::Sized(UWidget* W, float Wd, float Ht)
{
	USizeBox* S = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *FString::Printf(TEXT("S%d"), ++NameCounter));
	if (Wd > 0.f) S->SetWidthOverride(Wd);
	if (Ht > 0.f) S->SetHeightOverride(Ht);
	S->AddChild(W);
	return S;
}

void UFNMenuBase::Place(UWidget* W, const FVector2D& Anchor, const FVector2D& Alignment, const FVector2D& Pos)
{
	UCanvasPanelSlot* S = Root->AddChildToCanvas(W);
	S->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
	S->SetAlignment(Alignment);
	S->SetPosition(Pos);
	S->SetAutoSize(true);
}

void UFNMenuBase::PlaceFill(UWidget* W, const FAnchors& Anchors, const FMargin& Offsets)
{
	UCanvasPanelSlot* S = Root->AddChildToCanvas(W);
	S->SetAnchors(Anchors);
	S->SetOffsets(Offsets);
}

AFNBRPlayerController* UFNMenuBase::GetBRPC() const
{
	return Cast<AFNBRPlayerController>(GetOwningPlayer());
}

// ---------------------------------------------------------------- settings

void UFNSettingsWidget::BuildMenu()
{
	SetIsFocusable(true);
	UFNGameUserSettings* GUS = UFNGameUserSettings::Get();
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	if (Resolutions.Num() == 0)
	{
		Resolutions = { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3440, 1440), FIntPoint(3840, 2160) };
	}

	// Dim the background and show one centred card.
	UImage* Dim = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Dim"));
	Dim->SetColorAndOpacity(FLinearColor(0, 0, 0, .55f));
	PlaceFill(Dim, FAnchors(0, 0, 1, 1), FMargin(0));

	UBorder* Card = Panel(PanelStrong, FMargin(36, 28));
	UVerticalBox* Outer = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Outer"));
	Card->SetContent(Outer);
	Outer->AddChildToVerticalBox(Text(FNLoc(TEXT("SETTINGS"), TEXT("INNSTILLINGER")), 30, Bone, true, true))->SetPadding(FMargin(0, 0, 0, 4));
	UImage* Line = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Line"));
	Line->SetColorAndOpacity(Accent);
	Outer->AddChildToVerticalBox(Sized(Line, 120.f, 3.f))->SetPadding(FMargin(0, 0, 0, 14));

	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Scroll"));
	UVerticalBoxSlot* ScrollSlot = Outer->AddChildToVerticalBox(Scroll);
	ScrollSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UVerticalBox* List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("List"));
	Scroll->AddChild(List);

	auto Save = [this]() { if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) { S->ApplySettings(false); S->SaveSettings(); } RefreshValues(); };

	Section(List, FNLoc(TEXT("GRAPHICS"), TEXT("GRAFIKK")));
	CycleRow(List, FNLoc(TEXT("Quality preset"), TEXT("Kvalitet")), []()
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		static const TCHAR* Names[] = { TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC"), TEXT("CINEMATIC") };
		const int32 L = S ? S->GetOverallScalabilityLevel() : 2;
		return L >= 0 && L <= 4 ? FString(Names[L]) : FString(TEXT("CUSTOM"));
	}, [Save](int32 Dir)
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
		{
			int32 L = S->GetOverallScalabilityLevel();
			L = L < 0 ? 2 : FMath::Clamp(L + Dir, 0, 3);
			S->SetOverallScalabilityLevel(L);
			Save();
		}
	});
	CycleRow(List, FNLoc(TEXT("Window mode"), TEXT("Vindu")), []()
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		switch (S ? S->GetFullscreenMode() : EWindowMode::Windowed)
		{
		case EWindowMode::Fullscreen: return FNLoc(TEXT("FULLSCREEN"), TEXT("FULLSKJERM"));
		case EWindowMode::WindowedFullscreen: return FNLoc(TEXT("BORDERLESS"), TEXT("UTEN RAMME"));
		default: return FNLoc(TEXT("WINDOWED"), TEXT("VINDU"));
		}
	}, [Save](int32 Dir)
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
		{
			const int32 M = (static_cast<int32>(S->GetFullscreenMode()) + Dir + 3) % 3;
			S->SetFullscreenMode(static_cast<EWindowMode::Type>(M));
			Save();
		}
	});
	CycleRow(List, FNLoc(TEXT("Resolution"), TEXT("Oppløsning")), []()
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		const FIntPoint R = S ? S->GetScreenResolution() : FIntPoint(1920, 1080);
		return FString::Printf(TEXT("%d x %d"), R.X, R.Y);
	}, [this, Save](int32 Dir)
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
		{
			const FIntPoint Cur = S->GetScreenResolution();
			int32 Idx = Resolutions.IndexOfByKey(Cur);
			if (Idx == INDEX_NONE)
			{
				Idx = 0;
				for (int32 i = 0; i < Resolutions.Num(); ++i) { if (Resolutions[i].X * Resolutions[i].Y <= Cur.X * Cur.Y) Idx = i; }
			}
			Idx = FMath::Clamp(Idx + Dir, 0, Resolutions.Num() - 1);
			S->SetScreenResolution(Resolutions[Idx]);
			Save();
		}
	});
	CycleRow(List, FNLoc(TEXT("Frame rate limit"), TEXT("FPS-grense")), []()
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		const float L = S ? S->GetFrameRateLimit() : 0.f;
		return L <= 0.f ? FNLoc(TEXT("UNLIMITED"), TEXT("UBEGRENSET")) : FString::Printf(TEXT("%d FPS"), FMath::RoundToInt(L));
	}, [Save](int32 Dir)
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
		{
			static const float Steps[] = { 30.f, 60.f, 90.f, 120.f, 144.f, 165.f, 240.f, 0.f };
			int32 Idx = 7;
			for (int32 i = 0; i < 8; ++i) { if (FMath::IsNearlyEqual(Steps[i], S->GetFrameRateLimit(), 0.5f)) Idx = i; }
			S->SetFrameRateLimit(Steps[FMath::Clamp(Idx + Dir, 0, 7)]);
			Save();
		}
	});
	CycleRow(List, TEXT("VSync"), []()
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		return OnOff(S && S->IsVSyncEnabled());
	}, [Save](int32)
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) { S->SetVSyncEnabled(!S->IsVSyncEnabled()); Save(); }
	});

	Section(List, FNLoc(TEXT("CONTROLS"), TEXT("KONTROLL")));
	SliderRow(List, FNLoc(TEXT("Field of view"), TEXT("Synsfelt (FOV)")), 70.f, 110.f,
		[]() { const UFNGameUserSettings* S = UFNGameUserSettings::Get(); return S ? S->FieldOfView : 90.f; },
		[](float V) { if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) S->FieldOfView = FMath::RoundToFloat(V); },
		[](float V) { return FString::Printf(TEXT("%d"), FMath::RoundToInt(V)); });
	SliderRow(List, FNLoc(TEXT("Mouse sensitivity"), TEXT("Musfølsomhet")), 0.1f, 3.f,
		[]() { const UFNGameUserSettings* S = UFNGameUserSettings::Get(); return S ? S->MouseSensitivity : 1.f; },
		[](float V) { if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) S->MouseSensitivity = V; },
		[](float V) { return FString::Printf(TEXT("%.2f"), V); });
	SliderRow(List, FNLoc(TEXT("Aim (ADS) sensitivity"), TEXT("Sikte-følsomhet")), 0.1f, 2.f,
		[]() { const UFNGameUserSettings* S = UFNGameUserSettings::Get(); return S ? S->AimSensitivity : .7f; },
		[](float V) { if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) S->AimSensitivity = V; },
		[](float V) { return FString::Printf(TEXT("%.2f"), V); });
	CycleRow(List, FNLoc(TEXT("Invert mouse Y"), TEXT("Inverter mus Y")), []()
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		return OnOff(S && S->bInvertMouseY);
	}, [this](int32)
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) { S->bInvertMouseY = !S->bInvertMouseY; }
		RefreshValues();
	});

	Section(List, FNLoc(TEXT("AUDIO"), TEXT("LYD")));
	struct FVol { const TCHAR* En; const TCHAR* No; float UFNGameUserSettings::* Member; };
	const FVol Vols[] = {
		{ TEXT("Master volume"), TEXT("Hovedvolum"), &UFNGameUserSettings::MasterVolume },
		{ TEXT("Effects"), TEXT("Effekter"), &UFNGameUserSettings::EffectsVolume },
		{ TEXT("Music"), TEXT("Musikk"), &UFNGameUserSettings::MusicVolume },
		{ TEXT("Interface"), TEXT("Grensesnitt"), &UFNGameUserSettings::UIVolume } };
	for (const FVol& V : Vols)
	{
		float UFNGameUserSettings::* M = V.Member;
		SliderRow(List, FNLoc(V.En, V.No), 0.f, 1.f,
			[M]() { const UFNGameUserSettings* S = UFNGameUserSettings::Get(); return S ? S->*M : 1.f; },
			[M](float Val) { if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) S->*M = Val; },
			[](float Val) { return Pct(Val); });
	}

	Section(List, FNLoc(TEXT("GAME"), TEXT("SPILL")));
	CycleRow(List, FNLoc(TEXT("Language"), TEXT("Språk")), []()
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		return S && S->Language == 1 ? FString(TEXT("NORSK")) : FString(TEXT("ENGLISH"));
	}, [this](int32)
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) { S->Language = S->Language == 1 ? 0 : 1; S->ApplyGameSettings(); }
		RefreshValues();
	});

	CycleRow(List, FNLoc(TEXT("Controls overlay (H)"), TEXT("Kontrolloversikt (H)")), []()
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		return S && S->bShowControlsHint ? FNLoc(TEXT("SHOWN"), TEXT("VIST")) : FNLoc(TEXT("HIDDEN"), TEXT("SKJULT"));
	}, [this](int32)
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) { S->bShowControlsHint = !S->bShowControlsHint; }
		RefreshValues();
	});

	Section(List, FNLoc(TEXT("KEY BINDINGS"), TEXT("TASTER")));
	for (const UFNGameUserSettings::FAction& A : UFNGameUserSettings::Actions())
	{
		KeyRow(List, A.Id, FNLoc(A.LabelEn, A.LabelNo));
	}
	List->AddChildToVerticalBox(Text(FNLoc(TEXT("Click a key, then press the new key or mouse button (Esc cancels). WASD, Space and the mouse wheel are fixed."),
		TEXT("Klikk en tast og trykk den nye tasten eller museknappen (Esc avbryter). WASD, mellomrom og musehjulet er faste.")), 12, Muted, false))->SetPadding(FMargin(0, 4, 0, 4));
	if (false) List->AddChildToVerticalBox(Text(FNLoc(
		TEXT("WASD move   ·   Space jump   ·   Shift sprint   ·   C / Ctrl crouch\nLMB fire   ·   RMB aim   ·   R reload   ·   E pick up\n1 / 2 / wheel weapons   ·   3 medkit   ·   4 shield cell\nEsc menu   ·   F8 feedback   ·   F9 Discord"),
		TEXT("WASD gå   ·   Mellomrom hopp   ·   Shift spurt   ·   C / Ctrl huk\nVenstre klikk skyt   ·   Høyre klikk sikt   ·   R lad   ·   E plukk opp\n1 / 2 / hjul våpen   ·   3 medkit   ·   4 skjoldcelle\nEsc meny   ·   F8 tilbakemelding   ·   F9 Discord")), 13, Muted, false))->SetPadding(FMargin(0, 2, 0, 8));

	UHorizontalBox* Bottom = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Bottom"));
	Outer->AddChildToVerticalBox(Bottom)->SetPadding(FMargin(0, 16, 0, 0));
	Button(Bottom, FNLoc(TEXT("BACK"), TEXT("TILBAKE")), [this]() { Close(); }, false, 160.f);
	Button(Bottom, FNLoc(TEXT("RESET TO DEFAULTS"), TEXT("STANDARDVERDIER")), [this, Save]()
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) { S->SetToDefaults(); S->ApplyGameSettings(); }
		Save();
	}, false, 220.f);

	UCanvasPanelSlot* CS = Root->AddChildToCanvas(Card);
	CS->SetAnchors(FAnchors(0.5f, 0.5f));
	CS->SetAlignment(FVector2D(0.5f, 0.5f));
	CS->SetSize(FVector2D(820.f, 860.f));
	CS->SetAutoSize(false);
	RefreshValues();
}

void UFNSettingsWidget::Section(UVerticalBox* Parent, const FString& Title)
{
	Parent->AddChildToVerticalBox(Text(Title, 13, Accent, true, true))->SetPadding(FMargin(0, 14, 0, 6));
}

void UFNSettingsWidget::CycleRow(UVerticalBox* Parent, const FString& Label, TFunction<FString()> Get, TFunction<void(int32)> Step)
{
	UBorder* Row = Panel(FLinearColor(1, 1, 1, 0.035f), FMargin(14, 4));
	UHorizontalBox* HB = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("H%d"), ++NameCounter));
	Row->SetContent(HB);
	UHorizontalBoxSlot* LS = HB->AddChildToHorizontalBox(Text(Label, 15, Bone, false));
	LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LS->SetVerticalAlignment(VAlign_Center);
	Button(HB, TEXT("<"), [this, Step]() { Step(-1); RefreshValues(); }, false, 40.f);
	UTextBlock* Value = Text(TEXT(""), 15, Bone, true);
	Value->SetJustification(ETextJustify::Center);
	HB->AddChildToHorizontalBox(Sized(Value, 220.f, 0.f))->SetVerticalAlignment(VAlign_Center);
	Button(HB, TEXT(">"), [this, Step]() { Step(1); RefreshValues(); }, false, 40.f);
	Parent->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 4));
	Rows.Add({ Value, MoveTemp(Get), nullptr, nullptr });
}

void UFNSettingsWidget::SliderRow(UVerticalBox* Parent, const FString& Label, float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FString(float)> Format)
{
	UBorder* Row = Panel(FLinearColor(1, 1, 1, 0.035f), FMargin(14, 8));
	UHorizontalBox* HB = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("H%d"), ++NameCounter));
	Row->SetContent(HB);
	UHorizontalBoxSlot* LS = HB->AddChildToHorizontalBox(Text(Label, 15, Bone, false));
	LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LS->SetVerticalAlignment(VAlign_Center);
	UFNMenuSlider* Slider = WidgetTree->ConstructWidget<UFNMenuSlider>(UFNMenuSlider::StaticClass(), *FString::Printf(TEXT("Sl%d"), ++NameCounter));
	Slider->SetMinValue(Min);
	Slider->SetMaxValue(Max);
	Slider->SetStepSize((Max - Min) / 100.f);
	Slider->SetSliderBarColor(FLinearColor(1, 1, 1, .25f));
	Slider->SetSliderHandleColor(Accent);
	Slider->SetValue(Get());
	UTextBlock* Value = Text(Format(Get()), 15, Bone, true);
	Value->SetJustification(ETextJustify::Right);
	TWeakObjectPtr<UTextBlock> WeakValue = Value;
	Slider->Init([Set, Format, WeakValue](float V)
	{
		Set(V);
		if (WeakValue.IsValid()) { WeakValue->SetText(FText::FromString(Format(V))); }
	});
	HB->AddChildToHorizontalBox(Sized(Slider, 260.f, 28.f))->SetVerticalAlignment(VAlign_Center);
	HB->AddChildToHorizontalBox(Sized(Value, 70.f, 0.f))->SetVerticalAlignment(VAlign_Center);
	Parent->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 4));
	Rows.Add({ Value, [Format, Get]() { return Format(Get()); }, Slider, Get });
}

void UFNSettingsWidget::RefreshValues()
{
	if (const UFNGameUserSettings* GS = UFNGameUserSettings::Get())
	{
		for (TPair<FName, TWeakObjectPtr<UTextBlock>>& K : KeyLabels)
		{
			if (K.Value.IsValid())
			{
				K.Value->SetText(FText::FromString(K.Key == CapturingAction ? FNLoc(TEXT("PRESS A KEY..."), TEXT("TRYKK EN TAST..."))
					: UFNGameUserSettings::KeyName(GS->GetKey(K.Key))));
			}
		}
	}
	for (FValueRow& R : Rows)
	{
		if (R.Value.IsValid() && R.Get) { R.Value->SetText(FText::FromString(R.Get())); }
		if (R.Slider.IsValid() && R.GetSlider) { R.Slider->SetValue(R.GetSlider()); }
	}
}

void UFNSettingsWidget::Close()
{
	if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
	{
		S->ApplyGameSettings();
		S->SaveSettings();
	}
	RemoveFromParent();
	if (OnBack)
	{
		TFunction<void()> Fn = OnBack;
		Fn();
	}
}

FReply UFNSettingsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (!CapturingAction.IsNone())
	{
		FinishCapture(InKeyEvent.GetKey() == EKeys::Escape ? EKeys::Invalid : InKeyEvent.GetKey());
		return FReply::Handled();
	}
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		Close();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

// ---------------------------------------------------------------- main menu

void UFNMainMenuWidget::BuildMenu()
{
	// Left shade so the text reads over the flyover.
	UImage* Shade = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Shade"));
	Shade->SetColorAndOpacity(FLinearColor(0.005f, 0.008f, 0.01f, 0.62f));
	PlaceFill(Shade, FAnchors(0, 0, 0, 1), FMargin(0, 0, 640, 0));
	UImage* Edge = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Edge"));
	Edge->SetColorAndOpacity(FLinearColor(Accent.R, Accent.G, Accent.B, 0.8f));
	PlaceFill(Edge, FAnchors(0, 0, 0, 1), FMargin(640, 0, 2, 0));

	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Col"));
	LeftColumn = Col;
	Col->AddChildToVerticalBox(Text(TEXT("FALLNIGHT"), 54, Bone, true, true));
	Col->AddChildToVerticalBox(Text(FNLoc(TEXT("COMMUNITY PLAYTEST  ·  SILDHOLMEN"), TEXT("COMMUNITY PLAYTEST  ·  SILDHOLMEN")), 15, Accent, true, true))->SetPadding(FMargin(2, 0, 0, 44));

	// Main page.
	UVerticalBox* Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainPage"));
	MainPage = Main;
	// PLAY = quick play: join an open match if there is one, otherwise host one. No choices needed.
	Button(Main, FNLoc(TEXT("PLAY"), TEXT("SPILL")), [this]()
	{
		SetStatus(FNLoc(TEXT("Looking for a match..."), TEXT("Ser etter en kamp...")));
		if (UFNPlaytestSessionSubsystem* S = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>()) { S->QuickPlay(); }
	}, true, 400.f);
	Button(Main, FNLoc(TEXT("MORE PLAY OPTIONS"), TEXT("FLERE SPILLEVALG")), [this]() { ShowPage(1); }, false, 400.f);
	Button(Main, FNLoc(TEXT("SETTINGS"), TEXT("INNSTILLINGER")), [this]() { OpenSettings(); }, true, 400.f);
	Button(Main, FNLoc(TEXT("FEEDBACK & DISCORD"), TEXT("TILBAKEMELDING & DISCORD")), [this]() { ShowPage(2); }, true, 400.f);
	Button(Main, FNLoc(TEXT("QUIT"), TEXT("AVSLUTT")), [this]()
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	}, true, 400.f);
	Col->AddChildToVerticalBox(Main);

	// Play page.
	UVerticalBox* Play = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PlayPage"));
	PlayPage = Play;
	Play->AddChildToVerticalBox(Text(FNLoc(TEXT("STEAM"), TEXT("STEAM")), 13, Muted, true, true))->SetPadding(FMargin(2, 0, 0, 6));
	Button(Play, FNLoc(TEXT("HOST STEAM MATCH"), TEXT("START STEAM-KAMP")), [this]()
	{
		if (UFNPlaytestSessionSubsystem* S = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>()) { S->HostPlaytestSession(); }
	}, true, 400.f);
	Button(Play, FNLoc(TEXT("FIND STEAM MATCH"), TEXT("FINN STEAM-KAMP")), [this]()
	{
		if (UFNPlaytestSessionSubsystem* S = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>()) { S->FindAndJoinPlaytestSession(); }
	}, true, 400.f);
	Play->AddChildToVerticalBox(Text(FNLoc(TEXT("DIRECT IP  (UDP 7777)"), TEXT("DIREKTE IP  (UDP 7777)")), 13, Muted, true, true))->SetPadding(FMargin(2, 14, 0, 6));
	Button(Play, FNLoc(TEXT("HOST BY IP"), TEXT("VERT MED IP")), [this]()
	{
		if (AFNBRPlayerController* PC = GetBRPC()) { SetStatus(FNLoc(TEXT("Starting match..."), TEXT("Starter kamp..."))); PC->HostDirectMatch(); }
	}, true, 400.f);
	UHorizontalBox* JoinRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("JoinRow"));
	AddressField = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("Address"));
	AddressField->SetHintText(FText::FromString(TEXT("123.45.67.89")));
	{
		FEditableTextBoxStyle St = AddressField->WidgetStyle;
		St.SetBackgroundImageNormal(ColorBrush(FLinearColor(0.02f, 0.025f, 0.03f, 0.85f)));
		St.SetBackgroundImageHovered(ColorBrush(FLinearColor(0.04f, 0.045f, 0.05f, 0.9f)));
		St.SetBackgroundImageFocused(ColorBrush(FLinearColor(0.05f, 0.055f, 0.06f, 0.95f)));
		St.SetForegroundColor(FSlateColor(Bone));
		St.SetPadding(FMargin(14, 12));
		St.SetTextStyle(FTextBlockStyle().SetFont(Font(17, true)).SetColorAndOpacity(FSlateColor(Bone)));
		AddressField->WidgetStyle = St;
	}
	JoinRow->AddChildToHorizontalBox(Sized(AddressField, 244.f, 54.f))->SetPadding(FMargin(0, 0, 8, 0));
	Button(JoinRow, FNLoc(TEXT("JOIN"), TEXT("BLI MED")), [this]()
	{
		const FString Address = AddressField ? AddressField->GetText().ToString().TrimStartAndEnd() : FString();
		if (Address.IsEmpty()) { SetStatus(FNLoc(TEXT("Type the host's IP address first."), TEXT("Skriv inn IP-adressen til verten først."))); return; }
		if (UFNPlaytestSessionSubsystem* S = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>()) { S->JoinServerByAddress(Address); }
	}, true, 148.f);
	Play->AddChildToVerticalBox(JoinRow)->SetPadding(FMargin(0, 0, 0, 22));
	Button(Play, FNLoc(TEXT("BACK"), TEXT("TILBAKE")), [this]() { ShowPage(0); }, false, 160.f);
	Col->AddChildToVerticalBox(Play);

	// Feedback page.
	UVerticalBox* About = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AboutPage"));
	AboutPage = About;
	UTextBlock* Info = Text(FNLoc(
		TEXT("Thanks for testing FallNight!\n\nIn a match, press F8 to send a short report straight to us\n(bugs, lag, balance, ideas). It includes your position and FPS.\n\nJoin the Discord to find matches and talk to the team."),
		TEXT("Takk for at du tester FallNight!\n\nTrykk F8 i en kamp for å sende en kort rapport rett til oss\n(feil, lagg, balanse, ideer). Den tar med posisjon og FPS.\n\nBli med på Discord for å finne kamper og snakke med oss.")), 15, Bone, false);
	Info->SetAutoWrapText(true);
	About->AddChildToVerticalBox(Sized(Info, 440.f, 0.f))->SetPadding(FMargin(0, 0, 0, 20));
	Button(About, FNLoc(TEXT("OPEN DISCORD"), TEXT("ÅPNE DISCORD")), []()
	{
		FPlatformProcess::LaunchURL(AFNBRPlayerController::DiscordUrl, nullptr, nullptr);
	}, true, 400.f);
	Button(About, FNLoc(TEXT("OPEN LOG FOLDER"), TEXT("ÅPNE LOGGMAPPEN")), []()
	{
		FPlatformProcess::ExploreFolder(*FPaths::ConvertRelativePathToFull(FPaths::ProjectLogDir()));
	}, true, 400.f);
	Button(About, FNLoc(TEXT("BACK"), TEXT("TILBAKE")), [this]() { ShowPage(0); }, false, 160.f);
	Col->AddChildToVerticalBox(About);

	StatusText = Text(TEXT(""), 14, Accent, true);
	StatusText->SetAutoWrapText(true);
	Col->AddChildToVerticalBox(Sized(StatusText, 420.f, 0.f))->SetPadding(FMargin(2, 18, 0, 0));

	UCanvasPanelSlot* CS = Root->AddChildToCanvas(Col);
	CS->SetAnchors(FAnchors(0.f, 0.5f));
	CS->SetAlignment(FVector2D(0.f, 0.5f));
	CS->SetPosition(FVector2D(72.f, 0.f));
	CS->SetAutoSize(true);

	Place(Text(FString::Printf(TEXT("%s  ·  %s"), FN_PLAYTEST_VERSION, *FNLoc(TEXT("Esc closes menus"), TEXT("Esc lukker menyer"))), 12, Muted, false),
		FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(72.f, -28.f));

	ShowPage(0);
	if (UFNPlaytestSessionSubsystem* S = GetGameInstance() ? GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>() : nullptr)
	{
		S->OnStatusChanged.AddUniqueDynamic(this, &UFNMainMenuWidget::OnSessionStatus);
		// Lost connection / last run crashed: show it where the player looks first.
		const FString Msg = S->ConsumeMenuMessage();
		if (!Msg.IsEmpty())
		{
			UBorder* Box = Panel(FLinearColor(0.35f, 0.08f, 0.05f, 0.9f), FMargin(20, 14));
			UTextBlock* T = Text(Msg, 15, Bone, true);
			T->SetAutoWrapText(true);
			Box->SetContent(Sized(T, 520.f, 0.f));
			UVerticalBox* MsgCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MsgCol"));
			MsgCol->AddChildToVerticalBox(Box);
			if (S->LastRunCrashed())
			{
				UFNMenuButton* SendBtn = Button(MsgCol, FNLoc(TEXT("SEND CRASH REPORT"), TEXT("SEND KRASJRAPPORT")), nullptr, false, 260.f);
				TWeakObjectPtr<UFNMenuButton> WeakSend = SendBtn;
				TWeakObjectPtr<UFNMainMenuWidget> WeakMenu = this;
				SendBtn->OnPress = [WeakSend, WeakMenu, S]()
				{
					S->ClearCrashFlag();
					if (WeakSend.IsValid()) { WeakSend->SetIsEnabled(false); }
					FNFeedback::SendCrashReport([WeakMenu](bool bOk)
					{
						if (WeakMenu.IsValid())
						{
							WeakMenu->SetStatus(bOk ? FNLoc(TEXT("Crash report sent. Thank you!"), TEXT("Krasjrapport sendt. Takk!"))
								: FNLoc(TEXT("Could not send the report. You can send the log from OPEN LOG FOLDER on Discord."), TEXT("Kunne ikke sende. Send loggen fra ÅPNE LOGGMAPPEN på Discord.")));
						}
					});
				};
				if (UVerticalBoxSlot* VS = Cast<UVerticalBoxSlot>(MsgCol->GetSlots().Last())) { VS->SetPadding(FMargin(0, 8, 0, 0)); }
			}
			Place(MsgCol, FVector2D(0.5f, 0.f), FVector2D(0.f, 0.f), FVector2D(70.f, 60.f));
			SetStatus(Msg);
		}
	}
}

void UFNMainMenuWidget::NativeDestruct()
{
	if (UFNPlaytestSessionSubsystem* S = GetGameInstance() ? GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>() : nullptr)
	{
		S->OnStatusChanged.RemoveDynamic(this, &UFNMainMenuWidget::OnSessionStatus);
	}
	Super::NativeDestruct();
}

void UFNMainMenuWidget::ShowPage(int32 Page)
{
	MainPage->SetVisibility(Page == 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	PlayPage->SetVisibility(Page == 1 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	AboutPage->SetVisibility(Page == 2 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UFNMainMenuWidget::OpenSettings()
{
	Settings = CreateWidget<UFNSettingsWidget>(GetOwningPlayer(), UFNSettingsWidget::StaticClass());
	if (!Settings)
	{
		return;
	}
	LeftColumn->SetVisibility(ESlateVisibility::Collapsed);
	TWeakObjectPtr<UFNMainMenuWidget> WeakThis = this;
	Settings->OnBack = [WeakThis]()
	{
		if (WeakThis.IsValid())
		{
			WeakThis->LeftColumn->SetVisibility(ESlateVisibility::Visible);
			WeakThis->Settings = nullptr;
			WeakThis->SetKeyboardFocus();
		}
	};
	Settings->AddToViewport(60);
	Settings->SetKeyboardFocus();
}

void UFNMainMenuWidget::OpenDebugPage(int32 Page)
{
	TakeWidget();   // make sure the tree exists
	if (Page == 1 || Page == 2) { ShowPage(Page); }
	if (Page == 3) { OpenSettings(); }
}

void UFNMainMenuWidget::SetStatus(const FString& Message)
{
	if (StatusText)
	{
		StatusText->SetText(FText::FromString(Message));
	}
}

void UFNMainMenuWidget::OnSessionStatus(const FString& Message)
{
	SetStatus(Message);
}

// ---------------------------------------------------------------- pause menu

void UFNPauseMenuWidget::BuildMenu()
{
	SetIsFocusable(true);
	UImage* Dim = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Dim"));
	Dim->SetColorAndOpacity(FLinearColor(0, 0, 0, .5f));
	PlaceFill(Dim, FAnchors(0, 0, 1, 1), FMargin(0));

	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Col"));
	Column = Col;
	Col->AddChildToVerticalBox(Text(FNLoc(TEXT("PAUSED"), TEXT("PAUSE")), 40, Bone, true, true));
	Col->AddChildToVerticalBox(Text(FNLoc(TEXT("The match keeps running"), TEXT("Kampen fortsetter i bakgrunnen")), 14, Accent, true))->SetPadding(FMargin(2, 0, 0, 30));
	Button(Col, FNLoc(TEXT("RESUME"), TEXT("FORTSETT")), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->SetPauseMenuOpen(false); }, true, 380.f);
	Button(Col, FNLoc(TEXT("SETTINGS"), TEXT("INNSTILLINGER")), [this]() { OpenSettings(); }, true, 380.f);
	Button(Col, FNLoc(TEXT("SEND FEEDBACK (F8)"), TEXT("SEND TILBAKEMELDING (F8)")), [this]()
	{
		if (AFNBRPlayerController* PC = GetBRPC()) { PC->SetPauseMenuOpen(false); PC->TogglePlaytestPanel(); }
	}, true, 380.f);
	const AFNGameState* GS = GetWorld() ? GetWorld()->GetGameState<AFNGameState>() : nullptr;
	if (GetOwningPlayer() && GetOwningPlayer()->HasAuthority() && GetWorld()->GetNetMode() != NM_Standalone && GS && GS->Phase == EFNMatchPhase::WaitingForPlayers)
	{
		Button(Col, FNLoc(TEXT("HOST: START MATCH NOW"), TEXT("VERT: START KAMPEN NÅ")), [this]()
		{
			if (AFNBRPlayerController* PC = GetBRPC()) { PC->SetPauseMenuOpen(false); PC->FNStart(); }
		}, true, 380.f);
	}
	if (GS && (GS->Phase == EFNMatchPhase::WaitingForPlayers || GS->Phase == EFNMatchPhase::Countdown) && GetBRPC() && !GetBRPC()->IsLobbyOpen())
	{
		Button(Col, FNLoc(TEXT("BACK TO LOBBY SCREEN"), TEXT("TILBAKE TIL LOBBYEN")), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->OpenLobbyScreen(); }, true, 380.f);
	}
	Button(Col, FNLoc(TEXT("LEAVE MATCH"), TEXT("FORLAT KAMPEN")), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->LeaveMatch(); }, true, 380.f);
	Button(Col, FNLoc(TEXT("QUIT GAME"), TEXT("AVSLUTT SPILLET")), [this]()
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	}, true, 380.f);
	Button(Col, FNLoc(TEXT("OPEN LOG FOLDER"), TEXT("ÅPNE LOGGMAPPEN")), []()
	{
		FPlatformProcess::ExploreFolder(*FPaths::ConvertRelativePathToFull(FPaths::ProjectLogDir()));
	}, false, 200.f);
	Col->AddChildToVerticalBox(Text(FN_PLAYTEST_VERSION, 12, Muted, false))->SetPadding(FMargin(2, 10, 0, 0));

	UCanvasPanelSlot* CS = Root->AddChildToCanvas(Col);
	CS->SetAnchors(FAnchors(0.5f, 0.5f));
	CS->SetAlignment(FVector2D(0.5f, 0.5f));
	CS->SetAutoSize(true);
}

void UFNPauseMenuWidget::OpenSettings()
{
	Settings = CreateWidget<UFNSettingsWidget>(GetOwningPlayer(), UFNSettingsWidget::StaticClass());
	if (!Settings)
	{
		return;
	}
	Column->SetVisibility(ESlateVisibility::Collapsed);
	TWeakObjectPtr<UFNPauseMenuWidget> WeakThis = this;
	Settings->OnBack = [WeakThis]()
	{
		if (WeakThis.IsValid())
		{
			WeakThis->Column->SetVisibility(ESlateVisibility::Visible);
			WeakThis->Settings = nullptr;
			WeakThis->SetKeyboardFocus();
		}
	};
	Settings->AddToViewport(60);
	Settings->SetKeyboardFocus();
}

bool UFNPauseMenuWidget::HandleBack()
{
	if (Settings)
	{
		Settings->RemoveFromParent();
		Settings = nullptr;
		Column->SetVisibility(ESlateVisibility::Visible);
		// The settings widget had the keyboard focus; take it back or Esc stops working.
		SetKeyboardFocus();
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get()) { S->SaveSettings(); }
		return false;
	}
	return true;
}

FReply UFNPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		if (HandleBack())
		{
			if (AFNBRPlayerController* PC = GetBRPC()) { PC->SetPauseMenuOpen(false); }
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UFNSettingsWidget::KeyRow(UVerticalBox* Parent, FName Action, const FString& Label)
{
	UBorder* Row = Panel(FLinearColor(1, 1, 1, 0.035f), FMargin(14, 4));
	UHorizontalBox* HB = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("H%d"), ++NameCounter));
	Row->SetContent(HB);
	UHorizontalBoxSlot* LS = HB->AddChildToHorizontalBox(Text(Label, 15, Bone, false));
	LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LS->SetVerticalAlignment(VAlign_Center);
	UFNMenuButton* B = Button(HB, TEXT("-"), nullptr, false, 220.f);
	KeyLabels.Add(Action, B->Label.Get());
	B->OnPress = [this, Action]()
	{
		CapturingAction = Action;
		RefreshValues();
		SetKeyboardFocus();
	};
	Parent->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 4));
}

void UFNSettingsWidget::FinishCapture(const FKey& Key)
{
	const FName Action = CapturingAction;
	CapturingAction = NAME_None;
	// Keys the game uses for other things stay reserved.
	static const TArray<FKey> Reserved = { EKeys::Escape, EKeys::F8, EKeys::F9, EKeys::H, EKeys::M, EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::SpaceBar, EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::Tilde };
	if (Key.IsValid() && !Reserved.Contains(Key) && !Key.IsAxis1D() && !Key.IsAxis2D())
	{
		if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
		{
			S->SetKey(Action, Key);
			S->SaveSettings();
		}
		if (AFNCharacter* C = GetOwningPlayer() ? Cast<AFNCharacter>(GetOwningPlayer()->GetPawn()) : nullptr)
		{
			C->RebindGameplayKeys();
		}
	}
	RefreshValues();
}

FReply UFNSettingsWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!CapturingAction.IsNone())
	{
		FinishCapture(InMouseEvent.GetEffectingButton());
		return FReply::Handled();
	}
	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

// ---------------------------------------------------------------- lobby screen

namespace
{
	const FLinearColor PlayIdle(0.86f, 0.42f, 0.06f, 1.f);
	const FLinearColor ReadyCol(0.14f, 0.52f, 0.24f, 1.f);
	const FLinearColor ReadyText(0.45f, 0.95f, 0.55f, 1.f);

	void StyleBig(UFNMenuButton* Btn, const FLinearColor& Normal)
	{
		FButtonStyle Style = Btn->GetStyle();
		Style.Normal = ColorBrush(Normal);
		Style.Hovered = ColorBrush(FLinearColor(FMath::Min(Normal.R * 1.15f + .08f, 1.f), FMath::Min(Normal.G * 1.15f + .08f, 1.f), FMath::Min(Normal.B * 1.15f + .08f, 1.f), 1.f));
		Style.NormalPadding = FMargin(10.f, 6.f);
		Style.PressedPadding = Style.NormalPadding;
		Btn->SetStyle(Style);
	}
}

void UFNLobbyWidget::BuildMenu()
{
	SetIsFocusable(true);

	// Darker left side so the text reads over the island; the character stands on the right.
	UImage* Shade = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Shade"));
	Shade->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, .42f));
	PlaceFill(Shade, FAnchors(0.f, 0.f, .36f, 1.f), FMargin(0));
	UImage* Bottom = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("BottomShade"));
	Bottom->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, .35f));
	PlaceFill(Bottom, FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(0, -70.f, 0, 0));

	// Title.
	UVerticalBox* TitleBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TitleBox"));
	TitleBox->AddChildToVerticalBox(Text(TEXT("FALLNIGHT"), 54, Bone, true, true));
	TitleBox->AddChildToVerticalBox(Text(FString::Printf(TEXT("%s  \u00B7  %s"), *FNLoc(TEXT("PLAYTEST LOBBY"), TEXT("PLAYTEST-LOBBY")), FN_PLAYTEST_VERSION), 14, Accent, true));
	Place(TitleBox, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(60.f, 44.f));

	// Party.
	UBorder* PartyPanel = Panel(PanelCol, FMargin(20.f, 16.f, 20.f, 18.f));
	UVerticalBox* PV = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PartyV"));
	PartyPanel->SetContent(Sized(PV, 360.f, 0.f));
	PartyTitle = Text(TEXT("PARTY"), 18, Bone, true, true);
	PV->AddChildToVerticalBox(PartyTitle)->SetPadding(FMargin(0, 0, 0, 10));
	PartyList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PartyList"));
	PV->AddChildToVerticalBox(PartyList)->SetPadding(FMargin(0, 0, 0, 14));
	Button(PV, FNLoc(TEXT("INVITE FRIENDS"), TEXT("INVITER VENNER")), [this]()
	{
		FString Reason;
		if (AFNBRPlayerController* PC = GetBRPC(); PC && !PC->LobbyInviteFriends(Reason))
		{
			InfoText->SetText(FText::FromString(Reason));
			InfoUntil = GetWorld()->GetRealTimeSeconds() + 7.f;
		}
	}, false, 360.f);
	Button(PV, FNLoc(TEXT("WARM UP (TRY THE GUNS)"), TEXT("VARM OPP (PRØV VÅPNENE)")), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->LobbyWarmUp(); }, false, 360.f);
	Button(PV, FNLoc(TEXT("MENU & SETTINGS (ESC)"), TEXT("MENY OG INNSTILLINGER (ESC)")), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->SetPauseMenuOpen(true); }, false, 360.f);
	Button(PV, FNLoc(TEXT("LEAVE"), TEXT("FORLAT")), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->LeaveMatch(); }, false, 360.f);
	Place(PartyPanel, FVector2D(0.f, .5f), FVector2D(0.f, .5f), FVector2D(60.f, 40.f));

	InfoText = Text(FString(), 13, Accent, true);
	InfoText->SetAutoWrapText(true);
	Place(Sized(InfoText, 400.f, 0.f), FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(60.f, -96.f));

	// Countdown.
	CountdownText = Text(FString(), 40, Accent, true, true);
	CountdownText->SetJustification(ETextJustify::Center);
	CountdownText->SetVisibility(ESlateVisibility::Collapsed);
	Place(CountdownText, FVector2D(.5f, 0.f), FVector2D(.5f, 0.f), FVector2D(0.f, 56.f));

	// Skin picker + PLAY, bottom right.
	UVerticalBox* PlayBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PlayBox"));
	UHorizontalBox* SkinRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SkinRow"));
	Button(SkinRow, TEXT("<"), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->LobbyCycleSkin(-1); }, false, 44.f);
	SkinText = Text(TEXT("SOLDIER"), 18, Bone, true, true);
	SkinText->SetJustification(ETextJustify::Center);
	UHorizontalBoxSlot* SkinSlot = SkinRow->AddChildToHorizontalBox(Sized(SkinText, 268.f, 0.f));
	SkinSlot->SetVerticalAlignment(VAlign_Center);
	SkinSlot->SetPadding(FMargin(0, 0, 8.f, 0));
	Button(SkinRow, TEXT(">"), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->LobbyCycleSkin(1); }, false, 44.f);
	PlayBox->AddChildToVerticalBox(Text(FNLoc(TEXT("OUTFIT"), TEXT("ANTREKK")), 12, Muted, true))->SetHorizontalAlignment(HAlign_Center);
	PlayBox->AddChildToVerticalBox(SkinRow)->SetPadding(FMargin(0, 4, 0, 14));

	PlayButton = Button(nullptr, TEXT("PLAY"), [this]()
	{
		const AFNPlayerState* PS = GetOwningPlayerState<AFNPlayerState>();
		const bool bNow = bReadyPending ? bShownReady : (PS && PS->bReady);
		bShownReady = !bNow;
		bReadyPending = true;
		ReadyPendingUntil = GetWorld()->GetRealTimeSeconds() + 1.5f;
		if (AFNBRPlayerController* PC = GetBRPC()) { PC->ServerSetReady(!bNow); }
		Refresh();
	}, true);
	PlayButton->Label->SetFont(Font(38, true, true));
	PlayButton->Label->SetJustification(ETextJustify::Center);
	if (UButtonSlot* BS = Cast<UButtonSlot>(PlayButton->Label->Slot)) { BS->SetHorizontalAlignment(HAlign_Center); }
	StyleBig(PlayButton, PlayIdle);
	PlayBox->AddChildToVerticalBox(Sized(PlayButton, 380.f, 92.f));
	PlaySub = Text(FString(), 13, Muted, true);
	PlaySub->SetJustification(ETextJustify::Center);
	PlayBox->AddChildToVerticalBox(PlaySub)->SetPadding(FMargin(0, 8, 0, 0));
	StartNowButton = Button(PlayBox, FNLoc(TEXT("HOST: START NOW"), TEXT("VERT: START NÅ")), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->FNStart(); }, false, 380.f);
	if (UVerticalBoxSlot* SS = Cast<UVerticalBoxSlot>(StartNowButton->GetParent() ? StartNowButton->GetParent()->Slot : StartNowButton->Slot)) { SS->SetPadding(FMargin(0, 10, 0, 0)); }
	Place(PlayBox, FVector2D(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-60.f, -92.f));

	// Status line + hint.
	StatusText = Text(FString(), 16, Bone, true);
	StatusText->SetJustification(ETextJustify::Center);
	// Status above the hint, both centred, so neither runs into the other or the F8 badge in the bottom-left corner.
	Place(StatusText, FVector2D(.5f, 1.f), FVector2D(.5f, 1.f), FVector2D(0.f, -50.f));
	UTextBlock* Hint = Text(FNLoc(TEXT("Everyone presses PLAY to start. You drop in from the sky - steer with WASD and land where you want."),
		TEXT("Alle trykker PLAY for å starte. Du hopper ut fra himmelen - styr med WASD og land der du vil.")), 12, Muted, false);
	Hint->SetJustification(ETextJustify::Center);
	Place(Hint, FVector2D(.5f, 1.f), FVector2D(.5f, 1.f), FVector2D(0.f, -22.f));

	Refresh();
}

FReply UFNLobbyWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		if (AFNBRPlayerController* PC = GetBRPC()) { PC->SetPauseMenuOpen(true); }
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UFNLobbyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (GetWorld() && GetWorld()->GetRealTimeSeconds() >= NextRefresh)
	{
		NextRefresh = GetWorld()->GetRealTimeSeconds() + .2f;
		Refresh();
	}
}

void UFNLobbyWidget::Refresh()
{
	const UWorld* W = GetWorld();
	const AFNGameState* GS = W ? W->GetGameState<AFNGameState>() : nullptr;
	const AFNPlayerState* PS = GetOwningPlayerState<AFNPlayerState>();
	const AFNBRPlayerController* PC = GetBRPC();
	if (!GS || !PartyList)
	{
		return;
	}
	const float Now = W->GetRealTimeSeconds();

	// Party list (rebuilt only when names or ready states change).
	struct FRow { FString Name; bool bReady; bool bMe; };
	TArray<FRow> Rows;
	int32 ReadyCount = 0;
	for (const APlayerState* P : GS->PlayerArray)
	{
		const AFNPlayerState* FP = Cast<AFNPlayerState>(P);
		if (!FP)
		{
			continue;
		}
		Rows.Add({ FP->GetPlayerName(), FP->bReady, FP == PS });
		ReadyCount += FP->bReady ? 1 : 0;
	}
	Rows.Sort([](const FRow& A, const FRow& B) { return A.bMe != B.bMe ? A.bMe : A.Name < B.Name; });
	FString Sig;
	for (const FRow& R : Rows) { Sig += R.Name + (R.bReady ? TEXT("|1;") : TEXT("|0;")); }
	if (Sig != PartySignature)
	{
		PartySignature = Sig;
		PartyList->ClearChildren();
		const int32 Shown = FMath::Min(Rows.Num(), 10);
		for (int32 i = 0; i < Shown; ++i)
		{
			UHorizontalBox* HB = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("Row%d"), ++NameCounter));
			UTextBlock* N = Text(Rows[i].Name.Left(22).ToUpper(), 15, Rows[i].bMe ? Accent : Bone, true);
			HB->AddChildToHorizontalBox(N)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UTextBlock* St = Text(Rows[i].bReady ? FNLoc(TEXT("READY"), TEXT("KLAR")) : FNLoc(TEXT("NOT READY"), TEXT("IKKE KLAR")), 12, Rows[i].bReady ? ReadyText : Muted, true);
			HB->AddChildToHorizontalBox(St)->SetVerticalAlignment(VAlign_Center);
			PartyList->AddChildToVerticalBox(HB)->SetPadding(FMargin(0, 0, 0, 6));
		}
		if (Rows.Num() > Shown)
		{
			PartyList->AddChildToVerticalBox(Text(FString::Printf(TEXT("+ %d"), Rows.Num() - Shown), 13, Muted, true));
		}
	}
	const int32 MaxPlayers = GS->MaxPlayers > 0 ? GS->MaxPlayers : FMath::Max(Rows.Num(), GS->MinPlayersToStart);
	PartyTitle->SetText(FText::FromString(FString::Printf(TEXT("%s  %d / %d"), *FNLoc(TEXT("PARTY"), TEXT("GRUPPE")), Rows.Num(), MaxPlayers)));

	// PLAY / READY.
	if (bReadyPending && (Now > ReadyPendingUntil || (PS && PS->bReady == bShownReady)))
	{
		bReadyPending = false;
	}
	const bool bReady = bReadyPending ? bShownReady : (PS && PS->bReady);
	PlayButton->Label->SetText(FText::FromString(bReady ? FNLoc(TEXT("READY"), TEXT("KLAR")) : FNLoc(TEXT("PLAY"), TEXT("SPILL"))));
	StyleBig(PlayButton, bReady ? ReadyCol : PlayIdle);
	PlaySub->SetText(FText::FromString(bReady ? FNLoc(TEXT("Waiting for the others  \u00B7  click to cancel"), TEXT("Venter på de andre  \u00B7  klikk for å angre"))
		: FNLoc(TEXT("Press when you are ready"), TEXT("Trykk når du er klar"))));

	const bool bHost = PC && PC->IsMatchHost();
	UWidget* StartNowBox = StartNowButton->GetParent() ? static_cast<UWidget*>(StartNowButton->GetParent()) : static_cast<UWidget*>(StartNowButton);
	StartNowBox->SetVisibility(bHost && GS->Phase == EFNMatchPhase::WaitingForPlayers ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	const AFNCharacter* Char = Cast<AFNCharacter>(GetOwningPlayerPawn());
	const int32 Skin = PS && PS->PreferredSkin >= 0 ? PS->PreferredSkin : (Char ? Char->SkinIndex : 0);
	SkinText->SetText(FText::FromString(AFNCharacter::SkinDisplayName(Skin)));

	// Status.
	FString Status;
	if (GS->Phase == EFNMatchPhase::Countdown)
	{
		CountdownText->SetVisibility(ESlateVisibility::HitTestInvisible);
		CountdownText->SetText(FText::FromString(FString::Printf(TEXT("%s %d"), *FNLoc(TEXT("MATCH STARTS IN"), TEXT("KAMPEN STARTER OM")), FMath::CeilToInt(GS->GetPhaseSecondsLeft()))));
		Status = FNLoc(TEXT("Get ready - everyone drops in empty-handed. Loot fast!"), TEXT("Gjør deg klar - alle hopper ut tomhendte. Loot raskt!"));
	}
	else
	{
		CountdownText->SetVisibility(ESlateVisibility::Collapsed);
		if (Rows.Num() < GS->MinPlayersToStart)
		{
			Status = FString::Printf(TEXT("%s (%d / %d)  \u00B7  %s"), *FNLoc(TEXT("Waiting for players"), TEXT("Venter på spillere")), Rows.Num(), GS->MinPlayersToStart,
				bHost ? *FNLoc(TEXT("invite friends, or START NOW to play alone"), TEXT("inviter venner, eller START NÅ for å spille alene"))
				      : *FNLoc(TEXT("invite friends"), TEXT("inviter venner")));
		}
		else
		{
			Status = FString::Printf(TEXT("%d / %d %s  \u00B7  %s"), ReadyCount, Rows.Num(), *FNLoc(TEXT("ready"), TEXT("klare")),
				*FNLoc(TEXT("the match starts when everyone presses PLAY"), TEXT("kampen starter når alle har trykket PLAY")));
		}
	}
	StatusText->SetText(FText::FromString(Status));
	if (Now > InfoUntil)
	{
		InfoText->SetText(FText::GetEmpty());
	}
}
