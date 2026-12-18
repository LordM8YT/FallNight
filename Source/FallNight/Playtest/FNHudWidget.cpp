#include "FNHudWidget.h"
#include "FNMenuWidgets.h"
#include "Engine/Font.h"
#include "FNRadio.h"
#include "FNRadioTransmitter.h"

#include "FNAudio.h"
#include "FNSettings.h"
#include "FNBRPlayerController.h"
#include "FNCharacter.h"
#include "FNGameState.h"
#include "FNHealthComponent.h"
#include "FNInventoryComponent.h"
#include "FNPickup.h"
#include "FNPlayerState.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/DrawElements.h"

static TAutoConsoleVariable<int32> CVarFNLanguage(TEXT("fn.Language"), 0, TEXT("HUD language: 0 = English, 1 = Norwegian."));

FString FNLoc(const TCHAR* En, const TCHAR* No)
{
	return CVarFNLanguage.GetValueOnAnyThread() == 1 ? FString(No) : FString(En);
}

namespace
{
	// FallNight palette: dark, military, one warm accent.
	const FLinearColor Panel(0.015f, 0.02f, 0.025f, 0.62f);
	const FLinearColor PanelStrong(0.015f, 0.02f, 0.025f, 0.86f);
	const FLinearColor Accent(1.f, 0.6f, 0.16f, 1.f);
	const FLinearColor Muted(0.62f, 0.66f, 0.62f, 1.f);
	const FLinearColor Danger(0.92f, 0.22f, 0.16f, 1.f);
	const FLinearColor ShieldBlue(0.36f, 0.66f, 0.95f, 1.f);
	const FLinearColor Bone(0.92f, 0.9f, 0.84f, 1.f);

	FString Clock(float Seconds)
	{
		const int32 S = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	}
	const TCHAR* Card = TEXT("/Game/UI/Hud/Art/MI_UI_Base_WeaponCard.MI_UI_Base_WeaponCard");
}

FSlateFontInfo UFNHudWidget::Font(int32 Size, bool bBold, bool bDisplay) const
{
	// Display text (MATCH OVER, LOBBY, the countdown, ELIMINATED) uses the menus' Barlow Condensed, so the HUD
	// and the menus read as one game; Orbitron only when the Barlow files are missing.
	if (bDisplay)
	{
		if (UFont* B = FNGetBarlowFont())
		{
			FSlateFontInfo Info(B, FMath::RoundToInt(Size * 1.2f), bBold ? FName(TEXT("Bold")) : FName(TEXT("SemiBold")));
			Info.LetterSpacing = 40;
			return Info;
		}
	}
	UObject* F = bDisplay && OrbitronFont ? OrbitronFont.Get() : NotoFont.Get();
	if (!F)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
	}
	return FSlateFontInfo(F, Size, bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
}

UTextBlock* UFNHudWidget::MakeText(const FString& Name, int32 Size, const FLinearColor& Color, bool bBold, bool bDisplay)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *Name);
	T->SetFont(Font(Size, bBold, bDisplay));
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetShadowOffset(FVector2D(1.f, 1.f));
	T->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, .7f));
	return T;
}

UBorder* UFNHudWidget::MakePanel(const FString& Name, const FLinearColor& Color, const FMargin& InPadding)
{
	UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *Name);
	// One flat rounded layer that always fills the border (the old Lyra angled-box material drew a
	// second, offset inner box that did not follow the panel size).
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(FLinearColor::White);
	Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(4.f, 4.f, 4.f, 4.f), FSlateColor(FLinearColor(1.f, 1.f, 1.f, .10f)), 1.f);
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	B->SetBrush(Brush);
	B->SetBrushColor(Color);
	B->SetPadding(InPadding);
	return B;
}

UImage* UFNHudWidget::MakeMatImage(const FString& Name, const TCHAR* MaterialPath, UMaterialInstanceDynamic*& OutMID, const FVector2D& Size)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *Name);
	OutMID = nullptr;
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, MaterialPath))
	{
		OutMID = UMaterialInstanceDynamic::Create(Mat, this);
		Img->SetBrushFromMaterial(OutMID);
	}
	Img->SetDesiredSizeOverride(Size);
	return Img;
}

UButton* UFNHudWidget::MakeButton(const FString& Name, const FString& Label, const FLinearColor& Color, UPanelWidget* Parent)
{
	UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), *Name);
	Btn->SetBackgroundColor(Color);
	UTextBlock* T = MakeText(Name + TEXT("_Label"), 15, FLinearColor::White);
	T->SetText(FText::FromString(Label));
	T->SetJustification(ETextJustify::Center);
	Btn->AddChild(T);
	if (UHorizontalBox* HB = Cast<UHorizontalBox>(Parent))
	{
		UHorizontalBoxSlot* S = HB->AddChildToHorizontalBox(Btn);
		S->SetPadding(FMargin(6, 0, 6, 0));
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	return Btn;
}

USizeBox* UFNHudWidget::Sized(UWidget* W, float Wd, float Ht)
{
	USizeBox* S = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	if (Wd > 0.f) { S->SetWidthOverride(Wd); }
	if (Ht > 0.f) { S->SetHeightOverride(Ht); }
	S->AddChild(W);
	return S;
}

void UFNHudWidget::Place(UWidget* W, const FVector2D& Anchor, const FVector2D& Alignment, const FVector2D& Pos, const FVector2D& Size, bool bAutoSize)
{
	UCanvasPanelSlot* S = Root->AddChildToCanvas(W);
	S->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
	S->SetAlignment(Alignment);
	S->SetPosition(Pos);
	S->SetAutoSize(bAutoSize);
	if (!bAutoSize)
	{
		S->SetSize(Size);
	}
}

void UFNHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
}

TSharedRef<SWidget> UFNHudWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UFNHudWidget::BuildTree()
{
	NotoFont = LoadObject<UObject>(nullptr, TEXT("/Game/UI/Foundation/Fonts/NotoSans.NotoSans"));
	OrbitronFont = LoadObject<UObject>(nullptr, TEXT("/Game/UI/Foundation/Fonts/Orbitron.Orbitron"));
	MinimapTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/FallNight/Playtest/UI/T_FN_Minimap.T_FN_Minimap"));
	MinimapBrush.SetResourceObject(MinimapTexture);
	MinimapBrush.DrawAs = ESlateBrushDrawType::Image;
	WhiteBrush.DrawAs = ESlateBrushDrawType::Image;
	WhiteBrush.TintColor = FSlateColor(FLinearColor::White);

	Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// ---- Top centre: zone phase and timer under the painted compass (compass is 44 px tall at y 14).
	UVerticalBox* ZoneBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ZoneBox"));
	ZoneText = MakeText(TEXT("ZoneText"), 12, Muted);
	ZoneTimer = MakeText(TEXT("ZoneTimer"), 20, FLinearColor::White);
	ZoneText->SetJustification(ETextJustify::Center);
	ZoneTimer->SetJustification(ETextJustify::Center);
	ZoneBox->AddChildToVerticalBox(ZoneText)->SetHorizontalAlignment(HAlign_Center);
	ZoneBox->AddChildToVerticalBox(ZoneTimer)->SetHorizontalAlignment(HAlign_Center);
	Place(ZoneBox, FVector2D(.5f, 0.f), FVector2D(.5f, 0.f), FVector2D(0, 64));
	WarningText = MakeText(TEXT("Warning"), 16, Danger);
	WarningText->SetJustification(ETextJustify::Center);
	Place(WarningText, FVector2D(.5f, 0.f), FVector2D(.5f, 0.f), FVector2D(0, 118));

	// ---- Top right: alive + kills under the painted minimap (230 px at 24,24 from the corner).
	UBorder* Counters = MakePanel(TEXT("Counters"), Panel, FMargin(12, 6, 12, 6));
	UHorizontalBox* CB = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CounterBox"));
	Counters->SetContent(CB);
	UTextBlock* AliveLbl = MakeText(TEXT("AliveLbl"), 11, Muted); AliveLbl->SetText(FText::FromString(FNLoc(TEXT("ALIVE  "), TEXT("I LIVE  "))));
	AliveText = MakeText(TEXT("Alive"), 19, FLinearColor::White);
	UTextBlock* KillsLbl = MakeText(TEXT("KillsLbl"), 11, Muted); KillsLbl->SetText(FText::FromString(TEXT("      KILLS  ")));
	KillsText = MakeText(TEXT("Kills"), 19, Accent);
	for (UWidget* W : TArray<UWidget*>{ AliveLbl, AliveText, KillsLbl, KillsText })
	{
		CB->AddChildToHorizontalBox(W)->SetVerticalAlignment(VAlign_Center);
	}
	Place(Counters, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-24, 262));
	FeedBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Feed"));
	Place(FeedBox, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-24, 306));

	// ---- Bottom left: name, segmented shield, Lyra health bar.
	UVerticalBox* Vitals = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Vitals"));
	VitalsRoot = Vitals;
	NameText = MakeText(TEXT("Name"), 14, Bone);
	Vitals->AddChildToVerticalBox(NameText)->SetPadding(FMargin(2, 0, 0, 4));
	UHorizontalBox* ShieldRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ShieldRow"));
	for (int32 i = 0; i < 4; ++i)
	{
		UProgressBar* P = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), *FString::Printf(TEXT("Shield%d"), i));
		FProgressBarStyle Style = P->GetWidgetStyle();
		Style.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.f, 0.f, 0.f, .55f));
		Style.FillImage.TintColor = FSlateColor(FLinearColor::White);
		P->SetWidgetStyle(Style);
		P->SetFillColorAndOpacity(ShieldBlue);
		UHorizontalBoxSlot* S = ShieldRow->AddChildToHorizontalBox(P);
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetPadding(FMargin(0, 0, i < 3 ? 4 : 0, 0));
		ShieldSegments.Add(P);
	}
	USizeBox* ShieldSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ShieldSize"));
	ShieldSize->SetWidthOverride(320.f); ShieldSize->SetHeightOverride(10.f);
	ShieldSize->AddChild(ShieldRow);
	Vitals->AddChildToVerticalBox(ShieldSize)->SetPadding(FMargin(0, 0, 0, 4));
	UHorizontalBox* HealthRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HealthRow"));
	HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("HealthBar"));
	{
		FProgressBarStyle Style = HealthBar->GetWidgetStyle();
		Style.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.f, 0.f, 0.f, .6f));
		Style.FillImage.TintColor = FSlateColor(FLinearColor::White);
		HealthBar->SetWidgetStyle(Style);
		HealthBar->SetFillColorAndOpacity(Bone);
	}
	HealthRow->AddChildToHorizontalBox(Sized(HealthBar, 320.f, 20.f))->SetVerticalAlignment(VAlign_Center);
	HealthText = MakeText(TEXT("HealthText"), 20, FLinearColor::White);
	UHorizontalBoxSlot* HTS = HealthRow->AddChildToHorizontalBox(HealthText);
	HTS->SetVerticalAlignment(VAlign_Center); HTS->SetPadding(FMargin(10, 0, 0, 0));
	Vitals->AddChildToVerticalBox(HealthRow);
	Place(Vitals, FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(28, -70));

	// ---- Bottom right: quickbar with Lyra weapon cards, ammo, items.
	UVerticalBox* WeaponBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("WeaponBox"));
	WeaponRoot = WeaponBox;
	UHorizontalBox* AmmoRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("AmmoRow"));
	WeaponName = MakeText(TEXT("WeaponName"), 13, Accent);
	MagText = MakeText(TEXT("Mag"), 40, FLinearColor::White);
	ReserveText = MakeText(TEXT("Reserve"), 18, Muted, false);
	UVerticalBox* NameMag = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("NameMag"));
	NameMag->AddChildToVerticalBox(WeaponName)->SetHorizontalAlignment(HAlign_Right);
	UHorizontalBox* MagRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MagRow"));
	MagRow->AddChildToHorizontalBox(MagText)->SetVerticalAlignment(VAlign_Bottom);
	UHorizontalBoxSlot* RS = MagRow->AddChildToHorizontalBox(ReserveText);
	RS->SetVerticalAlignment(VAlign_Bottom); RS->SetPadding(FMargin(8, 0, 0, 8));
	NameMag->AddChildToVerticalBox(MagRow)->SetHorizontalAlignment(HAlign_Right);
	AmmoRow->AddChildToHorizontalBox(NameMag);
	WeaponBox->AddChildToVerticalBox(AmmoRow)->SetHorizontalAlignment(HAlign_Right);
	UHorizontalBox* Cards = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Cards"));
	for (int32 i = 0; i < 2; ++i)
	{
		UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), *FString::Printf(TEXT("CardO%d"), i));
		UMaterialInstanceDynamic* M = nullptr;
		UBorder* CardBg = MakePanel(FString::Printf(TEXT("CardBg%d"), i), Panel, FMargin(0));
		CardPanels.Add(CardBg);
		{ UOverlaySlot* BS = O->AddChildToOverlay(CardBg); BS->SetHorizontalAlignment(HAlign_Fill); BS->SetVerticalAlignment(VAlign_Fill); }
		UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("Card%d"), i));
		UOverlaySlot* IS0 = O->AddChildToOverlay(Img);
		IS0->SetHorizontalAlignment(HAlign_Center); IS0->SetVerticalAlignment(VAlign_Center); IS0->SetPadding(FMargin(10, 14, 10, 14));
		UTextBlock* Key = MakeText(FString::Printf(TEXT("CardKey%d"), i), 12, Bone);
		Key->SetText(FText::AsNumber(i + 1));
		CardKeys.Add(Key);
		UOverlaySlot* KS = O->AddChildToOverlay(Key);
		KS->SetHorizontalAlignment(HAlign_Left); KS->SetVerticalAlignment(VAlign_Top); KS->SetPadding(FMargin(8, 4, 0, 0));
		UTextBlock* Lbl = MakeText(FString::Printf(TEXT("CardLbl%d"), i), 10, Muted);
		UOverlaySlot* LS = O->AddChildToOverlay(Lbl);
		LS->SetHorizontalAlignment(HAlign_Right); LS->SetVerticalAlignment(VAlign_Bottom); LS->SetPadding(FMargin(0, 0, 8, 4));
		UHorizontalBoxSlot* CS = Cards->AddChildToHorizontalBox(Sized(O, 150.f, 76.f));
		CS->SetPadding(FMargin(i == 0 ? 0 : 6, 0, 0, 0));
		Img->SetVisibility(ESlateVisibility::Hidden); CardImages.Add(Img); CardMIDs.Add(M); CardLabels.Add(Lbl);
	}
	ShownCardIds.Init(NAME_None, 2);
	WeaponBox->AddChildToVerticalBox(Cards)->SetPadding(FMargin(0, 6, 0, 6));
	UHorizontalBox* Items = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Items"));
	UBorder* MedBox = MakePanel(TEXT("MedBox"), Panel, FMargin(10, 4, 10, 4));
	MedText = MakeText(TEXT("Med"), 13, FLinearColor::White);
	MedBox->SetContent(MedText);
	UBorder* CellBox = MakePanel(TEXT("CellBox"), Panel, FMargin(10, 4, 10, 4));
	CellText = MakeText(TEXT("Cell"), 13, ShieldBlue);
	CellBox->SetContent(CellText);
	Items->AddChildToHorizontalBox(MedBox)->SetPadding(FMargin(0, 0, 6, 0));
	Items->AddChildToHorizontalBox(CellBox);
	WeaponBox->AddChildToVerticalBox(Items)->SetHorizontalAlignment(HAlign_Right);
	Place(WeaponBox, FVector2D(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-28, -24));

	// ---- Centre: Lyra reticle, hit marker, elimination marker, prompt, busy bar, countdown.
	UMaterialInstanceDynamic* RM = nullptr;
	Reticle = MakeMatImage(TEXT("Reticle"), TEXT("/Game/UI/Hud/Art/MI_UI_Reticles_CrossHair_Rifle.MI_UI_Reticles_CrossHair_Rifle"), RM, FVector2D(56, 56));
	ReticleMID = RM;
	Place(Reticle, FVector2D(.5f, .5f), FVector2D(.5f, .5f), FVector2D(0, 0), FVector2D(56, 56), false);
	UMaterialInstanceDynamic* HMk = nullptr;
	HitMarker = MakeMatImage(TEXT("HitMarker"), TEXT("/Game/UI/Hud/Art/MI_UI_Reticles_HitMarker.MI_UI_Reticles_HitMarker"), HMk, FVector2D(44, 44));
	HitMID = HMk;
	Place(HitMarker, FVector2D(.5f, .5f), FVector2D(.5f, .5f), FVector2D(0, 0), FVector2D(44, 44), false);
	UMaterialInstanceDynamic* KM = nullptr;
	KillMarker = MakeMatImage(TEXT("KillMarker"), TEXT("/Game/UI/Hud/Art/MI_UI_Reticles_EliminationMarker.MI_UI_Reticles_EliminationMarker"), KM, FVector2D(72, 72));
	KillMID = KM;
	Place(KillMarker, FVector2D(.5f, .5f), FVector2D(.5f, .5f), FVector2D(0, 0), FVector2D(72, 72), false);

	PromptPanel = MakePanel(TEXT("Prompt"), PanelStrong, FMargin(14, 6, 14, 6));
	PromptText = MakeText(TEXT("PromptText"), 15);
	PromptPanel->SetContent(PromptText);
	Place(PromptPanel, FVector2D(.5f, .5f), FVector2D(.5f, 0.f), FVector2D(0, 90));

	ActionPanel = MakePanel(TEXT("Action"), PanelStrong, FMargin(14, 6, 14, 8));
	UVerticalBox* AB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ActionBox"));
	ActionPanel->SetContent(AB);
	ActionText = MakeText(TEXT("ActionText"), 12, Muted);
	AB->AddChildToVerticalBox(ActionText)->SetHorizontalAlignment(HAlign_Center);
	ActionBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ActionBar"));
	ActionBar->SetFillColorAndOpacity(Accent);
	AB->AddChildToVerticalBox(ActionBar)->SetPadding(FMargin(0, 4, 0, 0));
	Place(ActionPanel, FVector2D(.5f, .5f), FVector2D(.5f, 0.f), FVector2D(0, 50), FVector2D(220, 46), false);

	BigText = MakeText(TEXT("Big"), 52, Accent, true);
	BigText->SetJustification(ETextJustify::Center);
	Place(BigText, FVector2D(.5f, .3f), FVector2D(.5f, .5f), FVector2D(0, 0));
	SubText = MakeText(TEXT("Sub"), 15, Bone);
	SubText->SetJustification(ETextJustify::Center);
	Place(SubText, FVector2D(.5f, .3f), FVector2D(.5f, 0.f), FVector2D(0, 44));

	// ---- Spectating strip.
	LobbyPanel = MakePanel(TEXT("Lobby"), Panel, FMargin(18, 12, 18, 14));
	{
		UVerticalBox* LB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LobbyBox"));
		LobbyPanel->SetContent(LB);
		LobbyTitle = MakeText(TEXT("LobbyTitle"), 15, Accent, true, true);
		LB->AddChildToVerticalBox(LobbyTitle)->SetPadding(FMargin(0, 0, 0, 8));
		LobbyList = MakeText(TEXT("LobbyList"), 14, Bone, false);
		LB->AddChildToVerticalBox(LobbyList);
		LobbyHint = MakeText(TEXT("LobbyHint"), 12, Muted, false);
		LobbyHint->SetAutoWrapText(true);
		LB->AddChildToVerticalBox(Sized(LobbyHint, 250.f, 0.f))->SetPadding(FMargin(0, 10, 0, 0));
	}
	LobbyPanel->SetVisibility(ESlateVisibility::Collapsed);

	// Controls overlay for new players; H (or Settings) hides it.
	ControlsPanel = MakePanel(TEXT("Controls"), Panel, FMargin(16, 10, 16, 12));
	{
		UVerticalBox* CtlBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ControlsBox"));
		ControlsPanel->SetContent(CtlBox);
		UTextBlock* CT = MakeText(TEXT("ControlsTitle"), 13, Accent, true, true);
		CT->SetText(FText::FromString(FNLoc(TEXT("CONTROLS"), TEXT("KONTROLLER"))));
		CtlBox->AddChildToVerticalBox(CT)->SetPadding(FMargin(0, 0, 0, 6));
		UTextBlock* CL = MakeText(TEXT("ControlsList"), 13, Bone, false);
		ControlsList = CL;
		CL->SetText(FText::FromString(FNLoc(
			TEXT("WASD  move   ·   Shift  sprint   ·   Space  jump\nLMB  fire   ·   RMB  aim   ·   R  reload\nE  pick up loot   ·   1 / 2  weapons\n3  medkit   ·   4  shield cell   ·   C  crouch\nM  map   ·   Esc  menu   ·   F8  feedback   ·   H  hide this"),
			TEXT("WASD  gå   ·   Shift  spurt   ·   Mellomrom  hopp\nVenstre klikk  skyt   ·   Høyre klikk  sikt   ·   R  lad\nE  plukk opp   ·   1 / 2  våpen\n3  medkit   ·   4  skjoldcelle   ·   C  huk\nM  kart   ·   Esc  meny   ·   F8  tilbakemelding   ·   H  skjul"))));
		CtlBox->AddChildToVerticalBox(CL);
	}
	ControlsPanel->SetVisibility(ESlateVisibility::Collapsed);
	Place(ControlsPanel, FVector2D(1.f, .5f), FVector2D(1.f, .5f), FVector2D(-24, 40));
	Place(LobbyPanel, FVector2D(0.f, .5f), FVector2D(0.f, .5f), FVector2D(24, -60));

	SpectatePanel = MakePanel(TEXT("Spectate"), PanelStrong, FMargin(24, 10, 24, 12));
	UVerticalBox* SB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SpectateBox"));
	SpectatePanel->SetContent(SB);
	SpectateTitle = MakeText(TEXT("SpecTitle"), 18, Bone);
	SpectateSub = MakeText(TEXT("SpecSub"), 12, Muted, false);
	SB->AddChildToVerticalBox(SpectateTitle)->SetHorizontalAlignment(HAlign_Center);
	SB->AddChildToVerticalBox(SpectateSub)->SetHorizontalAlignment(HAlign_Center);
	Place(SpectatePanel, FVector2D(.5f, 1.f), FVector2D(.5f, 1.f), FVector2D(0, -150));

	// ---- End screen.
	EndOverlay = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("EndOverlay"));
	EndOverlay->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, .62f));
	EndOverlay->SetHorizontalAlignment(HAlign_Center);
	EndOverlay->SetVerticalAlignment(VAlign_Center);
	UVerticalBox* EB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("EndBox"));
	EndOverlay->SetContent(EB);
	EndTitle = MakeText(TEXT("EndTitle"), 64, Accent, true, true);
	EndPlace = MakeText(TEXT("EndPlace"), 26, FLinearColor::White);
	EndStats = MakeText(TEXT("EndStats"), 16, Muted, false);
	UTextBlock* Ask = MakeText(TEXT("Ask"), 15, Bone, false);
	Ask->SetText(FText::FromString(FNLoc(TEXT("Thanks for playtesting FallNight! What was fun, what was annoying? One minute on Discord helps a lot."),
		TEXT("Takk for at du tester FallNight! Hva var gøy, og hva var irriterende? Ett minutt i Discord hjelper mye."))));
	Ask->SetAutoWrapText(true);
	EndTimer = MakeText(TEXT("EndTimer"), 12, Muted, false);
	for (UTextBlock* T : { EndTitle.Get(), EndPlace.Get(), EndStats.Get(), Ask, EndTimer.Get() })
	{
		T->SetJustification(ETextJustify::Center);
	}
	EB->AddChildToVerticalBox(EndTitle)->SetHorizontalAlignment(HAlign_Center);
	EB->AddChildToVerticalBox(EndPlace)->SetHorizontalAlignment(HAlign_Center);
	EB->AddChildToVerticalBox(EndStats)->SetPadding(FMargin(0, 6, 0, 14));
	EndBoard = MakeText(TEXT("EndBoard"), 14, Bone, false);
	EndBoard->SetJustification(ETextJustify::Center);
	EB->AddChildToVerticalBox(EndBoard)->SetPadding(FMargin(0, 0, 0, 18));
	{
		// PLAY AGAIN / RETURN TO LOBBY (the main choice, above the feedback buttons).
		UHorizontalBox* Choice = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("EndChoice"));
		USizeBox* ChoiceSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ChoiceSize"));
		ChoiceSize->SetWidthOverride(640.f); ChoiceSize->SetHeightOverride(58.f);
		ChoiceSize->AddChild(Choice);
		PlayAgainButton = MakeButton(TEXT("BtnPlayAgain"), FNLoc(TEXT("PLAY AGAIN"), TEXT("SPILL IGJEN")), FLinearColor(.86f, .42f, .06f, 1.f), Choice);
		PlayAgainButton->OnClicked.AddDynamic(this, &UFNHudWidget::OnPlayAgainClicked);
		ReturnLobbyButton = MakeButton(TEXT("BtnReturnLobby"), FNLoc(TEXT("RETURN TO LOBBY"), TEXT("TILBAKE TIL LOBBYEN")), FLinearColor(.16f, .18f, .2f, 1.f), Choice);
		ReturnLobbyButton->OnClicked.AddDynamic(this, &UFNHudWidget::OnReturnLobbyClicked);
		PlayAgainLabel = Cast<UTextBlock>(PlayAgainButton->GetChildAt(0));
		ReturnLobbyLabel = Cast<UTextBlock>(ReturnLobbyButton->GetChildAt(0));
		for (UTextBlock* L : { PlayAgainLabel.Get(), ReturnLobbyLabel.Get() })
		{
			if (L) { L->SetFont(Font(18, true, true)); }
		}
		EB->AddChildToVerticalBox(ChoiceSize)->SetPadding(FMargin(0, 0, 0, 4));
	}
	USizeBox* AskSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("AskSize"));
	AskSize->SetWidthOverride(620.f);
	AskSize->AddChild(Ask);
	EB->AddChildToVerticalBox(AskSize)->SetHorizontalAlignment(HAlign_Center);
	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("EndButtons"));
	USizeBox* BtnSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BtnSize"));
	BtnSize->SetWidthOverride(640.f); BtnSize->SetHeightOverride(44.f);
	BtnSize->AddChild(Buttons);
	SpectateButton = MakeButton(TEXT("BtnSpectate"), FNLoc(TEXT("SPECTATE"), TEXT("SE PÅ")), FLinearColor(.14f, .16f, .14f, 1.f), Buttons);
	SpectateButton->OnClicked.AddDynamic(this, &UFNHudWidget::OnSpectateClicked);
	MakeButton(TEXT("BtnFeedback"), FNLoc(TEXT("FEEDBACK (F8)"), TEXT("TILBAKEMELDING (F8)")), FLinearColor(.2f, .22f, .16f, 1.f), Buttons)->OnClicked.AddDynamic(this, &UFNHudWidget::OnFeedbackClicked);
	MakeButton(TEXT("BtnDiscord"), TEXT("DISCORD"), FLinearColor(.36f, .38f, .9f, 1.f), Buttons)->OnClicked.AddDynamic(this, &UFNHudWidget::OnDiscordClicked);
	EB->AddChildToVerticalBox(BtnSize)->SetPadding(FMargin(0, 18, 0, 0));
	EB->AddChildToVerticalBox(EndTimer)->SetPadding(FMargin(0, 14, 0, 0));
	Place(EndOverlay, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(0, 0), FVector2D(0, 0), false);
	if (UCanvasPanelSlot* ES = Cast<UCanvasPanelSlot>(EndOverlay->Slot))
	{
		ES->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		ES->SetOffsets(FMargin(0.f));
	}

	for (UWidget* W : TArray<UWidget*>{ PromptPanel, ActionPanel, SpectatePanel, EndOverlay, BigText, SubText, WarningText, HitMarker, KillMarker, Reticle })
	{
		W->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

UTexture2D* UFNHudWidget::WeaponIcon(FName WeaponId) const
{
	// White side silhouettes rendered from the Synty weapon meshes (SourceAssets/FallNight/Playtest/T_FN_Wep_*.png).
	static const TSet<FName> Known = { TEXT("Pistol"), TEXT("SMG"), TEXT("Rifle"), TEXT("Shotgun"), TEXT("Sniper") };
	const FString Id = Known.Contains(WeaponId) ? WeaponId.ToString() : FString(TEXT("Rifle"));
	const FString Path = FString::Printf(TEXT("/Game/FallNight/Playtest/UI/T_FN_Wep_%s.T_FN_Wep_%s"), *Id, *Id);
	return LoadObject<UTexture2D>(nullptr, *Path);
}

FString UFNHudWidget::HintKey(FName Action, const TCHAR* Fallback)
{
	if (UFNGameUserSettings* S = UFNGameUserSettings::Get())
	{
		const FKey Key = S->GetKey(Action);
		if (Key.IsValid())
		{
			return UFNGameUserSettings::KeyName(Key);
		}
	}
	return FString(Fallback);
}

void UFNHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Hidden behind the main menu.
	if (const AFNBRPlayerController* MenuPC = Cast<AFNBRPlayerController>(GetOwningPlayer()))
	{
		if (MenuPC->IsInMainMenu() || MenuPC->IsLobbyOpen())
		{
			SetVisibility(ESlateVisibility::Collapsed);
			return;
		}
		if (GetVisibility() == ESlateVisibility::Collapsed)
		{
			SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
	}
	UpdateLobby();
	UpdateStingers();
	{
		const UFNGameUserSettings* S = UFNGameUserSettings::Get();
		const AFNBRPlayerController* CPC = Cast<AFNBRPlayerController>(GetOwningPlayer());
		const bool bShow = S && S->bShowControlsHint && CPC && CPC->GetPawn() && !CPC->IsPauseMenuOpen() && !bEndOpen;
		ControlsPanel->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bShow && ControlsList && GetWorld()->GetRealTimeSeconds() >= NextControlsRefresh)
		{
			NextControlsRefresh = GetWorld()->GetRealTimeSeconds() + 1.f;
			ControlsList->SetText(FText::FromString(S->ControlsText()));
		}
	}
	UpdateTop();
	UpdatePlayer();
	UpdateKillFeed();
	UpdateCenter();
	UpdateEndScreen();
}

void UFNHudWidget::UpdateTop()
{
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	const AFNPlayerState* PS = GetOwningPlayerState<AFNPlayerState>();
	if (!GS)
	{
		return;
	}
	AliveText->SetText(FText::AsNumber(GS->Phase == EFNMatchPhase::InProgress ? GS->AliveCount : GS->PlayerArray.Num()));
	KillsText->SetText(FText::AsNumber(PS ? PS->Kills : 0));
	FString Z, T;
	FLinearColor TC = FLinearColor::White;
	switch (GS->Phase)
	{
	case EFNMatchPhase::WaitingForPlayers:
		Z = FNLoc(TEXT("WAITING FOR PLAYERS"), TEXT("VENTER PÅ SPILLERE"));
		T = FString::Printf(TEXT("%d / %d"), GS->PlayerArray.Num(), GS->MinPlayersToStart);
		break;
	case EFNMatchPhase::Countdown:
		Z = FNLoc(TEXT("MATCH STARTING"), TEXT("KAMPEN STARTER"));
		T = Clock(GS->GetPhaseSecondsLeft()); TC = Accent;
		break;
	case EFNMatchPhase::InProgress:
	{
		const FString Respawn = GS->IsRespawnActive() ? FString::Printf(TEXT("   ·   %s %d"), *FNLoc(TEXT("RESPAWN UNTIL ZONE"), TEXT("GJENOPPSTAND TIL SONE")), GS->RespawnCutoffPhase + 1) : FString();
		// "ZONE 1/0" while the zone phases are not set up yet reads like a bug.
		const FString ZoneNum = GS->ZoneNumPhases > 0
			? FString::Printf(TEXT(" %d/%d"), GS->ZonePhaseIndex + 1, GS->ZoneNumPhases) : FString();
		if (!GS->IsNextZoneRevealed())
		{
			Z = FString::Printf(TEXT("%s%s"), *FNLoc(TEXT("STORM FORMS IN"), TEXT("STORMEN KOMMER OM")), *Respawn);
			T = Clock(GS->ZoneRevealTime - GS->GetServerWorldTimeSeconds());
		}
		else if (GS->IsZoneShrinking())
		{
			Z = FString::Printf(TEXT("%s%s  ·  %s%s"), *FNLoc(TEXT("ZONE"), TEXT("SONE")), *ZoneNum, *FNLoc(TEXT("STORM CLOSING"), TEXT("STORMEN KRYMPER")), *Respawn);
			T = Clock(GS->ZoneShrinkEndTime - GS->GetServerWorldTimeSeconds()); TC = Danger;
		}
		else if (GS->GetSecondsUntilShrink() > 0.f)
		{
			Z = FString::Printf(TEXT("%s%s  ·  %s%s"), *FNLoc(TEXT("ZONE"), TEXT("SONE")), *ZoneNum, *FNLoc(TEXT("SAFE ZONE REVEALED  ·  STORM CLOSING IN"), TEXT("TRYGG SONE VIST  ·  STORMEN KRYMPER OM")), *Respawn);
			T = Clock(GS->GetSecondsUntilShrink());
		}
		else
		{
			Z = FNLoc(TEXT("FINAL ZONE"), TEXT("SISTE SONE")); T = TEXT("--:--");
		}
		break;
	}
	case EFNMatchPhase::Ended:
		Z = FNLoc(TEXT("MATCH OVER"), TEXT("KAMPEN ER OVER"));
		T = Clock(GS->GetPhaseSecondsLeft());
		break;
	}
	ZoneText->SetText(FText::FromString(Z));
	ZoneTimer->SetText(FText::FromString(T));
	ZoneTimer->SetColorAndOpacity(FSlateColor(TC));
}

void UFNHudWidget::UpdatePlayer()
{
	const AFNCharacter* Char = Cast<AFNCharacter>(GetOwningPlayerPawn());
	const AFNPlayerState* PS = GetOwningPlayerState<AFNPlayerState>();
	const bool bAlive = Char && !Char->IsDead();
	const ESlateVisibility Vis = bAlive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	VitalsRoot->SetVisibility(Vis);
	WeaponRoot->SetVisibility(Vis);

	if (!bAlive)
	{
		PromptPanel->SetVisibility(ESlateVisibility::Collapsed);
		ActionPanel->SetVisibility(ESlateVisibility::Collapsed);
		WarningText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	NameText->SetText(FText::FromString(PS ? PS->GetPlayerName().ToUpper() : FString()));
	const UFNHealthComponent* H = Char->Health;
	const UFNInventoryComponent* Inv = Char->Inventory;
	const float HP = H->Health / FMath::Max(1.f, H->MaxHealth);
	HealthBar->SetPercent(HP);
	HealthBar->SetFillColorAndOpacity(HP < .3f ? Danger : Bone);
	HealthText->SetText(FText::AsNumber(FMath::CeilToInt(H->Health)));
	for (int32 i = 0; i < ShieldSegments.Num(); ++i)
	{
		const float SegMax = FMath::Max(1.f, H->MaxShield) / ShieldSegments.Num();
		ShieldSegments[i]->SetPercent(FMath::Clamp((H->Shield - SegMax * i) / SegMax, 0.f, 1.f));
	}
	MedText->SetText(FText::FromString(FString::Printf(TEXT("[%s]  + %d"), *HintKey(TEXT("Medkit"), TEXT("3")), Inv->Meds)));
	CellText->SetText(FText::FromString(FString::Printf(TEXT("[%s]  ◆ %d"), *HintKey(TEXT("Shield"), TEXT("4")), Inv->ShieldCells)));

	const FFNWeaponDef* Def = Inv->GetActiveWeaponDef();
	WeaponName->SetText(FText::FromString(Def ? Def->DisplayName.ToString().ToUpper() : FNLoc(TEXT("UNARMED"), TEXT("UBEVÆPNET"))));
	WeaponName->SetColorAndOpacity(FSlateColor(Def ? FNRarity::Color(Inv->GetActiveRarity()) : FLinearColor::White));
	MagText->SetText(Def ? FText::AsNumber(Inv->GetActiveMag()) : FText::FromString(TEXT("-")));
	MagText->SetColorAndOpacity(FSlateColor(Def && Inv->GetActiveMag() == 0 ? Danger : FLinearColor::White));
	ReserveText->SetText(Def ? FText::FromString(FString::Printf(TEXT("/ %d"), Inv->GetAmmo(Def->AmmoType))) : FText::GetEmpty());
	for (int32 i = 0; i < 2 && i < Inv->Slots.Num(); ++i)
	{
		const FName Id = Inv->Slots[i].WeaponId;
		if (Id != ShownCardIds[i])
		{
			ShownCardIds[i] = Id;
			if (UTexture2D* Icon = Id.IsNone() ? nullptr : WeaponIcon(Id))
			{
				CardImages[i]->SetBrushFromTexture(Icon, false);
				CardImages[i]->SetDesiredSizeOverride(FVector2D(112.f, 56.f));
				CardImages[i]->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			else
			{
				CardImages[i]->SetVisibility(ESlateVisibility::Hidden);
			}
		}
		CardPanels[i]->SetBrushColor(i == Inv->ActiveSlot ? FLinearColor(Accent.R * .35f, Accent.G * .35f, Accent.B * .35f, .85f) : Panel);
		const FFNWeaponDef* D = FNWeapons::Find(Id);
		CardLabels[i]->SetText(FText::FromString(D ? D->DisplayName.ToString().ToUpper() : FNLoc(TEXT("EMPTY"), TEXT("TOM"))));
		CardLabels[i]->SetColorAndOpacity(FSlateColor(D ? FNRarity::Color(Inv->Slots[i].Rarity) : FLinearColor::White));
		CardImages[i]->SetRenderOpacity(i == Inv->ActiveSlot ? 1.f : .65f);
	}
	// Weapon slot numbers follow rebinding too.
	for (int32 i = 0; i < CardKeys.Num(); ++i)
	{
		const FString KeyLabel = HintKey(i == 0 ? TEXT("Weapon1") : TEXT("Weapon2"), i == 0 ? TEXT("1") : TEXT("2"));
		if (CardKeys[i]->GetText().ToString() != KeyLabel)
		{
			CardKeys[i]->SetText(FText::FromString(KeyLabel));
		}
	}

	// Reticle per weapon type, scaled with spread.
	const FName Wid = Def ? Def->Id : NAME_None;
	if (Wid != ShownReticleWeapon)
	{
		ShownReticleWeapon = Wid;
		const TCHAR* R = TEXT("/Game/UI/Hud/Art/MI_UI_Reticles_CrossHair_Rifle.MI_UI_Reticles_CrossHair_Rifle");
		if (Wid == TEXT("Pistol") || Wid == TEXT("SMG")) R = TEXT("/Game/UI/Hud/Art/MI_UI_Reticles_CrossHair_Pistol.MI_UI_Reticles_CrossHair_Pistol");
		if (Wid == TEXT("Shotgun")) R = TEXT("/Game/UI/Hud/Art/MI_UI_Reticles_CrossHair_Shotgun.MI_UI_Reticles_CrossHair_Shotgun");
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, R))
		{
			ReticleMID = UMaterialInstanceDynamic::Create(M, this);
			Reticle->SetBrushFromMaterial(ReticleMID);
		}
	}
	const float Size = 44.f + Char->GetCurrentSpread() * 14.f;
	if (UCanvasPanelSlot* RS = Cast<UCanvasPanelSlot>(Reticle->Slot))
	{
		RS->SetSize(FVector2D(Size, Size));
	}

	const AFNBRPlayerController* RadioPC = Cast<AFNBRPlayerController>(GetOwningPlayer());
	if (RadioPC && RadioPC->IsRadioPanelOpen())
	{
		PromptPanel->SetVisibility(ESlateVisibility::Collapsed);   // the panel is the prompt now
	}
	else if (const AFNRadioTransmitter* Radio = Char->GetFocusedRadio())
	{
		PromptText->SetText(FText::FromString(FString::Printf(TEXT("[%s]  %s  ·  %s"), *HintKey(TEXT("Interact"), TEXT("E")),
			*FNLoc(TEXT("USE RADIO"), TEXT("BRUK RADIO")), *Radio->GetDisplayName())));
		PromptText->SetColorAndOpacity(FSlateColor(FLinearColor(0.45f, 0.95f, 0.5f)));
		PromptPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else if (Char->GetFocusedChest())
	{
		PromptText->SetText(FText::FromString(FString::Printf(TEXT("[%s]  %s"), *HintKey(TEXT("Interact"), TEXT("E")), *FNLoc(TEXT("OPEN CHEST"), TEXT("ÅPNE KISTE")))));
		PromptText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.78f, 0.35f)));
		PromptPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else if (const AFNPickup* Pickup = Char->GetFocusedPickup())
	{
		PromptText->SetText(FText::FromString(FString::Printf(TEXT("[%s]  %s  %s"), *HintKey(TEXT("Interact"), TEXT("E")), *FNLoc(TEXT("PICK UP"), TEXT("PLUKK OPP")), *Pickup->Data.GetLabel())));
		PromptText->SetColorAndOpacity(FSlateColor(Pickup->Data.Type == EFNItemType::Weapon ? FNRarity::Color(Pickup->Data.Rarity) : FLinearColor::White));
		PromptPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		PromptPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	if (Inv->Action != EFNInventoryAction::None && Inv->ActionDuration > 0.f && GS)
	{
		const float Left = FMath::Clamp((Inv->ActionEndServerTime - GS->GetServerWorldTimeSeconds()) / Inv->ActionDuration, 0.f, 1.f);
		ActionText->SetText(FText::FromString(Inv->Action == EFNInventoryAction::Reloading ? FNLoc(TEXT("RELOADING"), TEXT("LADER"))
			: (Inv->Action == EFNInventoryAction::UsingMed ? FNLoc(TEXT("USING MEDKIT"), TEXT("BRUKER MEDKIT")) : FNLoc(TEXT("CHARGING SHIELD"), TEXT("LADER SKJOLD")))));
		ActionBar->SetPercent(1.f - Left);
		ActionPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		ActionPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	FString Warn;
	if (Char->IsHeadUnderWater())
	{
		Warn = FNLoc(TEXT("DROWNING - GET OUT OF THE WATER"), TEXT("DU DRUKNER - KOM DEG PÅ LAND"));
	}
	else if (GS && GS->Phase == EFNMatchPhase::InProgress && !GS->IsInsideZone(Char->GetActorLocation()))
	{
		const float Dist = FMath::Max(0.f, FVector::Dist2D(GS->GetZoneCenter(), Char->GetActorLocation()) - GS->GetZoneRadius()) / 100.f;
		Warn = FString::Printf(TEXT("%s  ·  %.0f m"), *FNLoc(TEXT("OUTSIDE THE ZONE"), TEXT("UTENFOR SONEN")), Dist);
	}
	WarningText->SetText(FText::FromString(Warn));
	WarningText->SetVisibility(Warn.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UFNHudWidget::UpdateKillFeed()
{
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	if (!GS)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	int32 Visible = 0;
	for (const FFNKillFeedEntry& E : GS->KillFeed)
	{
		Visible += Now - E.LocalTime < 8.f ? 1 : 0;
	}
	const int32 Num = GS->KillFeed.Num();
	const float Newest = Num > 0 ? GS->KillFeed.Last().LocalTime : -1.f;
	if (Visible == ShownFeedCount && Num == ShownFeedNum && Newest == ShownFeedNewest)
	{
		return;
	}
	ShownFeedCount = Visible;
	ShownFeedNum = Num;
	ShownFeedNewest = Newest;
	FeedBox->ClearChildren();
	const APlayerState* Mine = GetOwningPlayerState();
	int32 Shown = 0;
	for (int32 i = GS->KillFeed.Num() - 1; i >= 0 && Shown < 5; --i)
	{
		const FFNKillFeedEntry& E = GS->KillFeed[i];
		if (Now - E.LocalTime >= 8.f)
		{
			break;
		}
		UBorder* Row = MakePanel(FString::Printf(TEXT("FeedRow%d_%d"), i, FMath::Rand()), Panel, FMargin(10, 3, 10, 4));
		UHorizontalBox* HB = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("FeedHB%d_%d"), i, FMath::Rand()));
		Row->SetContent(HB);
		const bool bMine = Mine && (E.Killer == Mine->GetPlayerName() || E.Victim == Mine->GetPlayerName());
		auto Name = [&](const FString& S, const FLinearColor& C)
		{
			UTextBlock* T = MakeText(FString::Printf(TEXT("FeedT%d_%d"), i, FMath::Rand()), 12, C);
			T->SetText(FText::FromString(S));
			HB->AddChildToHorizontalBox(T)->SetVerticalAlignment(VAlign_Center);
		};
		if (!E.Killer.IsEmpty())
		{
			Name(E.Killer, bMine ? Accent : Bone);
		}
		const TCHAR* Icon = TEXT("/Game/UI/Hud/Art/MI_UI_Icon_ElimFeed_SelfElimination.MI_UI_Icon_ElimFeed_SelfElimination");
		if (!E.Killer.IsEmpty())
		{
			Icon = E.WeaponId == TEXT("Shotgun") ? TEXT("/Game/UI/Hud/Art/MI_UI_Icon_ElimFeed_Shotgun.MI_UI_Icon_ElimFeed_Shotgun")
				: ((E.WeaponId == TEXT("Pistol") || E.WeaponId == TEXT("SMG")) ? TEXT("/Game/UI/Hud/Art/MI_UI_Icon_ElimFeed_Pistol.MI_UI_Icon_ElimFeed_Pistol")
				: TEXT("/Game/UI/Hud/Art/MI_UI_Icon_ElimFeed_Rifle.MI_UI_Icon_ElimFeed_Rifle"));
		}
		UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("FeedIcon%d_%d"), i, FMath::Rand()));
		if (UTexture2D* Tex = E.Killer.IsEmpty() ? nullptr : WeaponIcon(E.WeaponId))
		{
			Img->SetBrushFromTexture(Tex, false);
		}
		else
		{
			Img->SetVisibility(ESlateVisibility::Collapsed);
		}
		Img->SetColorAndOpacity(Bone);
		UHorizontalBoxSlot* IS = HB->AddChildToHorizontalBox(Sized(Img, 46.f, 18.f));
		IS->SetPadding(FMargin(6, 0, 6, 0)); IS->SetVerticalAlignment(VAlign_Center);
		if (E.bHeadshot)
		{
			Name(TEXT("✛ "), Accent);
		}
		FString Victim = E.Victim;
		if (E.WeaponId == TEXT("Zone")) Victim += FNLoc(TEXT("  (zone)"), TEXT("  (sonen)"));
		if (E.WeaponId == TEXT("Water")) Victim += FNLoc(TEXT("  (drowned)"), TEXT("  (druknet)"));
		if (E.WeaponId == TEXT("Left")) Victim += FNLoc(TEXT("  left"), TEXT("  forlot"));
		Name(Victim, bMine ? Accent : Muted);
		UVerticalBoxSlot* S = FeedBox->AddChildToVerticalBox(Row);
		S->SetHorizontalAlignment(HAlign_Right);
		S->SetPadding(FMargin(0, 0, 0, 4));
		++Shown;
	}
}

void UFNHudWidget::UpdateCenter()
{
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	APlayerController* PC = GetOwningPlayer();
	const AFNPlayerState* PS = GetOwningPlayerState<AFNPlayerState>();
	const AFNBRPlayerController* BRPC = Cast<AFNBRPlayerController>(PC);
	if (!GS || !PC)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (BRPC)
	{
		const float Age = Now - BRPC->LastHitTime;

		if (HitMID)
		{
			HitMID->SetVectorParameterValue(TEXT("Inner_RGBA"), BRPC->bLastHitHead ? Accent : FLinearColor::White);
		}
	}

	if (GS->Phase == EFNMatchPhase::Countdown)
	{
		const int32 Sec = FMath::CeilToInt(GS->GetPhaseSecondsLeft());
		BigText->SetText(FText::AsNumber(Sec));
		SubText->SetText(FText::FromString(FNLoc(TEXT("Get ready - everyone starts empty-handed"), TEXT("Gjør deg klar - alle starter med tomme hender"))));
		BigText->SetVisibility(ESlateVisibility::HitTestInvisible);
		SubText->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (Sec != LastCountdownSecond && Sec <= 5 && Sec > 0)
		{
			FNAudio::Stinger(GetWorld(), FNAudio::EStinger::CountdownTick);
		}
		LastCountdownSecond = Sec;
	}
	else if (GS->Phase == EFNMatchPhase::WaitingForPlayers)
	{
		BigText->SetVisibility(ESlateVisibility::Collapsed);
		SubText->SetText(FText::FromString(FString::Printf(TEXT("%s (%d / %d)  ·  %s"), *FNLoc(TEXT("Waiting for players"), TEXT("Venter på spillere")),
			GS->PlayerArray.Num(), GS->MinPlayersToStart, *FNLoc(TEXT("no damage in the lobby"), TEXT("ingen skade i venterommet")))));
		SubText->SetVisibility(ESlateVisibility::Collapsed);   // the lobby panel shows this now
		LastCountdownSecond = -1;
	}
	else if (const AFNCharacter* DropChar = Cast<AFNCharacter>(PC->GetPawn()); DropChar && DropChar->bDeploying && GS->Phase == EFNMatchPhase::InProgress)
	{
		// Sky drop: altitude and how to steer.
		FHitResult Ground;
		FCollisionQueryParams GQ(SCENE_QUERY_STAT(FNDropAlt), false, DropChar);
		const FVector From = DropChar->GetActorLocation();
		const float Alt = GetWorld()->LineTraceSingleByChannel(Ground, From, From - FVector(0, 0, 50000.f), ECC_Visibility, GQ) ? Ground.Distance / 100.f : From.Z / 100.f;
		BigText->SetText(FText::FromString(FString::Printf(TEXT("%.0f m"), Alt)));
		SubText->SetText(FText::FromString(FNLoc(TEXT("DROPPING IN  -  steer with WASD and land where you want"), TEXT("HOPPER UT  -  styr med WASD og land der du vil"))));
		BigText->SetVisibility(ESlateVisibility::HitTestInvisible);
		SubText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		BigText->SetVisibility(ESlateVisibility::Collapsed);
		SubText->SetVisibility(ESlateVisibility::Collapsed);
	}

	const bool bSpectating = !PC->GetPawn() && GS->Phase == EFNMatchPhase::InProgress && !bEndOpen;
	SpectatePanel->SetVisibility(bSpectating ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bSpectating)
	{
		const APawn* Target = Cast<APawn>(PC->GetViewTarget());
		const APlayerState* TPS = Target ? Target->GetPlayerState() : nullptr;
		if (PS && PS->RespawnAtServerTime > 0.f)
		{
			SpectateTitle->SetText(FText::FromString(FString::Printf(TEXT("%s  %d"), *FNLoc(TEXT("RESPAWNING IN"), TEXT("TILBAKE OM")),
				FMath::Max(0, FMath::CeilToInt(PS->RespawnAtServerTime - GS->GetServerWorldTimeSeconds())))));
		}
		else
		{
			SpectateTitle->SetText(FText::FromString(TPS ? FString::Printf(TEXT("%s  %s"), *FNLoc(TEXT("SPECTATING"), TEXT("SER PÅ")), *TPS->GetPlayerName().ToUpper())
				: FNLoc(TEXT("SPECTATING"), TEXT("SER PÅ"))));
		}
		SpectateSub->SetText(FText::FromString(FNLoc(TEXT("LMB / RMB: switch player   ·   F8 feedback   ·   F9 Discord"), TEXT("Venstre/høyre klikk: bytt spiller   ·   F8 tilbakemelding   ·   F9 Discord"))));
	}
}

void UFNHudWidget::UpdateEndScreen()
{
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	const AFNPlayerState* PS = GetOwningPlayerState<AFNPlayerState>();
	APlayerController* PC = GetOwningPlayer();
	if (!GS || !PC)
	{
		return;
	}
	// Shown when you are out for good mid-match, and for everyone when the match ends.
	const bool bOut = GS->Phase == EFNMatchPhase::InProgress && PS && !PS->bAlive && PS->Placement > 0;
	const bool bEnded = GS->Phase == EFNMatchPhase::Ended;
	const int32 Key = GS->MatchNumber * 10 + (bEnded ? 2 : (bOut ? 1 : 0));
	if (Key != EndForKey)
	{
		EndForKey = Key;
		bEndDismissed = false;
		if (!bEnded)
		{
			LocalPostMatchChoice = 0;
		}
	}
	const bool bShow = (bOut || bEnded) && !bEndDismissed;
	if (bShow != bEndOpen)
	{
		bEndOpen = bShow;
		EndOverlay->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		// The pause menu owns the input mode while it is open; it puts this screen's mode back when it closes.
		const AFNBRPlayerController* BRPC = Cast<AFNBRPlayerController>(PC);
		if (bShow)
		{
			const bool bWonNow = PS && PS->Placement == 1 && bEnded;
			FNAudio::Stinger(GetWorld(), bWonNow ? FNAudio::EStinger::Victory : FNAudio::EStinger::Defeat);
		}
		if (!BRPC || !BRPC->IsPauseMenuOpen())
		{
			PC->SetShowMouseCursor(bShow);
			if (bShow)
			{
				FInputModeGameAndUI Mode;
				Mode.SetHideCursorDuringCapture(false);
				Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
				PC->SetInputMode(Mode);
			}
			else
			{
				PC->SetInputMode(FInputModeGameOnly());
			}
		}
	}
	if (!bShow)
	{
		return;
	}
	const bool bWon = PS && PS->Placement == 1 && bEnded;
	EndTitle->SetText(FText::FromString(bWon ? FNLoc(TEXT("VICTORY"), TEXT("SEIER")) : (bOut && !bEnded ? FNLoc(TEXT("ELIMINATED"), TEXT("ELIMINERT")) : FNLoc(TEXT("MATCH OVER"), TEXT("KAMPEN ER OVER")))));
	EndTitle->SetColorAndOpacity(FSlateColor(bWon ? Accent : (bOut && !bEnded ? Danger : Bone)));
	const int32 Total = GS->PlayerArray.Num();
	FString Place = PS && PS->Placement > 0 ? FString::Printf(TEXT("#%d  /  %d"), PS->Placement, Total) : FString();
	if (bEnded && !bWon && !GS->WinnerName.IsEmpty())
	{
		Place += FString::Printf(TEXT("    ·    %s %s"), *FNLoc(TEXT("WINNER"), TEXT("VINNER")), *GS->WinnerName.ToUpper());
	}
	EndPlace->SetText(FText::FromString(Place));
	FString Stats = PS ? FString::Printf(TEXT("%s %d    ·    %s %d"), *FNLoc(TEXT("KILLS"), TEXT("KILLS")), PS->Kills, *FNLoc(TEXT("DAMAGE"), TEXT("SKADE")), PS->DamageDealt) : FString();
	if (PS && !PS->KilledBy.IsEmpty() && !bWon)
	{
		Stats += FString::Printf(TEXT("    ·    %s %s"), *FNLoc(TEXT("ELIMINATED BY"), TEXT("DREPT AV")), *PS->KilledBy);
	}
	EndStats->SetText(FText::FromString(Stats));
	EndTimer->SetText(FText::FromString(bEnded ? FString::Printf(TEXT("%s %d s"), *FNLoc(TEXT("Next match lobby in"), TEXT("Tilbake til venterommet om")), FMath::CeilToInt(GS->GetPhaseSecondsLeft()))
		: FNLoc(TEXT("You can keep watching the match."), TEXT("Du kan fortsette å se på kampen."))));
	SpectateButton->SetVisibility(bOut && !bEnded ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	// PLAY AGAIN / RETURN TO LOBBY. Eliminated mid-match: PLAY AGAIN queues you (ready in the next lobby).
	const uint8 Choice = PS && PS->PostMatchChoice != 0 ? PS->PostMatchChoice : LocalPostMatchChoice;
	ReturnLobbyButton->SetVisibility(bEnded ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (PlayAgainLabel)
	{
		PlayAgainLabel->SetText(FText::FromString(Choice == 1 ? FNLoc(TEXT("PLAY AGAIN  -  READY"), TEXT("SPILL IGJEN  -  KLAR")) : FNLoc(TEXT("PLAY AGAIN"), TEXT("SPILL IGJEN"))));
	}
	PlayAgainButton->SetBackgroundColor(Choice == 1 ? FLinearColor(.14f, .52f, .24f, 1.f) : FLinearColor(.86f, .42f, .06f, 1.f));
	ReturnLobbyButton->SetBackgroundColor(Choice == 2 ? FLinearColor(.3f, .34f, .4f, 1.f) : FLinearColor(.16f, .18f, .2f, 1.f));
	if (bEnded)
	{
		const int32 Left = FMath::CeilToInt(GS->GetPhaseSecondsLeft());
		EndTimer->SetText(FText::FromString(Choice == 0
			? FString::Printf(TEXT("%s %d s"), *FNLoc(TEXT("Back to the lobby in"), TEXT("Tilbake til lobbyen om")), Left)
			: FString::Printf(TEXT("%s  -  %s %d s"), *FNLoc(TEXT("Waiting for the others"), TEXT("Venter på de andre")), *FNLoc(TEXT("lobby in"), TEXT("lobby om")), Left)));
	}

	// Scoreboard: everyone by placement (still alive mid-match = no placement yet), then kills.
	struct FLine { FString Name; int32 Place; int32 Kills; int32 Damage; bool bMe; };
	TArray<FLine> Lines;
	for (const APlayerState* P : GS->PlayerArray)
	{
		if (const AFNPlayerState* FP = Cast<AFNPlayerState>(P))
		{
			Lines.Add({ FP->GetPlayerName(), FP->Placement, FP->Kills, FP->DamageDealt, FP == PS });
		}
	}
	Lines.Sort([](const FLine& A, const FLine& B)
	{
		const int32 PA = A.Place > 0 ? A.Place : 0, PB = B.Place > 0 ? B.Place : 0;
		if (PA != PB) { return PA == 0 ? true : (PB == 0 ? false : PA < PB); }
		return A.Kills > B.Kills;
	});
	FString Board;
	const int32 Shown = FMath::Min(Lines.Num(), 6);
	for (int32 i = 0; i < Shown; ++i)
	{
		const FLine& L = Lines[i];
		const FString PlaceStr = L.Place > 0 ? FString::Printf(TEXT("#%d"), L.Place) : FNLoc(TEXT("ALIVE"), TEXT("I LIVE"));
		Board += FString::Printf(TEXT("%s%s%s   %s   %d kills  -  %d %s%s"), i ? TEXT("\n") : TEXT(""), L.bMe ? TEXT("> ") : TEXT(""),
			*PlaceStr, *L.Name.Left(20), L.Kills, L.Damage, *FNLoc(TEXT("dmg"), TEXT("skade")), L.bMe ? TEXT(" <") : TEXT(""));
	}
	EndBoard->SetText(FText::FromString(Board));
	EndBoard->SetVisibility(Lines.Num() > 1 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UFNHudWidget::OnPlayAgainClicked()
{
	FNAudio::UIClick(GetWorld(), true);
	LocalPostMatchChoice = 1;
	if (AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(GetOwningPlayer()))
	{
		PC->ServerSetPostMatchChoice(1);
	}
}

void UFNHudWidget::OnReturnLobbyClicked()
{
	FNAudio::UIClick(GetWorld(), true);
	LocalPostMatchChoice = 2;
	if (AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(GetOwningPlayer()))
	{
		PC->ServerSetPostMatchChoice(2);
	}
}

void UFNHudWidget::OnSpectateClicked()
{
	FNAudio::UIClick(GetWorld(), false);
	bEndDismissed = true;
}

void UFNHudWidget::OnDiscordClicked()
{
	FNAudio::UIClick(GetWorld(), true);
	FPlatformProcess::LaunchURL(AFNBRPlayerController::DiscordUrl, nullptr, nullptr);
}

void UFNHudWidget::OnFeedbackClicked()
{
	FNAudio::UIClick(GetWorld(), true);
	if (AFNPlaytestPlayerController* PC = Cast<AFNPlaytestPlayerController>(GetOwningPlayer()))
	{
		PC->TogglePlaytestPanel();
	}
}

// ---------------------------------------------------------------- painting

int32 UFNHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	PaintScreenEffects(AllottedGeometry, OutDrawElements, LayerId);
	PaintCompass(AllottedGeometry, OutDrawElements, LayerId);
	PaintMinimap(AllottedGeometry, OutDrawElements, LayerId);
	PaintDamageIndicator(AllottedGeometry, OutDrawElements, LayerId);
	PaintDamageNumbers(AllottedGeometry, OutDrawElements, LayerId);
	PaintKillConfirm(AllottedGeometry, OutDrawElements, LayerId);
	PaintRadio(AllottedGeometry, OutDrawElements, LayerId);
	const AFNBRPlayerController* PausePC = Cast<AFNBRPlayerController>(GetOwningPlayer());
	if (!PausePC || !PausePC->IsPauseMenuOpen())
	{
		PaintReticle(AllottedGeometry, OutDrawElements, LayerId);
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 3, InWidgetStyle, bParentEnabled);
}

static void Box(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer, const FSlateBrush& Brush, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Tint)
{
	FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Pos))), &Brush, ESlateDrawEffect::None, Tint);
}

static void Text(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer, const FString& S, const FSlateFontInfo& F, const FVector2D& Pos, const FLinearColor& C)
{
	FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(FVector2f(200.f, 30.f), FSlateLayoutTransform(FVector2f(Pos))), S, F, ESlateDrawEffect::None, C);
}

static void Lines(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer, const TArray<FVector2f>& P, const FLinearColor& C, float Thick)
{
	FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), P, ESlateDrawEffect::None, C, true, Thick);
}

void UFNHudWidget::PaintCompass(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const
{
	const APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}
	const FVector2D Size = G.GetLocalSize();
	const float W = 560.f, H = 40.f, X0 = Size.X * .5f - W * .5f, Y0 = 14.f;
	Box(G, Out, Layer, WhiteBrush, FVector2D(X0, Y0), FVector2D(W, H), Panel);
	// World: X is north, Y is east, so yaw 0 = north and yaw 90 = east.
	float Yaw = PC->GetControlRotation().Yaw;
	if (const APawn* V = Cast<APawn>(PC->GetViewTarget()))
	{
		if (!PC->GetPawn())
		{
			Yaw = V->GetActorRotation().Yaw;
		}
	}
	Yaw = FRotator::ClampAxis(Yaw);
	const float PxPerDeg = W / 180.f;
	const FSlateFontInfo Big = Font(13, true), Small = Font(9, false);
	for (int32 D = -90; D <= 450; D += 5)
	{
		float Delta = FRotator::NormalizeAxis(float(D) - Yaw);
		if (FMath::Abs(Delta) > 88.f || D < 0 || D >= 360)
		{
			continue;
		}
		const float X = Size.X * .5f + Delta * PxPerDeg;
		const bool bMajor = D % 45 == 0, bMid = D % 15 == 0;
		const float Fade = 1.f - FMath::Abs(Delta) / 90.f;
		const FLinearColor C(1.f, 1.f, 1.f, .25f + .75f * Fade);
		Lines(G, Out, Layer + 1, { FVector2f(X, Y0 + H - (bMajor ? 14.f : (bMid ? 9.f : 5.f))), FVector2f(X, Y0 + H - 2.f) }, C, bMajor ? 2.f : 1.f);
		if (bMajor)
		{
			static const TCHAR* Names[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
			const FString L = Names[(D / 45) % 8];
			Text(G, Out, Layer + 1, L, Big, FVector2D(X - (L.Len() > 1 ? 9.f : 5.f), Y0 + 2.f), D == 0 ? FLinearColor(Accent.R, Accent.G, Accent.B, C.A) : C);
		}
		else if (bMid)
		{
			const FString L = FString::FromInt(D);
			Text(G, Out, Layer + 1, L, Small, FVector2D(X - L.Len() * 3.f, Y0 + 5.f), FLinearColor(1, 1, 1, .5f * C.A));
		}
	}
	// Centre marker and heading.
	Lines(G, Out, Layer + 2, { FVector2f(Size.X * .5f - 6.f, Y0 + H + 6.f), FVector2f(Size.X * .5f, Y0 + H), FVector2f(Size.X * .5f + 6.f, Y0 + H + 6.f) }, Accent, 2.f);
}

void UFNHudWidget::PaintMinimap(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const
{
	const FVector2D Size = G.GetLocalSize();
	const AFNBRPlayerController* BPC = Cast<AFNBRPlayerController>(GetOwningPlayer());
	if (BPC && BPC->bBigMapOpen && !bEndOpen)
	{
		// Big map: centred, 80 % of the screen height, with readable POI names.
		const float Big = FMath::Min(Size.Y * .8f, Size.X * .8f);
		Box(G, Out, Layer, WhiteBrush, FVector2D(0, 0), Size, FLinearColor(0.f, 0.f, 0.f, .45f));
		PaintMap(G, Out, Layer + 1, FVector2D((Size.X - Big) * .5f, (Size.Y - Big) * .5f), Big, true);
		return;
	}
	PaintMap(G, Out, Layer, FVector2D(Size.X - 24.f - MinimapSize, 24.f), MinimapSize, false);
}

void UFNHudWidget::PaintMap(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer, const FVector2D& P0, float M, bool bLabels) const
{
	const APlayerController* PC = GetOwningPlayer();
	const AFNGameState* GS = GetWorld() ? GetWorld()->GetGameState<AFNGameState>() : nullptr;
	if (!PC || !MinimapTexture)
	{
		return;
	}
	Box(G, Out, Layer, WhiteBrush, P0 - FVector2D(3, 3), FVector2D(M + 6, M + 6), PanelStrong);
	Box(G, Out, Layer + 1, MinimapBrush, P0, FVector2D(M, M), FLinearColor::White);
	// Map covers world X/Y -40000..40000 cm. North (+X) is up, east (+Y) is right.
	auto ToMap = [&](const FVector& W) { return FVector2f(P0.X + (W.Y + 40000.f) / 80000.f * M, P0.Y + (40000.f - W.X) / 80000.f * M); };
	auto Circle = [&](const FVector& C, float R, const FLinearColor& Col, float Thick)
	{
		// Only the part of the ring that is on the map is drawn; points outside are dropped and the
		// polyline is broken there, so a ring bigger than the map shows arcs instead of hugging the border.
		TArray<FVector2f> Pts;
		for (int32 k = 0; k <= 48; ++k)
		{
			const float A = 2.f * PI * k / 48.f;
			const FVector2f P = ToMap(C + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0.f));
			const bool bInside = P.X >= float(P0.X) && P.X <= float(P0.X + M) && P.Y >= float(P0.Y) && P.Y <= float(P0.Y + M);
			if (!bInside)
			{
				if (Pts.Num() > 1) { Lines(G, Out, Layer + 2, Pts, Col, Thick); }
				Pts.Reset();
				continue;
			}
			Pts.Add(P);
		}
		if (Pts.Num() > 1) { Lines(G, Out, Layer + 2, Pts, Col, Thick); }
	};
	if (GS && GS->bZoneActive)
	{
		Circle(GS->GetZoneCenter(), GS->GetZoneRadius(), FLinearColor(1.f, .35f, .25f, .95f), 2.f);
		if (GS->IsNextZoneRevealed())
		{
			Circle(GS->ZoneEndCenter, GS->ZoneEndRadius, FLinearColor(1.f, 1.f, 1.f, .8f), 1.f);
		}
	}
	// Radio signal tracking: where recent transmissions probably came from (The Last Transmission).
	if (GS)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		const float Show = GetDefault<AFNRadioTransmitter>()->TraceShowSeconds;
		for (const FFNRadioEntry& E : GS->RadioLog)
		{
			const float Age = Now - E.LocalTime;
			if (Age < 0.f || Age > Show || E.TraceRadius <= 0.f)
			{
				continue;
			}
			const float A = FMath::Clamp((Show - Age) / 8.f, 0.f, 1.f) * (0.65f + 0.35f * FMath::Abs(FMath::Sin(Age * 3.f)));
			const FLinearColor Sig(0.35f, 1.f, 0.45f, 0.9f * A);
			Circle(E.TraceCenter, E.TraceRadius, Sig, 2.f);
			const FVector2f C = ToMap(E.TraceCenter);
			Lines(G, Out, Layer + 3, { C + FVector2f(-4, 0), C + FVector2f(4, 0) }, Sig, 2.f);
			Lines(G, Out, Layer + 3, { C + FVector2f(0, -4), C + FVector2f(0, 4) }, Sig, 2.f);
			if (bLabels)
			{
				const FSlateFontInfo SF = Font(11, true);
				FSlateDrawElement::MakeText(Out, Layer + 4, G.ToPaintGeometry(FVector2f(120.f, 16.f), FSlateLayoutTransform(C + FVector2f(6.f, 4.f))),
					FNLoc(TEXT("SIGNAL"), TEXT("SIGNAL")), SF, ESlateDrawEffect::None, Sig);
			}
		}
	}
	if (const AActor* Who = PC->GetPawn())
	{
		// Outside the storm: a line from the player to the nearest edge of the safe area (genre standard).
		if (GS && GS->bZoneActive && GS->IsNextZoneRevealed() && !GS->IsInsideZone(Who->GetActorLocation()))
		{
			const FVector P = Who->GetActorLocation();
			const FVector C = GS->GetZoneCenter();
			FVector D = P - C; D.Z = 0.f;
			const FVector Edge = C + D.GetSafeNormal() * GS->GetZoneRadius() * 0.97f;
			Lines(G, Out, Layer + 3, { ToMap(P), ToMap(Edge) }, FLinearColor(1.f, 1.f, 1.f, .9f), 2.f);
		}
	}
	const AActor* Me = PC->GetPawn() ? PC->GetPawn() : PC->GetViewTarget();
	if (Me)
	{
		const FVector2f C = ToMap(Me->GetActorLocation());
		const float Yaw = FMath::DegreesToRadians(PC->GetPawn() ? PC->GetControlRotation().Yaw : Me->GetActorRotation().Yaw);
		// Arrow: forward on the map is up for yaw 0 (north) and right for yaw 90 (east).
		const FVector2f F(FMath::Sin(Yaw), -FMath::Cos(Yaw)), R(-F.Y, F.X);
		Lines(G, Out, Layer + 3, { C + F * 8.f, C - F * 5.f + R * 5.f, C - F * 2.f, C - F * 5.f - R * 5.f, C + F * 8.f }, Accent, 2.f);
	}
	if (bLabels)
	{
		// POI names (texture pixel position on the 1024 px map -> world). Labels were removed from the texture.
		// Names come from the radio's place table, so the map and the radio messages always agree.
		struct FPoi { int32 Place; float U, V; };
		static const FPoi Pois[] = {
			{ 2, 511.f, 537.f }, { 1, 729.f, 320.f }, { 3, 219.f, 386.f },
			{ 4, 208.f, 569.f }, { 5, 535.f, 798.f }, { 0, 798.f, 839.f }, { 6, 412.f, 248.f } };
		const FSlateFontInfo LabelFont = Font(FMath::Clamp(FMath::RoundToInt(M / 40.f), 12, 22), true);
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		for (const FPoi& P : Pois)
		{
			const FString Txt = FNRadio::PlaceLabel(P.Place);
			const FVector2D TS = Measure->Measure(Txt, LabelFont);
			const FVector2D At(P0.X + P.U / 1024.f * M - TS.X * .5f, P0.Y + P.V / 1024.f * M - TS.Y * .5f);
			FSlateDrawElement::MakeText(Out, Layer + 4, G.ToPaintGeometry(FVector2f(TS), FSlateLayoutTransform(FVector2f(At + FVector2D(1.5, 1.5)))), Txt, LabelFont, ESlateDrawEffect::None, FLinearColor(0, 0, 0, .85f));
			FSlateDrawElement::MakeText(Out, Layer + 5, G.ToPaintGeometry(FVector2f(TS), FSlateLayoutTransform(FVector2f(At))), Txt, LabelFont, ESlateDrawEffect::None, FLinearColor(1.f, .95f, .85f, 1.f));
		}
	}
}

void UFNHudWidget::PaintDamageIndicator(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const
{
	const AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(GetOwningPlayer());
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!PC || !Me)
	{
		return;
	}
	const float Age = GetWorld()->GetTimeSeconds() - PC->LastDamageTime;
	if (Age > 1.6f || PC->LastDamageFrom.IsNearlyZero())
	{
		return;
	}
	const FVector To = PC->LastDamageFrom - Me->GetActorLocation();
	const float Rel = FMath::DegreesToRadians(FRotator::NormalizeAxis(To.Rotation().Yaw - PC->GetControlRotation().Yaw));
	const FVector2D C = G.GetLocalSize() * .5f;
	const float R = 120.f;
	TArray<FVector2f> Pts;
	for (int32 k = -6; k <= 6; ++k)
	{
		const float A = Rel + k * .045f;
		Pts.Add(FVector2f(C.X + FMath::Sin(A) * R, C.Y - FMath::Cos(A) * R));
	}
	Lines(G, Out, Layer + 2, Pts, FLinearColor(Danger.R, Danger.G, Danger.B, 1.f - Age / 1.6f), 5.f);
}

void UFNHudWidget::PaintReticle(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const
{
	const AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(GetOwningPlayer());
	const AFNCharacter* Char = PC ? Cast<AFNCharacter>(PC->GetPawn()) : nullptr;
	if (!Char || Char->IsDead() || !Char->HasWeaponEquipped() || bEndOpen)
	{
		return;
	}
	const FVector2f C(G.GetLocalSize() * .5f);
	const float Gap = 5.f + Char->GetCurrentSpread() * 11.f, Len = 11.f;
	const bool bShotgun = Char->Inventory->GetActiveWeaponId() == TEXT("Shotgun");
	// Thicker lines with a dark outline, so the reticle reads on white walls and in shadow alike.
	const FLinearColor Shadow(0, 0, 0, .7f), Col(1, 1, 1, .95f);
	auto Seg = [&](FVector2f A, FVector2f B)
	{
		Lines(G, Out, Layer + 2, { A, B }, Shadow, 5.f);
		Lines(G, Out, Layer + 3, { A, B }, Col, 2.5f);
	};
	if (bShotgun)
	{
		// Circle reticle for the shotgun spread.
		TArray<FVector2f> P;
		const float R = Gap + 10.f;
		for (int32 k = 0; k <= 32; ++k)
		{
			const float A = 2.f * PI * k / 32.f;
			P.Add(C + FVector2f(FMath::Cos(A) * R, FMath::Sin(A) * R));
		}
		Lines(G, Out, Layer + 3, P, Col, 1.5f);
	}
	else
	{
		Seg(C + FVector2f(-Gap - Len, 0), C + FVector2f(-Gap, 0));
		Seg(C + FVector2f(Gap, 0), C + FVector2f(Gap + Len, 0));
		Seg(C + FVector2f(0, Gap), C + FVector2f(0, Gap + Len));
		if (Char->Inventory->GetActiveWeaponId() != TEXT("Sniper"))
		{
			Seg(C + FVector2f(0, -Gap - Len), C + FVector2f(0, -Gap));
		}
	}
	Lines(G, Out, Layer + 2, { C + FVector2f(-2, 0), C + FVector2f(2, 0) }, Shadow, 5.f);
	Lines(G, Out, Layer + 3, { C + FVector2f(-1.2f, 0), C + FVector2f(1.2f, 0) }, Col, 2.5f);
	// Hit marker (white, orange on headshot) and a bigger red one on a kill.
	const float Age = GetWorld()->GetTimeSeconds() - PC->LastHitTime;
	const bool bKill = PC->bLastHitKill;
	if (Age < (bKill ? .45f : .18f))
	{
		const FLinearColor HC = bKill ? Danger : (PC->bLastHitHead ? Accent : FLinearColor::White);
		const float A = bKill ? 9.f : 7.f, B = bKill ? 20.f : 14.f, T = bKill ? 3.f : 2.f;
		for (const FVector2f D : { FVector2f(-1, -1), FVector2f(1, -1), FVector2f(-1, 1), FVector2f(1, 1) })
		{
			Lines(G, Out, Layer + 4, { C + D * A, C + D * B }, HC, T);
		}
	}
}

void UFNHudWidget::PaintKillConfirm(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const
{
	const UWorld* World = GetWorld();
	const AFNGameState* GS = World ? World->GetGameState<AFNGameState>() : nullptr;
	const APlayerState* PS = GetOwningPlayerState();
	if (!GS || !PS || GS->KillFeed.Num() == 0)
	{
		return;
	}
	// Only your own kills, and only for a moment.
	const FFNKillFeedEntry& E = GS->KillFeed.Last();
	const float Age = World->GetTimeSeconds() - E.LocalTime;
	if (Age < 0.f || Age > 2.2f || E.Victim.IsEmpty() || !E.Killer.Equals(PS->GetPlayerName(), ESearchCase::IgnoreCase))
	{
		return;
	}
	const float Fade = FMath::Clamp((2.2f - Age) / 0.6f, 0.f, 1.f);
	const FVector2D Size = G.GetLocalSize();
	const FSlateFontInfo Big = Font(30, true, true);
	const FSlateFontInfo Small = Font(15, true);
	const FString Title = FNLoc(TEXT("ELIMINATED"), TEXT("ELIMINERT"));
	const FString Who = E.Victim.ToUpper();
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2D T1 = Measure->Measure(Title, Big);
	const FVector2D T2 = Measure->Measure(Who, Small);
	const float Y = Size.Y * .36f;
	auto Center = [&](const FString& S, const FSlateFontInfo& F, const FVector2D& TS, float YY, const FLinearColor& C)
	{
		const FVector2D At(Size.X * .5f - TS.X * .5f, YY);
		FSlateDrawElement::MakeText(Out, Layer + 6, G.ToPaintGeometry(FVector2f(TS), FSlateLayoutTransform(FVector2f(At + FVector2D(1.5, 1.5)))), S, F, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, .7f * Fade));
		FSlateDrawElement::MakeText(Out, Layer + 7, G.ToPaintGeometry(FVector2f(TS), FSlateLayoutTransform(FVector2f(At))), S, F, ESlateDrawEffect::None, C);
	};
	Center(Title, Big, T1, Y, FLinearColor(Accent.R, Accent.G, Accent.B, Fade));
	Center(Who, Small, T2, Y + T1.Y + 2.f, FLinearColor(1.f, 1.f, 1.f, .9f * Fade));
}

void UFNHudWidget::PaintScreenEffects(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const{
	const AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(GetOwningPlayer());
	const AFNCharacter* Char = Cast<AFNCharacter>(GetOwningPlayerPawn());
	if (!PC || !Char || Char->IsDead())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	// Red edge flash when you are hit, plus a slow heartbeat edge when health is low.
	float Edge = 0.f;
	const float Age = Now - PC->LastDamageTime;
	if (Age >= 0.f && Age < 0.5f)
	{
		Edge = 0.5f * (1.f - Age / 0.5f);
	}
	const UFNHealthComponent* H = Char->Health;
	if (H && H->MaxHealth > 0.f)
	{
		const float Frac = H->Health / H->MaxHealth;
		if (Frac < 0.35f)
		{
			Edge = FMath::Max(Edge, 0.38f * FMath::Clamp((0.35f - Frac) / 0.35f, 0.f, 1.f) * (0.72f + 0.28f * FMath::Sin(Now * 6.f)));
		}
	}
	if (Edge <= 0.002f)
	{
		return;
	}
	// Nested frames from the screen edge inwards: a cheap gradient instead of a hard band.
	const FVector2D Size = G.GetLocalSize();
	const int32 Bands = 10;
	const float Thick = FMath::Min(Size.X, Size.Y) * 0.018f;
	for (int32 i = 0; i < Bands; ++i)
	{
		const float A = Edge * FMath::Square(1.f - float(i) / Bands);
		const FLinearColor C(0.62f, 0.04f, 0.04f, A);
		const float In = Thick * i;
		const float Span = Size.X - 2.f * In;
		const float VSpan = Size.Y - 2.f * In;
		Box(G, Out, Layer + i, WhiteBrush, FVector2D(In, In), FVector2D(Span, Thick), C);
		Box(G, Out, Layer + i, WhiteBrush, FVector2D(In, Size.Y - In - Thick), FVector2D(Span, Thick), C);
		Box(G, Out, Layer + i, WhiteBrush, FVector2D(In, In + Thick), FVector2D(Thick, FMath::Max(0.f, VSpan - 2.f * Thick)), C);
		Box(G, Out, Layer + i, WhiteBrush, FVector2D(Size.X - In - Thick, In + Thick), FVector2D(Thick, FMath::Max(0.f, VSpan - 2.f * Thick)), C);
	}
}

void UFNHudWidget::PaintDamageNumbers(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const{
	const AFNBRPlayerController* PC = Cast<AFNBRPlayerController>(GetOwningPlayer());
	if (!PC)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector2D C = G.GetLocalSize() * .5f;
	const FSlateFontInfo F = Font(16, true);
	int32 i = 0;
	for (const FFNDamageNumber& D : PC->DamageNumbers)
	{
		const float Age = Now - D.Time;
		if (Age > .9f)
		{
			continue;
		}
		const FVector2D Pos = C + FVector2D(26.f + (i % 3) * 8.f, -20.f - Age * 50.f - (i % 3) * 6.f);
		const FLinearColor Col = D.bHeadshot ? Accent : FLinearColor::White;
		Text(G, Out, Layer + 2, FString::FromInt(FMath::RoundToInt(D.Value)), F, Pos, FLinearColor(Col.R, Col.G, Col.B, 1.f - Age / .9f));
		++i;
	}
}

void UFNHudWidget::UpdateLobby()
{
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	const bool bLobby = GS && (GS->Phase == EFNMatchPhase::WaitingForPlayers || GS->Phase == EFNMatchPhase::Countdown);
	LobbyPanel->SetVisibility(bLobby ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	const float Now = GetWorld()->GetRealTimeSeconds();
	if (!bLobby || Now < NextLobbyUpdate)
	{
		return;
	}
	NextLobbyUpdate = Now + 0.5f;
	const int32 Count = GS->PlayerArray.Num();
	const int32 MaxPlayers = GS->MaxPlayers > 0 ? GS->MaxPlayers : FMath::Max(Count, GS->MinPlayersToStart);
	LobbyTitle->SetText(FText::FromString(FString::Printf(TEXT("%s  %d / %d"), *FNLoc(TEXT("LOBBY"), TEXT("VENTEROM")), Count, MaxPlayers)));
	TArray<FString> Names;
	for (const APlayerState* P : GS->PlayerArray)
	{
		if (P)
		{
			Names.Add(P->GetPlayerName());
		}
	}
	Names.Sort();
	FString List;
	const int32 Shown = FMath::Min(Names.Num(), 12);
	for (int32 i = 0; i < Shown; ++i)
	{
		List += FString::Printf(TEXT("%s%s"), i ? TEXT("\n") : TEXT(""), *Names[i]);
	}
	if (Names.Num() > Shown)
	{
		List += FString::Printf(TEXT("\n+ %d %s"), Names.Num() - Shown, *FNLoc(TEXT("more"), TEXT("til")));
	}
	LobbyList->SetText(FText::FromString(List));
	FString Hint;
	if (GS->Phase == EFNMatchPhase::Countdown)
	{
		Hint = FNLoc(TEXT("Match is starting. Late joiners spectate until the next round."), TEXT("Kampen starter. De som kommer sent ser på til neste runde."));
	}
	else if (Count < GS->MinPlayersToStart)
	{
		Hint = FString::Printf(TEXT("%s %d %s"), *FNLoc(TEXT("Needs"), TEXT("Trenger")), GS->MinPlayersToStart, *FNLoc(TEXT("players. Warm up here - no damage. Esc > Back to lobby screen to press PLAY."), TEXT("spillere. Varm opp her - ingen skade. Esc > Tilbake til lobbyen for å trykke PLAY.")));
	}
	else
	{
		Hint = FNLoc(TEXT("The match starts when everyone presses PLAY (Esc > Back to lobby screen)."), TEXT("Kampen starter når alle har trykket PLAY (Esc > Tilbake til lobbyen)."));
	}
	LobbyHint->SetText(FText::FromString(Hint));
}

void UFNHudWidget::UpdateStingers()
{
	const AFNGameState* GS = GetWorld()->GetGameState<AFNGameState>();
	if (!GS)
	{
		return;
	}
	const uint8 Phase = static_cast<uint8>(GS->Phase);
	if (LastPhase != 255 && Phase != LastPhase && GS->Phase == EFNMatchPhase::InProgress)
	{
		FNAudio::Stinger(GetWorld(), FNAudio::EStinger::MatchStart);
	}
	LastPhase = Phase;
	if (GS->Phase != EFNMatchPhase::InProgress || !GS->bZoneActive)
	{
		bLastShrinking = false;
		return;
	}
	const bool bRevealed = GS->IsNextZoneRevealed();
	if (bRevealed && !bLastRevealed && GS->ZonePhaseIndex == 0)
	{
		FNAudio::Stinger(GetWorld(), FNAudio::EStinger::ZoneWarning);
	}
	bLastRevealed = bRevealed;
	const bool bShrinking = GS->IsZoneShrinking();
	if (bShrinking && !bLastShrinking)
	{
		FNAudio::Stinger(GetWorld(), FNAudio::EStinger::ZoneShrink);
	}
	bLastShrinking = bShrinking;
	const float Until = GS->GetSecondsUntilShrink();
	if (!bShrinking && Until > 0.f && Until <= 10.f && WarnedForZonePhase != GS->ZonePhaseIndex)
	{
		WarnedForZonePhase = GS->ZonePhaseIndex;
		FNAudio::Stinger(GetWorld(), FNAudio::EStinger::ZoneWarning);
	}
}

void UFNHudWidget::PaintRadio(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const
{
	// The latest radio transmission, top left: a coastal radio teleprinter strip. Same look for every message,
	// genuine or not; it never names a sender. Sizes itself to the message (wraps at MaxW).
	const UWorld* World = GetWorld();
	const AFNGameState* GS = World ? World->GetGameState<AFNGameState>() : nullptr;
	if (!GS || GS->RadioLog.Num() == 0 || bEndOpen)
	{
		return;
	}
	const FFNRadioEntry& E = GS->RadioLog.Last();
	const float Age = World->GetTimeSeconds() - E.LocalTime;
	constexpr float Hold = 11.f;
	if (Age < 0.f || Age > Hold)
	{
		return;
	}
	const float Fade = FMath::Clamp((Hold - Age) / 1.2f, 0.f, 1.f) * FMath::Clamp(Age / 0.12f, 0.f, 1.f);
	auto A = [Fade](const FLinearColor& C, float Mul = 1.f) { return FLinearColor(C.R, C.G, C.B, C.A * Fade * Mul); };
	const FString Full = FNRadio::FormatMessage(E.MessageId, E.PlaceId).ToUpper();
	const FSlateFontInfo HF = Font(11, true);
	const FSlateFontInfo MF = Font(17, true);   // Noto: the display face is hard to read in a full sentence
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	// Word wrap the full text once (stable layout while it types out).
	constexpr float MaxW = 560.f;
	TArray<FString> Lines;
	{
		TArray<FString> Words;
		Full.ParseIntoArrayWS(Words);
		FString Cur;
		for (const FString& W : Words)
		{
			const FString Try = Cur.IsEmpty() ? W : Cur + TEXT(" ") + W;
			if (!Cur.IsEmpty() && Measure->Measure(Try, MF).X > MaxW)
			{
				Lines.Add(Cur);
				Cur = W;
			}
			else
			{
				Cur = Try;
			}
		}
		if (!Cur.IsEmpty()) { Lines.Add(Cur); }
	}
	float TextW = 0.f;
	for (const FString& L : Lines) { TextW = FMath::Max(TextW, float(Measure->Measure(L, MF).X)); }
	const float LineH = float(Measure->Measure(TEXT("Hg"), MF).Y);

	const int32 Stamp = FMath::Max(0, FMath::FloorToInt(GS->GetServerWorldTimeSeconds()));
	const FString Header = FString::Printf(TEXT("%s   %02d:%02d"), *FNLoc(TEXT("COASTAL RADIO · CH 16 · INCOMING"), TEXT("KYSTRADIO · KANAL 16 · INNKOMMENDE")), (Stamp / 60) % 100, Stamp % 60);
	const float HeaderW = float(Measure->Measure(Header, HF).X) + 60.f;
	const float W = FMath::Max(TextW, HeaderW) + 32.f;
	const float H = 34.f + LineH * Lines.Num() + 10.f;
	const FVector2D P0(24.f, 24.f);

	const FLinearColor Phosphor(0.45f, 1.f, 0.55f, 1.f);
	Box(G, Out, Layer + 6, WhiteBrush, P0, FVector2D(W, H), A(PanelStrong));
	Box(G, Out, Layer + 7, WhiteBrush, P0, FVector2D(4.f, H), A(Accent));
	// Faint scanlines over the text area.
	for (float y = 30.f; y < H - 4.f; y += 3.f)
	{
		Box(G, Out, Layer + 7, WhiteBrush, P0 + FVector2D(4.f, y), FVector2D(W - 4.f, 1.f), A(FLinearColor(0.f, 0.f, 0.f, 0.18f)));
	}
	// Signal bars: flicker while the text is coming in.
	const float TypeTime = 0.9f + Full.Len() * 0.012f;
	for (int32 b = 0; b < 4; ++b)
	{
		const bool bOn = Age > TypeTime || FMath::Frac(Age * 6.f + b * 0.27f) < 0.6f;
		const float BH = 4.f + b * 3.f;
		Box(G, Out, Layer + 7, WhiteBrush, P0 + FVector2D(W - 46.f + b * 8.f, 20.f - BH), FVector2D(5.f, BH), bOn ? A(Phosphor) : A(FLinearColor(1, 1, 1, .15f)));
	}
	FSlateDrawElement::MakeText(Out, Layer + 8, G.ToPaintGeometry(FVector2f(W, 16.f), FSlateLayoutTransform(FVector2f(P0 + FVector2D(14.f, 8.f)))), Header, HF, ESlateDrawEffect::None, A(Accent));

	// Teleprinter: characters appear over TypeTime, with a noise glyph at the cursor.
	int32 Budget = FMath::Clamp(FMath::FloorToInt(Age / TypeTime * Full.Len()), 0, Full.Len());
	static const TCHAR Noise[] = TEXT("#%&/|=+-");
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		const int32 Take = FMath::Min(Budget, Lines[i].Len());
		Budget -= Take + 1;
		FString Shown = Lines[i].Left(Take);
		if (Take < Lines[i].Len() && Take >= 0 && Budget < 0)
		{
			Shown.AppendChar(Noise[FMath::RandRange(0, UE_ARRAY_COUNT(Noise) - 2)]);
		}
		const FVector2D At = P0 + FVector2D(16.f, 30.f + i * LineH);
		FSlateDrawElement::MakeText(Out, Layer + 8, G.ToPaintGeometry(FVector2f(W, LineH), FSlateLayoutTransform(FVector2f(At + FVector2D(1, 1)))), Shown, MF, ESlateDrawEffect::None, A(FLinearColor(0, 0, 0, .6f)));
		FSlateDrawElement::MakeText(Out, Layer + 9, G.ToPaintGeometry(FVector2f(W, LineH), FSlateLayoutTransform(FVector2f(At))), Shown, MF, ESlateDrawEffect::None, A(Phosphor));
		if (Budget < 0) { break; }
	}
	if (E.TraceRadius > 0.f && Age > TypeTime + 0.2f)
	{
		const FString Hint = FString::Printf(TEXT("[%s] %s"), *HintKey(TEXT("Map"), TEXT("M")), *FNLoc(TEXT("signal origin on the map"), TEXT("peiling på kartet")));
		FSlateDrawElement::MakeText(Out, Layer + 8, G.ToPaintGeometry(FVector2f(W, 14.f), FSlateLayoutTransform(FVector2f(P0 + FVector2D(14.f, H + 4.f)))), Hint, HF, ESlateDrawEffect::None, A(Muted, .85f));
	}
}
