#include "FNRadioWidget.h"

#include "FNAudio.h"
#include "FNBRPlayerController.h"
#include "FNGameState.h"
#include "FNHudWidget.h"
#include "FNPlayerState.h"
#include "FNRadioTransmitter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	// FallNight palette (FNMenuWidgets.cpp) and the set's own colours.
	const FLinearColor Ink(0.006f, 0.0176f, 0.0307f, 1.f);      // Fjord Ink
	const FLinearColor Silver(0.397f, 0.479f, 0.539f, 1.f);     // Herring Silver
	const FLinearColor Accent(1.f, 0.323f, 0.027f, 1.f);        // Sodium Lamp
	const FLinearColor Bone(0.855f, 0.879f, 0.855f, 1.f);       // Sea Fog
	const FLinearColor Buoy(0.745f, 0.053f, 0.028f, 1.f);       // Buoy Red
	const FLinearColor Steel(0.022f, 0.03f, 0.036f, 0.97f);     // painted chassis
	const FLinearColor SteelHi(0.09f, 0.11f, 0.12f, 1.f);       // rim
	const FLinearColor Phosphor(0.36f, 1.f, 0.45f, 1.f);        // backlit display
	const FLinearColor PhosphorBg(0.004f, 0.025f, 0.008f, 1.f);
	const FLinearColor LampOff(0.06f, 0.06f, 0.055f, 1.f);
	FLinearColor WithA(const FLinearColor& C, float A) { return FLinearColor(C.R, C.G, C.B, A); }

	FSlateBrush Solid(const FLinearColor& C)
	{
		FSlateBrush B;
		B.DrawAs = ESlateBrushDrawType::Image;
		B.TintColor = FSlateColor(C);
		return B;
	}
}

UFNMenuButton* UFNRadioWidget::SelectorRow(UVerticalBox* Parent, const FString& LabelText, TFunction<void()> OnPress, float Width, UImage*& OutLamp)
{
	UFNMenuButton* Btn = WidgetTree->ConstructWidget<UFNMenuButton>(UFNMenuButton::StaticClass(), *FString::Printf(TEXT("Sel%d"), ++NameCounter));
	FButtonStyle Style;
	Style.Normal = Solid(FLinearColor(1, 1, 1, 0.0f));
	Style.Hovered = Solid(FLinearColor(1, 1, 1, 0.07f));
	Style.Pressed = Solid(FLinearColor(1, 1, 1, 0.14f));
	Style.NormalPadding = FMargin(8.f, 5.f);
	Style.PressedPadding = Style.NormalPadding;
	Btn->SetStyle(Style);

	UHorizontalBox* Row = HBox();
	OutLamp = Fill(LampOff);
	UHorizontalBoxSlot* LS = Row->AddChildToHorizontalBox(Sized(OutLamp, 9.f, 9.f));
	LS->SetVerticalAlignment(VAlign_Center);
	LS->SetPadding(FMargin(0, 0, 10, 0));
	UTextBlock* T = Text(LabelText, 14, Bone, true);
	UHorizontalBoxSlot* TS = Row->AddChildToHorizontalBox(T);
	TS->SetVerticalAlignment(VAlign_Center);
	Btn->AddChild(Row);
	if (UButtonSlot* BS = Cast<UButtonSlot>(Row->Slot))
	{
		BS->SetHorizontalAlignment(HAlign_Left);
		BS->SetVerticalAlignment(VAlign_Center);
	}
	Btn->Label = T;
	Btn->LabelNormal = Bone;
	Btn->LabelHover = FLinearColor::White;
	Btn->Init(MoveTemp(OnPress));
	UVerticalBoxSlot* S = Parent->AddChildToVerticalBox(Sized(Btn, Width, 30.f));
	S->SetPadding(FMargin(0, 0, 0, 2));
	return Btn;
}

void UFNRadioWidget::BuildMenu()
{
	SetIsFocusable(true);
	UImage* Dim = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Dim"));
	Dim->SetColorAndOpacity(FLinearColor(0, 0, 0, .4f));
	PlaceFill(Dim, FAnchors(0, 0, 1, 1), FMargin(0));

	// Chassis: rim + painted steel face.
	UBorder* Rim = Panel(SteelHi, FMargin(2));
	UBorder* Face = Panel(Steel, FMargin(0));
	Rim->SetContent(Face);
	UVerticalBox* Col = VBox();
	Face->SetContent(Col);

	// Header plate, like the stencilled label strip on an emergency set.
	UBorder* Header = Panel(Accent, FMargin(18, 7));
	UHorizontalBox* HB = HBox();
	Header->SetContent(HB);
	UHorizontalBoxSlot* HS = HB->AddChildToHorizontalBox(DText(FNLoc(TEXT("COASTAL RADIO · CHANNEL 16"), TEXT("KYSTRADIO · KANAL 16")), 24, Ink, TEXT("Black"), 60));
	HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	HS->SetVerticalAlignment(VAlign_Center);
	const AFNBRPlayerController* PC = GetBRPC();
	const AFNRadioTransmitter* T = PC ? PC->GetRadioTransmitter() : nullptr;
	HB->AddChildToHorizontalBox(DText(T ? T->GetDisplayName() : FString(), 16, Ink, TEXT("ExtraBold"), 60))->SetVerticalAlignment(VAlign_Center);
	Col->AddChildToVerticalBox(Header);

	UBorder* Body = Panel(FLinearColor(0, 0, 0, 0), FMargin(24, 14, 24, 16));
	UVerticalBox* BCol = VBox();
	Body->SetContent(BCol);
	Col->AddChildToVerticalBox(Body);

	UTextBlock* Lead = Text(FNLoc(
		TEXT("Every survivor on the island hears this. Nobody can tell who sent it - or whether it is true."),
		TEXT("Alle overlevende på øya hører dette. Ingen kan se hvem som sendte det, eller om det er sant.")), 13, Silver, false);
	BCol->AddChildToVerticalBox(Lead)->SetPadding(FMargin(0, 0, 0, 12));

	// Two selector banks.
	UHorizontalBox* Banks = HBox();
	BCol->AddChildToVerticalBox(Banks);
	auto BankTitle = [this](UVerticalBox* V, const FString& S)
	{
		V->AddChildToVerticalBox(DText(S, 14, Silver, TEXT("Bold"), 120))->SetPadding(FMargin(8, 0, 0, 6));
	};
	UBorder* LeftBank = Panel(FLinearColor(0, 0, 0, 0.35f), FMargin(6, 8));
	UVerticalBox* MsgCol = VBox();
	LeftBank->SetContent(MsgCol);
	BankTitle(MsgCol, FNLoc(TEXT("A  REPORT"), TEXT("A  MELDING")));
	for (int32 i = 0; i < FNRadio::NumMessages(); ++i)
	{
		UImage* Lamp = nullptr;
		MessageButtons.Add(SelectorRow(MsgCol, FNRadio::TemplateLabel(i), [this, i]() { SelectMessage(i); }, 470.f, Lamp));
		MessageLamps.Add(Lamp);
	}
	Banks->AddChildToHorizontalBox(LeftBank)->SetPadding(FMargin(0, 0, 14, 0));

	UBorder* RightBank = Panel(FLinearColor(0, 0, 0, 0.35f), FMargin(6, 8));
	UVerticalBox* PlaceCol = VBox();
	RightBank->SetContent(PlaceCol);
	BankTitle(PlaceCol, FNLoc(TEXT("B  PLACE"), TEXT("B  STED")));
	PlaceBox = VBox();
	PlaceCol->AddChildToVerticalBox(PlaceBox);
	Banks->AddChildToHorizontalBox(RightBank);

	// Phosphor display: the exact line everyone will receive.
	UBorder* Bezel = Panel(SteelHi, FMargin(2));
	UBorder* Screen = Panel(PhosphorBg, FMargin(14, 8, 14, 10));
	Bezel->SetContent(Screen);
	UVerticalBox* SCol = VBox();
	Screen->SetContent(SCol);
	SCol->AddChildToVerticalBox(Text(FNLoc(TEXT("OUTGOING »"), TEXT("UTGÅENDE »")), 11, WithA(Phosphor, 0.6f), true));
	PreviewText = Text(FString(), 19, Phosphor, true, true);
	PreviewText->SetAutoWrapText(true);
	SCol->AddChildToVerticalBox(PreviewText);
	BCol->AddChildToVerticalBox(Bezel)->SetPadding(FMargin(0, 14, 0, 12));

	// Meters: set charge (player cooldown) and transmissions left, then the tracking risk.
	UHorizontalBox* Meters = HBox();
	auto Cells = [this](UHorizontalBox* Parent, int32 N, float Wd, TArray<TObjectPtr<UImage>>& Out)
	{
		for (int32 i = 0; i < N; ++i)
		{
			UImage* C = Fill(LampOff);
			Parent->AddChildToHorizontalBox(Sized(C, Wd, 12.f))->SetPadding(FMargin(0, 0, 3, 0));
			Out.Add(C);
		}
	};
	UVerticalBox* ChargeCol = VBox();
	ChargeCol->AddChildToVerticalBox(Text(FNLoc(TEXT("SET CHARGE"), TEXT("SAMBAND")), 11, Silver, true))->SetPadding(FMargin(0, 0, 0, 4));
	UHorizontalBox* ChargeRow = HBox();
	Cells(ChargeRow, 12, 14.f, ChargeCells);
	ChargeCol->AddChildToVerticalBox(ChargeRow);
	Meters->AddChildToHorizontalBox(ChargeCol)->SetPadding(FMargin(0, 0, 28, 0));
	UVerticalBox* UsesCol = VBox();
	UsesText = Text(FString(), 11, Silver, true);
	UsesCol->AddChildToVerticalBox(UsesText)->SetPadding(FMargin(0, 0, 0, 4));
	UHorizontalBox* UseRow = HBox();
	Cells(UseRow, GetDefault<AFNRadioTransmitter>()->MaxUsesPerPlayer, 30.f, UseCells);
	UsesCol->AddChildToVerticalBox(UseRow);
	Meters->AddChildToHorizontalBox(UsesCol)->SetPadding(FMargin(0, 0, 28, 0));
	RiskText = Text(FString(), 12, Bone, true);
	RiskText->SetAutoWrapText(true);
	UHorizontalBoxSlot* RS = Meters->AddChildToHorizontalBox(RiskText);
	RS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	RS->SetVerticalAlignment(VAlign_Center);
	BCol->AddChildToVerticalBox(Meters)->SetPadding(FMargin(0, 0, 0, 14));

	// Transmit key (big, red) + close, and the status line.
	UHorizontalBox* Foot = HBox();
	SendButton = WidgetTree->ConstructWidget<UFNMenuButton>(UFNMenuButton::StaticClass(), TEXT("SendKey"));
	{
		FButtonStyle Style;
		Style.Normal = Solid(Buoy);
		Style.Hovered = Solid(FLinearColor(0.95f, 0.1f, 0.05f));
		Style.Pressed = Solid(FLinearColor(0.45f, 0.03f, 0.02f));
		Style.Disabled = Solid(FLinearColor(0.15f, 0.04f, 0.03f));
		Style.NormalPadding = FMargin(26.f, 10.f);
		Style.PressedPadding = FMargin(26.f, 12.f, 26.f, 8.f);
		SendButton->SetStyle(Style);
		UTextBlock* L = DText(FNLoc(TEXT("TRANSMIT"), TEXT("SEND")), 24, FLinearColor::White, TEXT("Black"), 120);
		SendButton->AddChild(L);
		SendButton->Label = L;
		SendButton->LabelNormal = FLinearColor::White;
		SendButton->LabelHover = FLinearColor::White;
		SendButton->Init([this]() { Send(); });
	}
	Foot->AddChildToHorizontalBox(Sized(SendButton, 210.f, 54.f))->SetVerticalAlignment(VAlign_Center);
	StatusText = Text(FString(), 14, Bone, true);
	StatusText->SetAutoWrapText(true);
	UHorizontalBoxSlot* SS = Foot->AddChildToHorizontalBox(StatusText);
	SS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	SS->SetPadding(FMargin(16, 0, 0, 0));
	SS->SetVerticalAlignment(VAlign_Center);
	BCol->AddChildToVerticalBox(Foot);

	UHorizontalBox* Keys = HBox();
	KeyHint(Keys, TEXT("W/S"), FNLoc(TEXT("Report"), TEXT("Melding")));
	KeyHint(Keys, TEXT("A/D"), FNLoc(TEXT("Place"), TEXT("Sted")));
	KeyHint(Keys, TEXT("Enter"), FNLoc(TEXT("Transmit"), TEXT("Send")));
	KeyHint(Keys, TEXT("Esc"), FNLoc(TEXT("Close"), TEXT("Lukk")));
	BCol->AddChildToVerticalBox(Keys)->SetPadding(FMargin(0, 12, 0, 0));

	UCanvasPanelSlot* CS = Root->AddChildToCanvas(Rim);
	CS->SetAnchors(FAnchors(0.5f, 0.5f));
	CS->SetAlignment(FVector2D(0.5f, 0.5f));
	CS->SetAutoSize(true);

	SelectMessage(0);
	RefreshStatus();
}

void UFNRadioWidget::SelectMessage(int32 Id)
{
	const FNRadio::FMessageDef* M = FNRadio::GetMessage(Id);
	if (!M)
	{
		return;
	}
	const FNRadio::FMessageDef* Old = FNRadio::GetMessage(MessageId);
	const bool bKindChanged = !Old || Old->PlaceKind != M->PlaceKind || PlaceButtons.Num() == 0;
	MessageId = Id;
	if (bKindChanged)
	{
		RebuildPlaces();
	}
	RefreshSelection();
}

void UFNRadioWidget::SelectPlace(int32 Id)
{
	if (FNRadio::IsValidPair(MessageId, Id))
	{
		PlaceId = Id;
	}
	RefreshSelection();
}

void UFNRadioWidget::RebuildPlaces()
{
	PlaceBox->ClearChildren();
	PlaceButtons.Reset();
	PlaceLamps.Reset();
	PlaceButtonIds.Reset();
	int32 First = INDEX_NONE;
	for (int32 i = 0; i < FNRadio::NumPlaces(); ++i)
	{
		if (!FNRadio::IsValidPair(MessageId, i))
		{
			continue;
		}
		if (First == INDEX_NONE)
		{
			First = i;
		}
		UImage* Lamp = nullptr;
		PlaceButtons.Add(SelectorRow(PlaceBox, FNRadio::PlaceLabel(i), [this, i]() { SelectPlace(i); }, 190.f, Lamp));
		PlaceLamps.Add(Lamp);
		PlaceButtonIds.Add(i);
	}
	if (!FNRadio::IsValidPair(MessageId, PlaceId))
	{
		PlaceId = First;
	}
}

void UFNRadioWidget::RefreshSelection()
{
	auto Mark = [](UFNMenuButton* B, UImage* Lamp, bool bOn)
	{
		if (B)
		{
			B->LabelNormal = bOn ? FLinearColor::White : WithA(Bone, 0.75f);
			if (B->Label) B->Label->SetColorAndOpacity(FSlateColor(B->LabelNormal));
		}
		if (Lamp)
		{
			Lamp->SetColorAndOpacity(bOn ? Accent : LampOff);
		}
	};
	for (int32 i = 0; i < MessageButtons.Num(); ++i)
	{
		Mark(MessageButtons[i], MessageLamps.IsValidIndex(i) ? MessageLamps[i].Get() : nullptr, i == MessageId);
	}
	for (int32 i = 0; i < PlaceButtons.Num(); ++i)
	{
		Mark(PlaceButtons[i], PlaceLamps.IsValidIndex(i) ? PlaceLamps[i].Get() : nullptr, PlaceButtonIds[i] == PlaceId);
	}
}

void UFNRadioWidget::Send()
{
	AFNBRPlayerController* PC = GetBRPC();
	if (!PC || bWaiting)
	{
		return;
	}
	bWaiting = true;
	SentAt = GetWorld()->GetTimeSeconds();
	StatusText->SetText(FText::FromString(FNLoc(TEXT("Keying the transmitter..."), TEXT("Sender..."))));
	StatusText->SetColorAndOpacity(FSlateColor(Silver));
	PC->RequestRadioTransmit(MessageId, PlaceId);
}

void UFNRadioWidget::OnServerResult(EFNRadioResult Result)
{
	bWaiting = false;
	if (Result == EFNRadioResult::Sent)
	{
		// Done: close shortly after, so the sender gets moving (the whole point is to be somewhere else).
		StatusText->SetText(FText::FromString(FNLoc(TEXT("TRANSMITTED - get moving."), TEXT("SENDT - kom deg videre."))));
		StatusText->SetColorAndOpacity(FSlateColor(Phosphor));
		TWeakObjectPtr<UFNRadioWidget> Weak = this;
		FTimerHandle H;
		GetWorld()->GetTimerManager().SetTimer(H, [Weak]()
		{
			if (Weak.IsValid())
			{
				if (AFNBRPlayerController* P = Weak->GetBRPC()) P->CloseRadioPanel();
			}
		}, 1.1f, false);
	}
	RefreshStatus();
}

void UFNRadioWidget::RefreshStatus()
{
	const AFNBRPlayerController* PC = GetBRPC();
	const AFNGameState* GS = GetWorld() ? GetWorld()->GetGameState<AFNGameState>() : nullptr;
	const AFNPlayerState* PS = PC ? PC->GetPlayerState<AFNPlayerState>() : nullptr;
	if (!PC || !GS || !PS)
	{
		return;
	}
	const AFNRadioTransmitter* Cfg = GetDefault<AFNRadioTransmitter>();
	const AFNRadioTransmitter* T = PC->GetRadioTransmitter();
	const float Now = GS->GetServerWorldTimeSeconds();
	const bool bLive = GS->Phase == EFNMatchPhase::InProgress;
	const int32 Left = FMath::Max(0, Cfg->MaxUsesPerPlayer - PS->RadioUses);

	// Phosphor line with a blinking cursor.
	const bool bCursor = FMath::Frac(Blink * 1.6f) < 0.55f;
	PreviewText->SetText(FText::FromString(FNRadio::FormatMessage(MessageId, PlaceId).ToUpper() + (bCursor ? TEXT("_") : TEXT(" "))));

	// Charge meter: full when this player may transmit again.
	const float Charge = PS->RadioNextServerTime > Now && Cfg->PlayerCooldownSeconds > 0.f
		? 1.f - (PS->RadioNextServerTime - Now) / Cfg->PlayerCooldownSeconds : 1.f;
	for (int32 i = 0; i < ChargeCells.Num(); ++i)
	{
		const bool bOn = (i + 0.5f) / ChargeCells.Num() <= Charge;
		ChargeCells[i]->SetColorAndOpacity(bOn ? (Charge >= 1.f ? Phosphor : Accent) : LampOff);
	}
	UsesText->SetText(FText::FromString(FString::Printf(TEXT("%s  %d/%d"), *FNLoc(TEXT("TRANSMISSIONS"), TEXT("SENDINGER")), Left, Cfg->MaxUsesPerPlayer)));
	for (int32 i = 0; i < UseCells.Num(); ++i)
	{
		UseCells[i]->SetColorAndOpacity(i < Left ? Bone : LampOff);
	}

	// Signal tracking risk of THIS transmitter: how precisely the next transmission from here will be traced.
	const int32 Heat = T ? T->GetHeat(Now) : 0;
	const float NextR = (Heat >= 2 ? Cfg->TraceRadius3 : (Heat == 1 ? Cfg->TraceRadius2 : Cfg->TraceRadius1)) / 100.f;
	const FString Level = Heat >= 2 ? FNLoc(TEXT("HIGH"), TEXT("HØY")) : (Heat == 1 ? FNLoc(TEXT("MEDIUM"), TEXT("MIDDELS")) : FNLoc(TEXT("LOW"), TEXT("LAV")));
	RiskText->SetText(FText::FromString(FString::Printf(TEXT("%s: %s\n%s"), *FNLoc(TEXT("TRACE RISK"), TEXT("PEILERISIKO")), *Level,
		*(Heat >= 2 ? FNLoc(TEXT("Next transmission from here gives away this exact spot."), TEXT("Neste sending herfra avslører nøyaktig denne plassen."))
			: FString::Printf(TEXT("%s ~%d m"), *FNLoc(TEXT("Next transmission from here is traced to"), TEXT("Neste sending herfra peiles til")), FMath::RoundToInt(NextR))))));
	RiskText->SetColorAndOpacity(FSlateColor(Heat >= 2 ? Buoy : (Heat == 1 ? Accent : Bone)));

	// Status: local hints (the server makes the call), then a server refusal for a few seconds.
	FString Hint;
	FLinearColor HintCol = Silver;
	bool bCanTry = true;
	if (!bLive)
	{
		Hint = FNRadio::ResultText(EFNRadioResult::NotInMatch); HintCol = Buoy; bCanTry = false;
	}
	else if (Left == 0)
	{
		Hint = FNRadio::ResultText(EFNRadioResult::NoUsesLeft); HintCol = Buoy; bCanTry = false;
	}
	else if (Now < PS->RadioNextServerTime)
	{
		Hint = FString::Printf(TEXT("%s  %ds"), *FNRadio::ResultText(EFNRadioResult::PlayerCooldown), FMath::CeilToInt(PS->RadioNextServerTime - Now)); HintCol = Accent; bCanTry = false;
	}
	else if (T && !T->IsReady(Now))
	{
		Hint = FString::Printf(TEXT("%s  %ds"), *FNRadio::ResultText(EFNRadioResult::TransmitterCooldown), FMath::CeilToInt(T->NextReadyServerTime - Now)); HintCol = Accent; bCanTry = false;
	}
	else
	{
		Hint = FNLoc(TEXT("Channel open. The sender is never named."), TEXT("Kanalen er åpen. Avsenderen nevnes aldri."));
	}
	if (PC->LastRadioResult != 255 && PC->LastRadioResult != static_cast<uint8>(EFNRadioResult::Sent) && GetWorld()->GetTimeSeconds() - PC->LastRadioResultTime < 3.f)
	{
		Hint = FNRadio::ResultText(static_cast<EFNRadioResult>(FMath::Min<uint8>(PC->LastRadioResult, static_cast<uint8>(EFNRadioResult::Count))));
		if (PC->LastRadioRetryServerTime > Now)
		{
			Hint += FString::Printf(TEXT("  %ds"), FMath::CeilToInt(PC->LastRadioRetryServerTime - Now));
		}
		HintCol = Buoy;
	}
	const bool bJustSent = PC->LastRadioResult == static_cast<uint8>(EFNRadioResult::Sent) && GetWorld()->GetTimeSeconds() - PC->LastRadioResultTime < 1.5f;
	if (!bWaiting && !bJustSent)
	{
		StatusText->SetText(FText::FromString(Hint));
		StatusText->SetColorAndOpacity(FSlateColor(HintCol));
	}
	// Still clickable when the panel thinks it cannot send: the server is the judge and explains why.
	SendButton->SetRenderOpacity(bCanTry && !bWaiting ? 1.f : 0.45f);
	if (bWaiting && GetWorld()->GetTimeSeconds() - SentAt > 3.f)
	{
		bWaiting = false;   // no answer (lost connection); let the player try again
	}
}

void UFNRadioWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Blink += InDeltaTime;
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (Now >= NextStatus)
	{
		NextStatus = Now + 0.1f;
		RefreshStatus();
	}
}

FReply UFNRadioWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::Escape || K == EKeys::E || K == EKeys::Tab)
	{
		if (AFNBRPlayerController* PC = GetBRPC()) { PC->CloseRadioPanel(); }
		return FReply::Handled();
	}
	if (K == EKeys::Enter || K == EKeys::SpaceBar)
	{
		Send();
		return FReply::Handled();
	}
	if (K == EKeys::Up || K == EKeys::Down || K == EKeys::W || K == EKeys::S)
	{
		const int32 Dir = (K == EKeys::Up || K == EKeys::W) ? -1 : 1;
		SelectMessage((MessageId + Dir + FNRadio::NumMessages()) % FNRadio::NumMessages());
		FNAudio::UIClick(GetWorld(), false);
		return FReply::Handled();
	}
	if ((K == EKeys::Left || K == EKeys::Right || K == EKeys::A || K == EKeys::D) && PlaceButtonIds.Num() > 0)
	{
		const int32 Dir = (K == EKeys::Left || K == EKeys::A) ? -1 : 1;
		const int32 Cur = FMath::Max(0, PlaceButtonIds.IndexOfByKey(PlaceId));
		SelectPlace(PlaceButtonIds[(Cur + Dir + PlaceButtonIds.Num()) % PlaceButtonIds.Num()]);
		FNAudio::UIClick(GetWorld(), false);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
