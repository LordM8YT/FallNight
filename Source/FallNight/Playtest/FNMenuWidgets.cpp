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
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "HAL/FileManager.h"
#include "FNPlaytestPlayerController.h"

namespace
{
	// Palette from Sildholmen at dusk (linear values of the sRGB hex in the comment).
	const FLinearColor Ink(0.006f, 0.0176f, 0.0307f, 1.f);      // Fjord Ink   #122431 - plates and fades over the 3D scene
	const FLinearColor Silver(0.397f, 0.479f, 0.539f, 1.f);     // Herring Silver #A9B8C2 - secondary text, mode card
	const FLinearColor Accent(1.f, 0.323f, 0.027f, 1.f);        // Sodium Lamp #FF9A2E - PLAY, active tab, countdown only
	const FLinearColor Bone(0.855f, 0.879f, 0.855f, 1.f);       // Sea Fog     #EEF1EE - primary text
	const FLinearColor Buoy(0.745f, 0.053f, 0.028f, 1.f);       // Buoy Red    #E0412F - leave, errors
	const FLinearColor Kelp(0.107f, 0.597f, 0.254f, 1.f);       // Kelp        #5CCB8A - ready
	const FLinearColor Dark = Ink;
	const FLinearColor Muted = Silver;
	const FLinearColor PanelCol(Ink.R, Ink.G, Ink.B, 0.78f);
	const FLinearColor PanelStrong(Ink.R, Ink.G, Ink.B, 0.92f);
	constexpr float SlabShear = -12.f;   // degrees; the "signal flag" lean of PLAY and the mode card

	FLinearColor WithA(const FLinearColor& C, float A) { return FLinearColor(C.R, C.G, C.B, A); }

	/** Barlow Condensed (OFL) from Content/Fonts/Barlow, staged as UFS. Built once at runtime, so no font asset import is needed. */
	UFont* BarlowFont()
	{
		static TWeakObjectPtr<UFont> Cached;
		static bool bTried = false;
		if (!bTried)
		{
			bTried = true;
			const FString Dir = FPaths::ProjectContentDir() / TEXT("Fonts/Barlow/");
			if (IFileManager::Get().FileExists(*(Dir + TEXT("BarlowCondensed-Bold.ttf"))))
			{
				UFont* F = NewObject<UFont>(GetTransientPackage(), TEXT("FN_BarlowCondensed"));
				F->FontCacheType = EFontCacheType::Runtime;
				FCompositeFont& CF = F->GetMutableInternalCompositeFont();
				for (const TCHAR* W : { TEXT("Black"), TEXT("ExtraBold"), TEXT("Bold"), TEXT("SemiBold") })
				{
					CF.DefaultTypeface.Fonts.Add(FTypefaceEntry(FName(W), Dir + FString::Printf(TEXT("BarlowCondensed-%s.ttf"), W), EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
				}
				F->AddToRoot();
				Cached = F;
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("FallNight UI: %sBarlowCondensed-Bold.ttf not found, menus use NotoSans."), *Dir);
			}
		}
		return Cached.Get();
	}

	/** 256-step smooth alpha ramp. 0 = opaque top, 1 = opaque bottom, 2 = opaque left. */
	UTexture2D* RampTexture(int32 Dir)
	{
		static TWeakObjectPtr<UTexture2D> Cache[3];
		Dir = FMath::Clamp(Dir, 0, 2);
		if (UTexture2D* Existing = Cache[Dir].Get())
		{
			return Existing;
		}
		constexpr int32 N = 256;
		const bool bHorizontal = Dir == 2;
		UTexture2D* T = UTexture2D::CreateTransient(bHorizontal ? N : 1, bHorizontal ? 1 : N, PF_B8G8R8A8);
		if (!T || !T->GetPlatformData() || T->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		T->Filter = TF_Bilinear;
		T->AddressX = TA_Clamp;
		T->AddressY = TA_Clamp;
		FColor* Px = static_cast<FColor*>(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
		for (int32 i = 0; i < N; ++i)
		{
			float A = 1.f - float(i) / float(N - 1);
			A = A * A * (3.f - 2.f * A);
			Px[Dir == 1 ? N - 1 - i : i] = FColor(255, 255, 255, (uint8)FMath::RoundToInt(A * 255.f));
		}
		T->GetPlatformData()->Mips[0].BulkData.Unlock();
		T->UpdateResource();
		T->AddToRoot();
		Cache[Dir] = T;
		return T;
	}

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

UFont* FNGetBarlowFont()
{
	return BarlowFont();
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
		Label->SetColorAndOpacity(FSlateColor(LabelHover));
	}
}

void UFNMenuButton::HandleUnhovered()
{
	if (Label)
	{
		Label->SetColorAndOpacity(FSlateColor(LabelNormal));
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
	if (bDisplay && BarlowFont())
	{
		// Barlow is condensed: a fifth larger reads like the old Orbitron size.
		return Display(FMath::RoundToInt(Size * 1.2f), bBold ? TEXT("Bold") : TEXT("SemiBold"), 40);
	}
	UObject* F = NotoFont.Get();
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
	Style.Normal = ColorBrush(WithA(Ink, 0.62f));
	Style.Hovered = ColorBrush(Bone);
	Style.Pressed = ColorBrush(Silver);
	Style.Disabled = ColorBrush(WithA(Ink, 0.3f));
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
	Btn->LabelNormal = Bone;
	Btn->LabelHover = Ink;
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

FSlateFontInfo UFNMenuBase::Display(int32 Size, const TCHAR* Weight, int32 LetterSpacing) const
{
	FSlateFontInfo Info;
	if (UFont* B = BarlowFont())
	{
		Info = FSlateFontInfo(B, Size, FName(Weight));
	}
	else
	{
		Info = Font(Size, true, false);
	}
	Info.LetterSpacing = LetterSpacing;
	return Info;
}

UTextBlock* UFNMenuBase::DText(const FString& Value, int32 Size, const FLinearColor& Color, const TCHAR* Weight, int32 LetterSpacing)
{
	UTextBlock* T = Text(Value, Size, Color, true);
	T->SetFont(Display(Size, Weight, LetterSpacing));
	return T;
}

UImage* UFNMenuBase::Fill(const FLinearColor& Color)
{
	UImage* I = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("I%d"), ++NameCounter));
	I->SetColorAndOpacity(Color);
	I->SetVisibility(ESlateVisibility::HitTestInvisible);
	return I;
}

UImage* UFNMenuBase::Gradient(const FLinearColor& Color, int32 Direction)
{
	UImage* I = Fill(FLinearColor::White);
	FSlateBrush B;
	B.DrawAs = ESlateBrushDrawType::Image;
	if (UTexture2D* T = RampTexture(Direction))
	{
		B.SetResourceObject(T);
		B.TintColor = FSlateColor(Color);
	}
	else
	{
		B.TintColor = FSlateColor(WithA(Color, Color.A * 0.5f));
	}
	I->SetBrush(B);
	return I;
}

UHorizontalBox* UFNMenuBase::HBox()
{
	return WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("H%d"), ++NameCounter));
}

UVerticalBox* UFNMenuBase::VBox()
{
	return WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("V%d"), ++NameCounter));
}

UFNMenuButton* UFNMenuBase::TabButton(UHorizontalBox* Parent, const FString& Label, bool bActive, TFunction<void()> OnPress)
{
	UVerticalBox* Col = VBox();
	UFNMenuButton* Btn = WidgetTree->ConstructWidget<UFNMenuButton>(UFNMenuButton::StaticClass(), *FString::Printf(TEXT("Tab%d"), ++NameCounter));
	FButtonStyle St;
	St.Normal = ColorBrush(FLinearColor::Transparent);
	St.Hovered = St.Normal;
	St.Pressed = St.Normal;
	St.NormalPadding = FMargin(0.f, 6.f, 0.f, 8.f);
	St.PressedPadding = St.NormalPadding;
	Btn->SetStyle(St);
	UTextBlock* T = DText(Label, 22, bActive ? Bone : Silver, TEXT("Bold"), 120);
	Btn->AddChild(T);
	Btn->Label = T;
	Btn->LabelNormal = bActive ? Bone : Silver;
	Btn->LabelHover = Bone;
	Btn->Init(MoveTemp(OnPress));
	Col->AddChildToVerticalBox(Btn);
	UImage* Under = Fill(Accent);
	Under->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	Col->AddChildToVerticalBox(Sized(Under, 0.f, 3.f));
	UHorizontalBoxSlot* S = Parent->AddChildToHorizontalBox(Col);
	S->SetPadding(FMargin(0, 0, 40.f, 0));
	S->SetVerticalAlignment(VAlign_Center);
	TabButtons.Add(Btn);
	TabUnderlines.Add(Under);
	return Btn;
}

void UFNMenuBase::SetActiveTab(int32 Index)
{
	for (int32 i = 0; i < TabButtons.Num(); ++i)
	{
		const bool bOn = i == Index;
		if (UFNMenuButton* B = TabButtons[i])
		{
			B->LabelNormal = bOn ? Bone : Silver;
			if (B->Label && !B->IsHovered())
			{
				B->Label->SetColorAndOpacity(FSlateColor(B->LabelNormal));
			}
		}
		if (TabUnderlines.IsValidIndex(i) && TabUnderlines[i])
		{
			TabUnderlines[i]->SetVisibility(bOn ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		}
	}
}

UFNMenuButton* UFNMenuBase::SlabButton(const FString& Label, int32 Size)
{
	UFNMenuButton* Btn = Button(nullptr, Label, nullptr, true);
	Btn->Label->SetFont(Display(Size, TEXT("Black"), 160));
	Btn->Label->SetJustification(ETextJustify::Center);
	Btn->Label->SetShadowOffset(FVector2D::ZeroVector);
	if (UButtonSlot* BS = Cast<UButtonSlot>(Btn->Label->Slot))
	{
		BS->SetHorizontalAlignment(HAlign_Center);
		BS->SetVerticalAlignment(VAlign_Center);
	}
	// Lean the plate forward and stand the text back up.
	Btn->SetRenderShear(FVector2D(SlabShear, 0.f));
	Btn->Label->SetRenderShear(FVector2D(-SlabShear, 0.f));
	StyleSlab(Btn, Accent, Ink);
	return Btn;
}

void UFNMenuBase::StyleSlab(UFNMenuButton* Btn, const FLinearColor& FillColor, const FLinearColor& LabelColor)
{
	FButtonStyle St = Btn->GetStyle();
	St.Normal = ColorBrush(FillColor);
	St.Hovered = ColorBrush(FLinearColor::LerpUsingHSV(FillColor, Bone, 0.25f));
	St.Pressed = ColorBrush(FLinearColor::LerpUsingHSV(FillColor, Ink, 0.2f));
	St.NormalPadding = FMargin(12.f, 4.f);
	St.PressedPadding = St.NormalPadding;
	Btn->SetStyle(St);
	Btn->LabelNormal = LabelColor;
	Btn->LabelHover = LabelColor;
	Btn->Label->SetColorAndOpacity(FSlateColor(LabelColor));
}

UFNMenuButton* UFNMenuBase::LinkButton(UPanelWidget* Parent, const FString& Label, TFunction<void()> OnPress, const FLinearColor& Color, int32 Size)
{
	UFNMenuButton* Btn = WidgetTree->ConstructWidget<UFNMenuButton>(UFNMenuButton::StaticClass(), *FString::Printf(TEXT("L%d"), ++NameCounter));
	FButtonStyle St;
	St.Normal = ColorBrush(FLinearColor::Transparent);
	St.Hovered = St.Normal;
	St.Pressed = St.Normal;
	St.NormalPadding = FMargin(0.f, 4.f);
	St.PressedPadding = St.NormalPadding;
	Btn->SetStyle(St);
	UTextBlock* T = Text(Label, Size, Color, true);
	Btn->AddChild(T);
	Btn->Label = T;
	Btn->LabelNormal = Color;
	Btn->LabelHover = Bone;
	Btn->Init(MoveTemp(OnPress));
	if (Parent)
	{
		Parent->AddChild(Btn);
	}
	return Btn;
}

void UFNMenuBase::KeyHint(UHorizontalBox* Parent, const FString& Key, const FString& Label)
{
	UBorder* K = Panel(WithA(Bone, 0.9f), FMargin(9.f, 1.f, 9.f, 2.f));
	UTextBlock* KT = DText(Key, 17, Ink, TEXT("Bold"));
	KT->SetShadowOffset(FVector2D::ZeroVector);
	K->SetContent(KT);
	UHorizontalBoxSlot* S1 = Parent->AddChildToHorizontalBox(K);
	S1->SetVerticalAlignment(VAlign_Center);
	S1->SetPadding(FMargin(0, 0, 9.f, 0));
	UHorizontalBoxSlot* S2 = Parent->AddChildToHorizontalBox(Text(Label, 14, Silver, false));
	S2->SetVerticalAlignment(VAlign_Center);
	S2->SetPadding(FMargin(0, 0, 30.f, 0));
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
	// Everything except settings lives in one canvas so OpenSettings can hide it in one go.
	UCanvasPanel* Outer = Root;
	UCanvasPanel* Chrome = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Chrome"));
	PlaceFill(Chrome, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0));
	LeftColumn = Chrome;
	Root = Chrome;

	// Fades over the flyover instead of flat boxes: top band for the nav, bottom band, soft left edge.
	PlaceFill(Gradient(WithA(Ink, .88f), 0), FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0, 0, 0, 230));
	PlaceFill(Gradient(WithA(Ink, .94f), 1), FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(0, -420, 0, 420));
	PlaceFill(Gradient(WithA(Ink, .6f), 2), FAnchors(0.f, 0.f, 0.f, 1.f), FMargin(0, 0, 1000, 0));

	// Top navigation.
	UHorizontalBox* Nav = HBox();
	UHorizontalBoxSlot* LogoSlot = Nav->AddChildToHorizontalBox(DText(TEXT("FALLNIGHT"), 40, Bone, TEXT("Black"), 140));
	LogoSlot->SetVerticalAlignment(VAlign_Center);
	LogoSlot->SetPadding(FMargin(0, 0, 64.f, 0));
	TabButton(Nav, FNLoc(TEXT("PLAY"), TEXT("SPILL")), true, [this]() { ShowPage(0); });
	TabButton(Nav, FNLoc(TEXT("SETTINGS"), TEXT("INNSTILLINGER")), false, [this]() { OpenSettings(); });
	TabButton(Nav, FNLoc(TEXT("FEEDBACK"), TEXT("TILBAKEMELDING")), false, [this]() { ShowPage(2); });
	Place(Nav, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(64.f, 26.f));

	UHorizontalBox* NavRight = HBox();
	UHorizontalBoxSlot* VerSlot = NavRight->AddChildToHorizontalBox(Text(FN_PLAYTEST_VERSION, 13, Silver, false));
	VerSlot->SetVerticalAlignment(VAlign_Center);
	VerSlot->SetPadding(FMargin(0, 0, 36.f, 0));
	LinkButton(NavRight, FNLoc(TEXT("Quit"), TEXT("Avslutt")), [this]()
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	}, Silver, 17);
	Place(NavRight, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-64.f, 36.f));
	PlaceFill(Fill(WithA(Silver, .22f)), FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(64, 92, 64, 1));

	// Left column: one page at a time.
	UVerticalBox* Col = VBox();

	// Main page: where you are and what changed.
	UVerticalBox* Main = VBox();
	MainPage = Main;
	Main->AddChildToVerticalBox(Text(FNLoc(TEXT("Community playtest"), TEXT("Community-playtest")), 16, Silver, false));
	Main->AddChildToVerticalBox(DText(TEXT("SILDHOLMEN"), 96, Bone, TEXT("Black"), 20))->SetPadding(FMargin(0, -6, 0, 0));
	UTextBlock* Pitch = Text(FNLoc(TEXT("Drop in from the sky over a herring-factory island, loot what you find and be the last one standing when the storm closes in."),
		TEXT("Hopp ut over en sildefabrikk-øy, ta det du finner og vær den siste som står når stormen lukker seg.")), 18, Bone, false);
	Pitch->SetAutoWrapText(true);
	Main->AddChildToVerticalBox(Sized(Pitch, 520.f, 0.f))->SetPadding(FMargin(0, 6, 0, 34));
	UBorder* News = Panel(WithA(Ink, .72f), FMargin(22.f, 16.f, 22.f, 18.f));
	UVerticalBox* NewsCol = VBox();
	UHorizontalBox* NewsHead = HBox();
	NewsHead->AddChildToHorizontalBox(DText(FNLoc(TEXT("NEW IN THIS BUILD"), TEXT("NYTT I DENNE BUILDEN")), 20, Bone, TEXT("Bold"), 80))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	NewsHead->AddChildToHorizontalBox(Text(FN_PLAYTEST_VERSION, 13, Silver, false))->SetVerticalAlignment(VAlign_Center);
	NewsCol->AddChildToVerticalBox(NewsHead)->SetPadding(FMargin(0, 0, 0, 10));
	for (const FString& Line : {
		FNLoc(TEXT("A lobby for your party: everyone presses Play to start"), TEXT("Lobby for gruppa: alle trykker Spill for å starte")),
		FNLoc(TEXT("Drop from the sky and steer to where you want to land"), TEXT("Hopp fra himmelen og styr dit du vil lande")),
		FNLoc(TEXT("Play again straight from the results screen"), TEXT("Spill igjen rett fra resultatskjermen")) })
	{
		UHorizontalBox* Row = HBox();
		Row->AddChildToHorizontalBox(Sized(Fill(Accent), 4.f, 4.f))->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* LS = Row->AddChildToHorizontalBox(Text(Line, 15, Bone, false));
		LS->SetPadding(FMargin(12.f, 0, 0, 0));
		LS->SetVerticalAlignment(VAlign_Center);
		NewsCol->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 6));
	}
	News->SetContent(Sized(NewsCol, 476.f, 0.f));
	Main->AddChildToVerticalBox(News);
	Col->AddChildToVerticalBox(Main);

	// More ways to play.
	UVerticalBox* Play = VBox();
	PlayPage = Play;
	Play->AddChildToVerticalBox(DText(FNLoc(TEXT("MORE WAYS TO PLAY"), TEXT("FLERE MÅTER Å SPILLE")), 44, Bone, TEXT("Black"), 40))->SetPadding(FMargin(0, 0, 0, 18));
	Play->AddChildToVerticalBox(Text(TEXT("Steam"), 15, Silver, false))->SetPadding(FMargin(2, 0, 0, 6));
	Button(Play, FNLoc(TEXT("HOST STEAM MATCH"), TEXT("START STEAM-KAMP")), [this]()
	{
		if (UFNPlaytestSessionSubsystem* S = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>()) { S->HostPlaytestSession(); }
	}, true, 420.f);
	Button(Play, FNLoc(TEXT("FIND STEAM MATCH"), TEXT("FINN STEAM-KAMP")), [this]()
	{
		if (UFNPlaytestSessionSubsystem* S = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>()) { S->FindAndJoinPlaytestSession(); }
	}, true, 420.f);
	Play->AddChildToVerticalBox(Text(FNLoc(TEXT("Direct IP (UDP 7777)"), TEXT("Direkte IP (UDP 7777)")), 15, Silver, false))->SetPadding(FMargin(2, 14, 0, 6));
	Button(Play, FNLoc(TEXT("HOST BY IP"), TEXT("VERT MED IP")), [this]()
	{
		if (AFNBRPlayerController* PC = GetBRPC()) { SetStatus(FNLoc(TEXT("Starting match..."), TEXT("Starter kamp..."))); PC->HostDirectMatch(); }
	}, true, 420.f);
	UHorizontalBox* JoinRow = HBox();
	AddressField = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("Address"));
	AddressField->SetHintText(FText::FromString(TEXT("123.45.67.89")));
	{
		FEditableTextBoxStyle St = AddressField->WidgetStyle;
		St.SetBackgroundImageNormal(ColorBrush(WithA(Ink, .85f)));
		St.SetBackgroundImageHovered(ColorBrush(WithA(Ink, .95f)));
		St.SetBackgroundImageFocused(ColorBrush(Ink));
		St.SetForegroundColor(FSlateColor(Bone));
		St.SetPadding(FMargin(14, 12));
		St.SetTextStyle(FTextBlockStyle().SetFont(Font(17, true)).SetColorAndOpacity(FSlateColor(Bone)));
		AddressField->WidgetStyle = St;
	}
	JoinRow->AddChildToHorizontalBox(Sized(AddressField, 256.f, 54.f))->SetPadding(FMargin(0, 0, 8, 0));
	Button(JoinRow, FNLoc(TEXT("JOIN"), TEXT("BLI MED")), [this]()
	{
		const FString Address = AddressField ? AddressField->GetText().ToString().TrimStartAndEnd() : FString();
		if (Address.IsEmpty()) { SetStatus(FNLoc(TEXT("Type the host's IP address first."), TEXT("Skriv inn IP-adressen til verten først."))); return; }
		if (UFNPlaytestSessionSubsystem* S = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>()) { S->JoinServerByAddress(Address); }
	}, true, 156.f);
	Play->AddChildToVerticalBox(JoinRow)->SetPadding(FMargin(0, 0, 0, 18));
	LinkButton(Play, FNLoc(TEXT("Back"), TEXT("Tilbake")), [this]() { ShowPage(0); }, Silver, 17);
	Col->AddChildToVerticalBox(Play);

	// Feedback.
	UVerticalBox* About = VBox();
	AboutPage = About;
	About->AddChildToVerticalBox(DText(FNLoc(TEXT("FEEDBACK"), TEXT("TILBAKEMELDING")), 44, Bone, TEXT("Black"), 40))->SetPadding(FMargin(0, 0, 0, 14));
	UTextBlock* Info = Text(FNLoc(
		TEXT("Thanks for testing FallNight.\n\nIn a match, press F8 to send a short report straight to us: bugs, lag, balance or ideas. It includes your position and FPS.\n\nJoin the Discord to find matches and talk to the team."),
		TEXT("Takk for at du tester FallNight.\n\nTrykk F8 i en kamp for å sende en kort rapport rett til oss: feil, lagg, balanse eller ideer. Den tar med posisjon og FPS.\n\nBli med på Discord for å finne kamper og snakke med oss.")), 17, Bone, false);
	Info->SetAutoWrapText(true);
	About->AddChildToVerticalBox(Sized(Info, 500.f, 0.f))->SetPadding(FMargin(0, 0, 0, 22));
	Button(About, FNLoc(TEXT("OPEN DISCORD"), TEXT("ÅPNE DISCORD")), []()
	{
		FPlatformProcess::LaunchURL(AFNBRPlayerController::DiscordUrl, nullptr, nullptr);
	}, true, 420.f);
	Button(About, FNLoc(TEXT("OPEN LOG FOLDER"), TEXT("ÅPNE LOGGMAPPEN")), []()
	{
		FPlatformProcess::ExploreFolder(*FPaths::ConvertRelativePathToFull(FPaths::ProjectLogDir()));
	}, true, 420.f);
	LinkButton(About, FNLoc(TEXT("Back"), TEXT("Tilbake")), [this]() { ShowPage(0); }, Silver, 17);
	Col->AddChildToVerticalBox(About);
	Place(Col, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(64.f, 150.f));

	// Bottom right: the mode card and PLAY, leaning forward together.
	UVerticalBox* Stack = VBox();
	UBorder* Mode = Panel(WithA(Silver, .96f), FMargin(30.f, 14.f, 30.f, 16.f));
	Mode->SetRenderShear(FVector2D(SlabShear, 0.f));
	UVerticalBox* ModeCol = VBox();
	ModeCol->SetRenderShear(FVector2D(-SlabShear, 0.f));
	UTextBlock* ModeTitle = DText(TEXT("BATTLE ROYALE"), 32, Ink, TEXT("Black"), 80);
	ModeTitle->SetShadowOffset(FVector2D::ZeroVector);
	ModeCol->AddChildToVerticalBox(ModeTitle);
	UTextBlock* ModeSub = Text(FNLoc(TEXT("Sildholmen, up to 16 players. Joins an open match, or hosts one for you."),
		TEXT("Sildholmen, opptil 16 spillere. Blir med i en åpen kamp, eller starter en for deg.")), 15, Ink, false);
	ModeSub->SetShadowOffset(FVector2D::ZeroVector);
	ModeSub->SetAutoWrapText(true);
	ModeCol->AddChildToVerticalBox(Sized(ModeSub, 400.f, 0.f));
	Mode->SetContent(ModeCol);
	Stack->AddChildToVerticalBox(Sized(Mode, 480.f, 0.f))->SetPadding(FMargin(0, 0, 0, 10));
	UFNMenuButton* PlayBtn = SlabButton(FNLoc(TEXT("PLAY"), TEXT("SPILL")), 64);
	PlayBtn->OnPress = [this]()
	{
		SetStatus(FNLoc(TEXT("Looking for a match..."), TEXT("Ser etter en kamp...")));
		if (UFNPlaytestSessionSubsystem* S = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>()) { S->QuickPlay(); }
	};
	Stack->AddChildToVerticalBox(Sized(PlayBtn, 480.f, 108.f));
	UHorizontalBox* Under = HBox();
	StatusText = Text(TEXT(""), 15, Bone, false);
	StatusText->SetAutoWrapText(true);
	Under->AddChildToHorizontalBox(Sized(StatusText, 300.f, 0.f))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UFNMenuButton* More = LinkButton(nullptr, FNLoc(TEXT("More ways to play"), TEXT("Flere måter å spille")), [this]() { ShowPage(1); }, Silver, 15);
	Under->AddChildToHorizontalBox(More)->SetVerticalAlignment(VAlign_Top);
	Stack->AddChildToVerticalBox(Sized(Under, 480.f, 0.f))->SetPadding(FMargin(0, 10, 0, 0));
	Place(Stack, FVector2D(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-80.f, -70.f));

	// Key hints, bottom left.
	UHorizontalBox* Hints = HBox();
	KeyHint(Hints, TEXT("Esc"), FNLoc(TEXT("Back"), TEXT("Tilbake")));
	KeyHint(Hints, TEXT("F8"), FNLoc(TEXT("Feedback in a match"), TEXT("Tilbakemelding i kamp")));
	Place(Hints, FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(64.f, -36.f));

	Root = Outer;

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
			// Shown once, in this box (it used to be repeated in the status line under PLAY, on top of "More ways to play").
			Place(MsgCol, FVector2D(0.5f, 0.f), FVector2D(0.f, 0.f), FVector2D(70.f, 60.f));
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
	SetActiveTab(Page == 2 ? 2 : 0);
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

void UFNLobbyWidget::BuildMenu()
{
	SetIsFocusable(true);

	// Fades so the text reads over the island; the character stands in the open middle-right.
	PlaceFill(Gradient(WithA(Ink, .85f), 0), FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0, 0, 0, 220));
	PlaceFill(Gradient(WithA(Ink, .9f), 1), FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(0, -360, 0, 360));
	PlaceFill(Gradient(WithA(Ink, .62f), 2), FAnchors(0.f, 0.f, 0.f, 1.f), FMargin(0, 0, 820, 0));

	// Top navigation.
	UHorizontalBox* Nav = HBox();
	UHorizontalBoxSlot* LogoSlot = Nav->AddChildToHorizontalBox(DText(TEXT("FALLNIGHT"), 40, Bone, TEXT("Black"), 140));
	LogoSlot->SetVerticalAlignment(VAlign_Center);
	LogoSlot->SetPadding(FMargin(0, 0, 64.f, 0));
	TabButton(Nav, FNLoc(TEXT("LOBBY"), TEXT("LOBBY")), true, []() {});
	TabButton(Nav, FNLoc(TEXT("WARM UP"), TEXT("VARM OPP")), false, [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->LobbyWarmUp(); });
	TabButton(Nav, FNLoc(TEXT("MENU"), TEXT("MENY")), false, [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->SetPauseMenuOpen(true); });
	TabButton(Nav, FNLoc(TEXT("FEEDBACK"), TEXT("TILBAKEMELDING")), false, [this]()
	{
		if (AFNPlaytestPlayerController* PC = Cast<AFNPlaytestPlayerController>(GetOwningPlayer())) { PC->TogglePlaytestPanel(); }
	});
	Place(Nav, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(64.f, 26.f));

	UHorizontalBox* NavRight = HBox();
	UFNMenuButton* Invite = Button(NavRight, FNLoc(TEXT("INVITE FRIENDS"), TEXT("INVITER VENNER")), [this]()
	{
		FString Reason;
		if (AFNBRPlayerController* PC = GetBRPC(); PC && !PC->LobbyInviteFriends(Reason))
		{
			InfoText->SetText(FText::FromString(Reason));
			InfoUntil = GetWorld()->GetRealTimeSeconds() + 7.f;
		}
	}, false);
	Invite->Label->SetFont(Display(18, TEXT("Bold"), 100));
	{
		FButtonStyle St = Invite->GetStyle();
		St.NormalPadding = FMargin(20.f, 7.f, 20.f, 9.f);
		St.PressedPadding = St.NormalPadding;
		Invite->SetStyle(St);
	}
	if (UHorizontalBoxSlot* IS = Cast<UHorizontalBoxSlot>(Invite->Slot)) { IS->SetPadding(FMargin(0, 0, 28.f, 0)); }
	UFNMenuButton* Leave = LinkButton(NavRight, FNLoc(TEXT("Leave"), TEXT("Forlat")), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->LeaveMatch(); }, Buoy, 17);
	if (UHorizontalBoxSlot* LS = Cast<UHorizontalBoxSlot>(Leave->Slot)) { LS->SetVerticalAlignment(VAlign_Center); }
	Place(NavRight, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-64.f, 34.f));
	PlaceFill(Fill(WithA(Silver, .22f)), FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(64, 92, 64, 1));

	// Party, left.
	UVerticalBox* Party = VBox();
	UHorizontalBox* PartyHead = HBox();
	PartyTitle = DText(FNLoc(TEXT("PARTY"), TEXT("GRUPPE")), 30, Bone, TEXT("Black"), 100);
	PartyHead->AddChildToHorizontalBox(PartyTitle)->SetVerticalAlignment(VAlign_Bottom);
	PartyCount = Text(FString(), 16, Silver, false);
	UHorizontalBoxSlot* PCS = PartyHead->AddChildToHorizontalBox(PartyCount);
	PCS->SetVerticalAlignment(VAlign_Bottom);
	PCS->SetPadding(FMargin(14.f, 0, 0, 5.f));
	Party->AddChildToVerticalBox(PartyHead)->SetPadding(FMargin(0, 0, 0, 12));
	PartyList = VBox();
	Party->AddChildToVerticalBox(PartyList);
	InfoText = Text(FString(), 14, Accent, false);
	InfoText->SetAutoWrapText(true);
	Party->AddChildToVerticalBox(Sized(InfoText, 400.f, 0.f))->SetPadding(FMargin(0, 10, 0, 0));
	Place(Party, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(64.f, 150.f));

	// Countdown, top centre.
	UVerticalBox* Count = VBox();
	UTextBlock* CountLabel = Text(FNLoc(TEXT("Match starts in"), TEXT("Kampen starter om")), 17, Bone, false);
	CountLabel->SetJustification(ETextJustify::Center);
	Count->AddChildToVerticalBox(CountLabel)->SetHorizontalAlignment(HAlign_Center);
	CountdownText = DText(FString(), 128, Accent, TEXT("Black"));
	CountdownText->SetJustification(ETextJustify::Center);
	Count->AddChildToVerticalBox(CountdownText)->SetHorizontalAlignment(HAlign_Center);
	Count->SetVisibility(ESlateVisibility::Collapsed);
	CountdownBox = Count;
	Place(Count, FVector2D(.5f, 0.f), FVector2D(.5f, 0.f), FVector2D(0.f, 112.f));

	// Bottom right: outfit, mode card, PLAY.
	UVerticalBox* Stack = VBox();
	UHorizontalBox* SkinRow = HBox();
	auto Arrow = [this, SkinRow](const TCHAR* Glyph, int32 Dir)
	{
		UFNMenuButton* B = Button(SkinRow, Glyph, [this, Dir]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->LobbyCycleSkin(Dir); }, false, 52.f);
		B->Label->SetFont(Display(30, TEXT("Bold")));
		if (USizeBox* SB = Cast<USizeBox>(B->GetParent())) { SB->SetWidthOverride(52.f); SB->SetHeightOverride(52.f); }
		if (UButtonSlot* BS = Cast<UButtonSlot>(B->Label->Slot)) { BS->SetHorizontalAlignment(HAlign_Center); BS->SetVerticalAlignment(VAlign_Center); }
		FButtonStyle St = B->GetStyle();
		St.NormalPadding = FMargin(0.f);
		St.PressedPadding = St.NormalPadding;
		B->SetStyle(St);
		return B;
	};
	Arrow(TEXT("\u2039"), -1);
	UVerticalBox* SkinCol = VBox();
	UTextBlock* SkinLabel = Text(FNLoc(TEXT("Outfit"), TEXT("Antrekk")), 13, Silver, false);
	SkinLabel->SetJustification(ETextJustify::Center);
	SkinCol->AddChildToVerticalBox(SkinLabel)->SetHorizontalAlignment(HAlign_Center);
	SkinText = DText(TEXT("SOLDIER"), 26, Bone, TEXT("Bold"), 100);
	SkinText->SetJustification(ETextJustify::Center);
	SkinCol->AddChildToVerticalBox(SkinText)->SetHorizontalAlignment(HAlign_Center);
	UHorizontalBoxSlot* SkinSlot = SkinRow->AddChildToHorizontalBox(Sized(SkinCol, 300.f, 0.f));
	SkinSlot->SetVerticalAlignment(VAlign_Center);
	SkinSlot->SetPadding(FMargin(0, 0, 8.f, 0));
	Arrow(TEXT("\u203A"), 1);
	UVerticalBoxSlot* SkinRowSlot = Stack->AddChildToVerticalBox(SkinRow);
	SkinRowSlot->SetPadding(FMargin(0, 0, 0, 16));
	SkinRowSlot->SetHorizontalAlignment(HAlign_Center);

	UBorder* Mode = Panel(WithA(Silver, .96f), FMargin(30.f, 14.f, 30.f, 16.f));
	Mode->SetRenderShear(FVector2D(SlabShear, 0.f));
	UVerticalBox* ModeCol = VBox();
	ModeCol->SetRenderShear(FVector2D(-SlabShear, 0.f));
	UTextBlock* ModeTitle = DText(TEXT("BATTLE ROYALE"), 32, Ink, TEXT("Black"), 80);
	ModeTitle->SetShadowOffset(FVector2D::ZeroVector);
	ModeCol->AddChildToVerticalBox(ModeTitle);
	StatusText = Text(FString(), 15, Ink, false);
	StatusText->SetShadowOffset(FVector2D::ZeroVector);
	StatusText->SetAutoWrapText(true);
	ModeCol->AddChildToVerticalBox(Sized(StatusText, 400.f, 0.f));
	Mode->SetContent(ModeCol);
	Stack->AddChildToVerticalBox(Sized(Mode, 480.f, 0.f))->SetPadding(FMargin(0, 0, 0, 10));

	PlayButton = SlabButton(FNLoc(TEXT("PLAY"), TEXT("SPILL")), 64);
	PlayButton->OnPress = [this]()
	{
		const AFNPlayerState* PS = GetOwningPlayerState<AFNPlayerState>();
		const bool bNow = bReadyPending ? bShownReady : (PS && PS->bReady);
		bShownReady = !bNow;
		bReadyPending = true;
		ReadyPendingUntil = GetWorld()->GetRealTimeSeconds() + 1.5f;
		if (AFNBRPlayerController* PC = GetBRPC()) { PC->ServerSetReady(!bNow); }
		Refresh();
	};
	Stack->AddChildToVerticalBox(Sized(PlayButton, 480.f, 108.f));
	UHorizontalBox* Under = HBox();
	PlaySub = Text(FString(), 15, Silver, false);
	Under->AddChildToHorizontalBox(PlaySub)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	StartNowButton = LinkButton(Under, FNLoc(TEXT("Host: start now"), TEXT("Vert: start nå")), [this]() { if (AFNBRPlayerController* PC = GetBRPC()) PC->FNStart(); }, Accent, 15);
	Stack->AddChildToVerticalBox(Sized(Under, 480.f, 0.f))->SetPadding(FMargin(0, 10, 0, 0));
	Place(Stack, FVector2D(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-80.f, -70.f));

	// Key hints, bottom centre (the F8 badge sits bottom left).
	UHorizontalBox* Hints = HBox();
	KeyHint(Hints, TEXT("Esc"), FNLoc(TEXT("Menu"), TEXT("Meny")));
	KeyHint(Hints, TEXT("F8"), FNLoc(TEXT("Feedback"), TEXT("Tilbakemelding")));
	Place(Hints, FVector2D(.5f, 1.f), FVector2D(.5f, 1.f), FVector2D(15.f, -34.f));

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

	// Party rows (rebuilt only when names or ready states change).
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
		const int32 Shown = FMath::Min(Rows.Num(), 8);
		for (int32 i = 0; i < Shown; ++i)
		{
			UBorder* Plate = Panel(WithA(Ink, .66f), FMargin(0));
			UHorizontalBox* HB = HBox();
			HB->AddChildToHorizontalBox(Sized(Fill(Rows[i].bReady ? Kelp : WithA(Silver, .35f)), 4.f, 48.f));
			UTextBlock* N = DText(Rows[i].Name.Left(20).ToUpper(), 22, Bone, TEXT("Bold"), 60);
			UHorizontalBoxSlot* NS = HB->AddChildToHorizontalBox(N);
			NS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			NS->SetVerticalAlignment(VAlign_Center);
			NS->SetPadding(FMargin(16.f, 0, 8.f, 0));
			if (Rows[i].bMe)
			{
				UHorizontalBoxSlot* YS = HB->AddChildToHorizontalBox(Text(FNLoc(TEXT("You"), TEXT("Deg")), 13, Silver, false));
				YS->SetVerticalAlignment(VAlign_Center);
				YS->SetPadding(FMargin(0, 0, 14.f, 0));
			}
			UTextBlock* St = Text(Rows[i].bReady ? FNLoc(TEXT("Ready"), TEXT("Klar")) : FNLoc(TEXT("Not ready"), TEXT("Ikke klar")), 15, Rows[i].bReady ? Kelp : Silver, true);
			UHorizontalBoxSlot* SS = HB->AddChildToHorizontalBox(St);
			SS->SetVerticalAlignment(VAlign_Center);
			SS->SetPadding(FMargin(0, 0, 18.f, 0));
			Plate->SetContent(HB);
			PartyList->AddChildToVerticalBox(Sized(Plate, 420.f, 48.f))->SetPadding(FMargin(0, 0, 0, 4));
		}
		if (Rows.Num() > Shown)
		{
			PartyList->AddChildToVerticalBox(Text(FString::Printf(TEXT("+ %d %s"), Rows.Num() - Shown, *FNLoc(TEXT("more"), TEXT("til"))), 14, Silver, false))->SetPadding(FMargin(4, 2, 0, 4));
		}
		// An open slot that invites, like the empty pads around the character in big BR lobbies.
		UFNMenuButton* InviteSlot = Button(nullptr, FNLoc(TEXT("+   INVITE A FRIEND"), TEXT("+   INVITER EN VENN")), [this]()
		{
			FString Reason;
			if (AFNBRPlayerController* BPC = GetBRPC(); BPC && !BPC->LobbyInviteFriends(Reason))
			{
				InfoText->SetText(FText::FromString(Reason));
				InfoUntil = GetWorld()->GetRealTimeSeconds() + 7.f;
			}
		}, false);
		FButtonStyle St = InviteSlot->GetStyle();
		St.Normal = ColorBrush(WithA(Silver, .12f));
		St.NormalPadding = FMargin(20.f, 0.f);
		St.PressedPadding = St.NormalPadding;
		InviteSlot->SetStyle(St);
		InviteSlot->Label->SetFont(Display(18, TEXT("Bold"), 100));
		InviteSlot->Label->SetColorAndOpacity(FSlateColor(Silver));
		InviteSlot->LabelNormal = Silver;
		if (UButtonSlot* BS = Cast<UButtonSlot>(InviteSlot->Label->Slot)) { BS->SetHorizontalAlignment(HAlign_Left); }
		PartyList->AddChildToVerticalBox(Sized(InviteSlot, 420.f, 48.f));
	}
	const int32 MaxPlayers = GS->MaxPlayers > 0 ? GS->MaxPlayers : FMath::Max(Rows.Num(), GS->MinPlayersToStart);
	PartyCount->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Rows.Num(), MaxPlayers)));

	// PLAY / READY.
	if (bReadyPending && (Now > ReadyPendingUntil || (PS && PS->bReady == bShownReady)))
	{
		bReadyPending = false;
	}
	const bool bReady = bReadyPending ? bShownReady : (PS && PS->bReady);
	PlayButton->Label->SetText(FText::FromString(bReady ? FNLoc(TEXT("READY"), TEXT("KLAR")) : FNLoc(TEXT("PLAY"), TEXT("SPILL"))));
	StyleSlab(PlayButton, bReady ? Kelp : Accent, Ink);
	PlaySub->SetText(FText::FromString(bReady ? FNLoc(TEXT("Waiting for the others. Click to cancel."), TEXT("Venter på de andre. Klikk for å angre."))
		: FNLoc(TEXT("Press when you're ready"), TEXT("Trykk når du er klar"))));

	const bool bHost = PC && PC->IsMatchHost();
	StartNowButton->SetVisibility(bHost && GS->Phase == EFNMatchPhase::WaitingForPlayers ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	const AFNCharacter* Char = Cast<AFNCharacter>(GetOwningPlayerPawn());
	const int32 Skin = PS && PS->PreferredSkin >= 0 ? PS->PreferredSkin : (Char ? Char->SkinIndex : 0);
	SkinText->SetText(FText::FromString(AFNCharacter::SkinDisplayName(Skin)));

	// Status, inside the mode card.
	FString Status;
	if (GS->Phase == EFNMatchPhase::Countdown)
	{
		CountdownBox->SetVisibility(ESlateVisibility::HitTestInvisible);
		CountdownText->SetText(FText::AsNumber(FMath::CeilToInt(GS->GetPhaseSecondsLeft())));
		Status = FNLoc(TEXT("Get ready. Everyone drops in empty-handed, so loot fast."), TEXT("Gjør deg klar. Alle hopper ut tomhendte, så loot raskt."));
	}
	else
	{
		CountdownBox->SetVisibility(ESlateVisibility::Collapsed);
		if (Rows.Num() < GS->MinPlayersToStart)
		{
			Status = FString::Printf(TEXT("%s (%d / %d). %s"), *FNLoc(TEXT("Waiting for players"), TEXT("Venter på spillere")), Rows.Num(), GS->MinPlayersToStart,
				bHost ? *FNLoc(TEXT("Invite friends, or start now to play alone."), TEXT("Inviter venner, eller start nå for å spille alene."))
				      : *FNLoc(TEXT("Invite friends to fill the lobby."), TEXT("Inviter venner for å fylle lobbyen.")));
		}
		else
		{
			Status = FString::Printf(TEXT("%d %s %d %s. %s"), ReadyCount, *FNLoc(TEXT("of"), TEXT("av")), Rows.Num(), *FNLoc(TEXT("ready"), TEXT("klare")),
				*FNLoc(TEXT("The match starts when everyone presses Play."), TEXT("Kampen starter når alle har trykket Spill.")));
		}
	}
	StatusText->SetText(FText::FromString(Status));
	if (Now > InfoUntil)
	{
		InfoText->SetText(FText::GetEmpty());
	}
}
