#include "FNRadioWidget.h"

#include "FNBRPlayerController.h"
#include "FNGameState.h"
#include "FNHudWidget.h"
#include "FNPlayerState.h"
#include "FNRadioTransmitter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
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

namespace
{
	// FallNight palette (FNMenuWidgets.cpp) plus the radio's own dial green.
	const FLinearColor Ink(0.006f, 0.0176f, 0.0307f, 1.f);      // Fjord Ink
	const FLinearColor Silver(0.397f, 0.479f, 0.539f, 1.f);     // Herring Silver
	const FLinearColor Accent(1.f, 0.323f, 0.027f, 1.f);        // Sodium Lamp
	const FLinearColor Bone(0.855f, 0.879f, 0.855f, 1.f);       // Sea Fog
	const FLinearColor Buoy(0.745f, 0.053f, 0.028f, 1.f);       // Buoy Red
	const FLinearColor Dial(0.32f, 0.85f, 0.38f, 1.f);          // backlit dial
	FLinearColor WithA(const FLinearColor& C, float A) { return FLinearColor(C.R, C.G, C.B, A); }
}

void UFNRadioWidget::BuildMenu()
{
	SetIsFocusable(true);
	UImage* Dim = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Dim"));
	Dim->SetColorAndOpacity(FLinearColor(0, 0, 0, .35f));
	PlaceFill(Dim, FAnchors(0, 0, 1, 1), FMargin(0));

	UBorder* Plate = Panel(WithA(Ink, 0.94f), FMargin(0));
	UVerticalBox* Col = VBox();
	Plate->SetContent(Col);

	// Header strip: the network's call sign, like the label plate on a coastal emergency set.
	UBorder* Header = Panel(Accent, FMargin(18, 8));
	UHorizontalBox* HB = HBox();
	Header->SetContent(HB);
	UHorizontalBoxSlot* HS = HB->AddChildToHorizontalBox(DText(FNLoc(TEXT("COASTAL RADIO · CHANNEL 16"), TEXT("KYSTRADIO · KANAL 16")), 22, Ink, TEXT("Black"), 60));
	HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	HS->SetVerticalAlignment(VAlign_Center);
	const AFNBRPlayerController* PC = GetBRPC();
	const AFNRadioTransmitter* T = PC ? PC->GetRadioTransmitter() : nullptr;
	TitleText = DText(T ? T->GetDisplayName() : FString(), 16, Ink, TEXT("Bold"), 40);
	HB->AddChildToHorizontalBox(TitleText)->SetVerticalAlignment(VAlign_Center);
	Col->AddChildToVerticalBox(Header);

	UBorder* Body = Panel(FLinearColor(0, 0, 0, 0), FMargin(22, 16, 22, 18));
	UVerticalBox* BCol = VBox();
	Body->SetContent(BCol);
	Col->AddChildToVerticalBox(Body);

	BCol->AddChildToVerticalBox(Text(FNLoc(
		TEXT("Everyone on the island hears this. Nobody knows who sent it, or whether it is true."),
		TEXT("Alle på øya hører dette. Ingen vet hvem som sendte, eller om det er sant.")), 13, Silver, false))->SetPadding(FMargin(0, 0, 0, 12));

	UHorizontalBox* Cols = HBox();
	BCol->AddChildToVerticalBox(Cols);

	// Left: the report.
	UVerticalBox* MsgCol = VBox();
	MsgCol->AddChildToVerticalBox(DText(FNLoc(TEXT("1  REPORT"), TEXT("1  MELDING")), 15, Silver, TEXT("Bold"), 80))->SetPadding(FMargin(0, 0, 0, 6));
	for (int32 i = 0; i < FNRadio::NumMessages(); ++i)
	{
		const FString Label = FNRadio::TemplateLabel(i);
		UFNMenuButton* B = Button(MsgCol, Label, [this, i]() { SelectMessage(i); }, false, 430.f);
		MessageButtons.Add(B);
	}
	UHorizontalBoxSlot* MS = Cols->AddChildToHorizontalBox(MsgCol);
	MS->SetPadding(FMargin(0, 0, 24, 0));

	// Right: the place (POIs or sectors, whichever the report needs).
	UVerticalBox* PlaceCol = VBox();
	PlaceCol->AddChildToVerticalBox(DText(FNLoc(TEXT("2  PLACE"), TEXT("2  STED")), 15, Silver, TEXT("Bold"), 80))->SetPadding(FMargin(0, 0, 0, 6));
	PlaceBox = VBox();
	PlaceCol->AddChildToVerticalBox(PlaceBox);
	Cols->AddChildToHorizontalBox(PlaceCol);

	// Preview: the exact line everyone will receive.
	UBorder* Preview = Panel(FLinearColor(0.f, 0.03f, 0.01f, 0.9f), FMargin(14, 10));
	PreviewText = Text(FString(), 18, Dial, true);
	PreviewText->SetAutoWrapText(true);
	Preview->SetContent(PreviewText);
	BCol->AddChildToVerticalBox(Preview)->SetPadding(FMargin(0, 14, 0, 10));

	UHorizontalBox* Foot = HBox();
	SendButton = Button(Foot, FNLoc(TEXT("TRANSMIT  [ENTER]"), TEXT("SEND  [ENTER]")), [this]() { Send(); }, true, 260.f);
	Button(Foot, FNLoc(TEXT("CLOSE  [ESC]"), TEXT("LUKK  [ESC]")), [this]() { if (AFNBRPlayerController* P = GetBRPC()) P->CloseRadioPanel(); }, false, 150.f);
	UVerticalBox* StatusCol = VBox();
	UsesText = Text(FString(), 13, Silver, true);
	StatusText = Text(FString(), 14, Bone, true);
	StatusText->SetAutoWrapText(true);
	StatusCol->AddChildToVerticalBox(UsesText);
	StatusCol->AddChildToVerticalBox(StatusText);
	UHorizontalBoxSlot* SS = Foot->AddChildToHorizontalBox(Sized(StatusCol, 300.f, 0.f));
	SS->SetPadding(FMargin(10, 0, 0, 0));
	SS->SetVerticalAlignment(VAlign_Center);
	BCol->AddChildToVerticalBox(Foot);

	UCanvasPanelSlot* CS = Root->AddChildToCanvas(Plate);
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
		PlaceButtons.Add(Button(PlaceBox, FNRadio::PlaceLabel(i), [this, i]() { SelectPlace(i); }, false, 200.f));
		PlaceButtonIds.Add(i);
	}
	if (!FNRadio::IsValidPair(MessageId, PlaceId))
	{
		PlaceId = First;
	}
}

void UFNRadioWidget::RefreshSelection()
{
	auto Mark = [](UFNMenuButton* B, bool bOn)
	{
		if (!B) return;
		B->LabelNormal = bOn ? Accent : Bone;
		if (B->Label) B->Label->SetColorAndOpacity(FSlateColor(B->LabelNormal));
	};
	for (int32 i = 0; i < MessageButtons.Num(); ++i)
	{
		Mark(MessageButtons[i], i == MessageId);
	}
	for (int32 i = 0; i < PlaceButtons.Num(); ++i)
	{
		Mark(PlaceButtons[i], PlaceButtonIds[i] == PlaceId);
	}
	PreviewText->SetText(FText::FromString(FString::Printf(TEXT("«%s»"), *FNRadio::FormatMessage(MessageId, PlaceId))));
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
		StatusText->SetText(FText::FromString(FNRadio::ResultText(Result)));
		StatusText->SetColorAndOpacity(FSlateColor(Dial));
		TWeakObjectPtr<UFNRadioWidget> Weak = this;
		FTimerHandle H;
		GetWorld()->GetTimerManager().SetTimer(H, [Weak]()
		{
			if (Weak.IsValid())
			{
				if (AFNBRPlayerController* P = Weak->GetBRPC()) P->CloseRadioPanel();
			}
		}, 0.9f, false);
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
	const float Now = GS->GetServerWorldTimeSeconds();
	const int32 Left = FMath::Max(0, Cfg->MaxUsesPerPlayer - PS->RadioUses);
	UsesText->SetText(FText::FromString(FString::Printf(TEXT("%s %d/%d"), *FNLoc(TEXT("TRANSMISSIONS LEFT"), TEXT("SENDINGER IGJEN")), Left, Cfg->MaxUsesPerPlayer)));

	// What the panel can see locally (shown as a hint only; the server makes the call).
	FString Hint;
	FLinearColor HintCol = Bone;
	const AFNRadioTransmitter* T = PC->GetRadioTransmitter();
	if (GS->Phase != EFNMatchPhase::InProgress)
	{
		Hint = FNRadio::ResultText(EFNRadioResult::NotInMatch); HintCol = Buoy;
	}
	else if (Left == 0)
	{
		Hint = FNRadio::ResultText(EFNRadioResult::NoUsesLeft); HintCol = Buoy;
	}
	else if (Now < PS->RadioNextServerTime)
	{
		Hint = FString::Printf(TEXT("%s  %ds"), *FNRadio::ResultText(EFNRadioResult::PlayerCooldown), FMath::CeilToInt(PS->RadioNextServerTime - Now)); HintCol = Accent;
	}
	else if (T && !T->IsReady(Now))
	{
		Hint = FString::Printf(TEXT("%s  %ds"), *FNRadio::ResultText(EFNRadioResult::TransmitterCooldown), FMath::CeilToInt(T->NextReadyServerTime - Now)); HintCol = Accent;
	}
	// A refusal from the server stays up for a few seconds (it may know something the panel does not, e.g. a busy channel).
	if (PC->LastRadioResult != 255 && PC->LastRadioResult != static_cast<uint8>(EFNRadioResult::Sent) && GetWorld()->GetTimeSeconds() - PC->LastRadioResultTime < 3.f)
	{
		Hint = FNRadio::ResultText(static_cast<EFNRadioResult>(FMath::Min<uint8>(PC->LastRadioResult, static_cast<uint8>(EFNRadioResult::Count))));
		if (PC->LastRadioRetryServerTime > Now)
		{
			Hint += FString::Printf(TEXT("  %ds"), FMath::CeilToInt(PC->LastRadioRetryServerTime - Now));
		}
		HintCol = Buoy;
	}
	if (!bWaiting && !(PC->LastRadioResult == static_cast<uint8>(EFNRadioResult::Sent) && GetWorld()->GetTimeSeconds() - PC->LastRadioResultTime < 1.f))
	{
		StatusText->SetText(FText::FromString(Hint));
		StatusText->SetColorAndOpacity(FSlateColor(HintCol));
	}
	if (bWaiting && GetWorld()->GetTimeSeconds() - SentAt > 3.f)
	{
		bWaiting = false;   // no answer (lost connection); let the player try again
	}
}

void UFNRadioWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (Now >= NextStatus)
	{
		NextStatus = Now + 0.2f;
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
	// Arrow keys / W S: report; A D or left/right: place.
	if (K == EKeys::Up || K == EKeys::Down || K == EKeys::W || K == EKeys::S)
	{
		const int32 Dir = (K == EKeys::Up || K == EKeys::W) ? -1 : 1;
		SelectMessage((MessageId + Dir + FNRadio::NumMessages()) % FNRadio::NumMessages());
		return FReply::Handled();
	}
	if ((K == EKeys::Left || K == EKeys::Right || K == EKeys::A || K == EKeys::D) && PlaceButtonIds.Num() > 0)
	{
		const int32 Dir = (K == EKeys::Left || K == EKeys::A) ? -1 : 1;
		const int32 Cur = FMath::Max(0, PlaceButtonIds.IndexOfByKey(PlaceId));
		SelectPlace(PlaceButtonIds[(Cur + Dir + PlaceButtonIds.Num()) % PlaceButtonIds.Num()]);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
