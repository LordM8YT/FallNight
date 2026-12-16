// Copyright Epic Games, Inc. All Rights Reserved.

#include "FNPlaytestWidget.h"
#include "FNVersion.h"
#include "FNFeedback.h"
#include "FNMenuWidgets.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"

#include "FNPlaytestPlayerController.h"
#include "FNPlaytestSessionSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/MultiLineEditableTextBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Materials/MaterialInterface.h"
#include "Styling/SlateTypes.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor PanelColor(0.035f, 0.055f, 0.075f, 0.97f);
	const FLinearColor AccentColor(0.95f, 0.57f, 0.20f, 1.0f);
	const FLinearColor MutedTextColor(0.68f, 0.76f, 0.81f, 1.0f);
}

void UFNPlaytestWidget::NativeConstruct()
{
	Super::NativeConstruct();
}

TSharedRef<SWidget> UFNPlaytestWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UFNPlaytestWidget::BuildTree()
{

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UButton* ToggleButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ToggleButton"));
	ToggleButton->SetBackgroundColor(FLinearColor(0.035f, 0.055f, 0.075f, 0.94f));
	ToggleButton->OnClicked.AddDynamic(this, &ThisClass::TogglePanel);
	UTextBlock* ToggleLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ToggleLabel"));
	ToggleLabel->SetText(FText::FromString(FString::Printf(TEXT("F8 FEEDBACK  ·  %s"), FN_PLAYTEST_VERSION)));
	ToggleLabel->SetColorAndOpacity(FSlateColor(AccentColor));
	ToggleLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 12));
	ToggleButton->AddChild(ToggleLabel);
	UCanvasPanelSlot* ToggleSlot = Root->AddChildToCanvas(ToggleButton);
	ToggleSlot->SetAnchors(FAnchors(0.0f, 1.0f));
	ToggleSlot->SetAlignment(FVector2D(0.0f, 1.0f));
	ToggleSlot->SetPosition(FVector2D(30.0f, -28.0f));
	ToggleSlot->SetSize(FVector2D(300.0f, 36.0f));

	// Readability (2026-12-16): solid dark card on a dimmed screen, wider and auto-sized (the fixed 470x640 panel with the
	// Lyra angled-box material let the questions run outside the background), Noto Sans 14-16 pt in light colours.
	UFont* Noto = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Foundation/Fonts/NotoSans.NotoSans"));
	UFont* Orbitron = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Foundation/Fonts/Orbitron.Orbitron"));
	auto BodyFont = [Noto](int32 Size, bool bBold)
	{
		return Noto ? FSlateFontInfo(Noto, Size, bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")))
			: FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
	};
	const FLinearColor TextColor(0.94f, 0.93f, 0.89f, 1.f);
	const FLinearColor SubColor(0.78f, 0.82f, 0.84f, 1.f);
	FSlateBrush Solid;
	Solid.DrawAs = ESlateBrushDrawType::RoundedBox;
	Solid.OutlineSettings = FSlateBrushOutlineSettings(FVector4(6.f, 6.f, 6.f, 6.f), FSlateColor(FLinearColor(0.95f, 0.57f, 0.2f, 0.55f)), 1.f);
	Solid.TintColor = FSlateColor(FLinearColor::White);

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.62f));   // dims the game behind the card
	Panel->SetHorizontalAlignment(HAlign_Center);
	Panel->SetVerticalAlignment(VAlign_Center);
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	PanelSlot->SetOffsets(FMargin(0.f));

	UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
	Card->SetBrush(Solid);
	Card->SetBrushColor(FLinearColor(0.018f, 0.026f, 0.034f, 0.98f));
	Card->SetPadding(FMargin(28.f, 22.f, 28.f, 22.f));
	USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CardSize"));
	CardSize->SetWidthOverride(660.f);
	CardSize->AddChild(Card);
	Panel->SetContent(CardSize);

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Content"));
	Card->SetContent(Content);

	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
	Title->SetText(FText::FromString(TEXT("SEND FEEDBACK")));
	Title->SetColorAndOpacity(FSlateColor(AccentColor));
	Title->SetFont(Orbitron ? FSlateFontInfo(Orbitron, 24, TEXT("Bold")) : FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 24));
	Content->AddChildToVerticalBox(Title);

	UTextBlock* Subtitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Subtitle"));
	Subtitle->SetText(FText::FromString(TEXT("Goes straight to the FallNight team with build, map, FPS and GPU. No PC name, IP or Steam ID. Skip any question you like.")));
	Subtitle->SetColorAndOpacity(FSlateColor(SubColor));
	Subtitle->SetFont(BodyFont(13, false));
	Subtitle->SetAutoWrapText(true);
	Content->AddChildToVerticalBox(Subtitle)->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 14.0f));

	// Seven quick questions: label, <, answer, >. Alternating row shading so the eye can follow each line.
	const TArray<FNFeedback::FQuestion>& Questions = FNFeedback::Questions();
	Answers.Init(-1, Questions.Num());
	for (int32 i = 0; i < Questions.Num(); ++i)
	{
		UBorder* RowBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("QRowBg%d"), i));
		RowBg->SetBrushColor(i % 2 == 0 ? FLinearColor(1.f, 1.f, 1.f, 0.045f) : FLinearColor(0.f, 0.f, 0.f, 0.f));
		RowBg->SetPadding(FMargin(10.f, 6.f));
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("QRow%d"), i));
		RowBg->SetContent(Row);
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("QLabel%d"), i));
		Label->SetText(FText::FromString(FString::Printf(TEXT("%d. %s"), i + 1, Questions[i].Label)));
		Label->SetColorAndOpacity(FSlateColor(TextColor));
		Label->SetFont(BodyFont(15, false));
		Label->SetAutoWrapText(true);
		UHorizontalBoxSlot* LS = Row->AddChildToHorizontalBox(Label);
		LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LS->SetVerticalAlignment(VAlign_Center);
		LS->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		auto MakeStep = [this, Row, i, &BodyFont](const TCHAR* Glyph, int32 Dir)
		{
			UFNMenuButton* B = WidgetTree->ConstructWidget<UFNMenuButton>(UFNMenuButton::StaticClass(), *FString::Printf(TEXT("QBtn%d_%d"), i, Dir + 1));
			B->SetBackgroundColor(FLinearColor(0.16f, 0.26f, 0.32f, 1.0f));
			UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			T->SetText(FText::FromString(Glyph));
			T->SetFont(BodyFont(15, true));
			T->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			B->AddChild(T);
			B->Label = T;
			B->Init([this, i, Dir]()
			{
				const int32 Count = FNFeedback::Questions()[i].Options.Num();
				// -1 (skipped) -> 0 .. Count-1 -> back to -1.
				int32 A = Answers[i] + Dir;
				if (A >= Count) { A = -1; }
				if (A < -1) { A = Count - 1; }
				Answers[i] = A;
				RefreshAnswers();
			});
			USizeBox* SB = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			SB->SetWidthOverride(36.f);
			SB->SetHeightOverride(32.f);
			SB->AddChild(B);
			Row->AddChildToHorizontalBox(SB)->SetVerticalAlignment(VAlign_Center);
		};
		MakeStep(TEXT("<"), -1);
		UTextBlock* Value = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("QValue%d"), i));
		Value->SetColorAndOpacity(FSlateColor(AccentColor));
		Value->SetFont(BodyFont(15, true));
		Value->SetJustification(ETextJustify::Center);
		USizeBox* VB = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		VB->SetWidthOverride(120.f);
		VB->AddChild(Value);
		Row->AddChildToHorizontalBox(VB)->SetVerticalAlignment(VAlign_Center);
		MakeStep(TEXT(">"), 1);
		AnswerTexts.Add(Value);
		Content->AddChildToVerticalBox(RowBg)->SetPadding(FMargin(0.0f, 1.0f));
	}
	RefreshAnswers();

	UTextBlock* FeedbackTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("FeedbackTitle"));
	FeedbackTitle->SetText(FText::FromString(TEXT("Anything else? (bug: what happened, and where)")));
	FeedbackTitle->SetColorAndOpacity(FSlateColor(TextColor));
	FeedbackTitle->SetFont(BodyFont(15, true));
	UVerticalBoxSlot* FeedbackTitleSlot = Content->AddChildToVerticalBox(FeedbackTitle);
	FeedbackTitleSlot->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 6.0f));

	FeedbackField = WidgetTree->ConstructWidget<UMultiLineEditableTextBox>(UMultiLineEditableTextBox::StaticClass(), TEXT("Feedback"));
	FeedbackField->SetHintText(FText::FromString(TEXT("Describe a bug or give us a suggestion...")));
	FeedbackField->SetIsReadOnly(false);
	FeedbackField->SetAutoWrapText(true);
	{
		// Dark field with light 15 pt text (the default style was a pale box with small grey text).
		FEditableTextBoxStyle St = FeedbackField->WidgetStyle;
		FSlateBrush FieldBrush;
		FieldBrush.DrawAs = ESlateBrushDrawType::Image;
		FieldBrush.TintColor = FSlateColor(FLinearColor(0.06f, 0.08f, 0.1f, 1.f));
		St.SetBackgroundImageNormal(FieldBrush);
		FieldBrush.TintColor = FSlateColor(FLinearColor(0.08f, 0.1f, 0.12f, 1.f));
		St.SetBackgroundImageHovered(FieldBrush);
		St.SetBackgroundImageFocused(FieldBrush);
		St.SetForegroundColor(FSlateColor(TextColor));
		St.SetPadding(FMargin(12.f, 10.f));
		FeedbackField->WidgetStyle = St;
		FeedbackField->SetTextStyle(FTextBlockStyle().SetFont(BodyFont(15, false)).SetColorAndOpacity(FSlateColor(TextColor)));
	}
	USizeBox* FieldBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FeedbackBox"));
	FieldBox->SetMinDesiredHeight(120.f);
	FieldBox->SetMaxDesiredHeight(200.f);
	FieldBox->AddChild(FeedbackField);
	Content->AddChildToVerticalBox(FieldBox)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));

	AddActionButton(Content, FText::FromString(TEXT("SEND REPORT")), AccentColor)
		->OnClicked.AddDynamic(this, &ThisClass::SubmitFeedback);
	AddActionButton(Content, FText::FromString(TEXT("CLOSE (F8)")), FLinearColor(0.16f, 0.26f, 0.32f, 1.0f))
		->OnClicked.AddDynamic(this, &ThisClass::TogglePanel);

	StatusLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Status"));
	StatusLabel->SetText(FText::FromString(TEXT("Max one report per minute.")));
	StatusLabel->SetColorAndOpacity(FSlateColor(SubColor));
	StatusLabel->SetAutoWrapText(true);
	StatusLabel->SetFont(BodyFont(14, false));
	Content->AddChildToVerticalBox(StatusLabel)->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));

	// The old connect fields live in the main menu now; keep the members valid.
	AddressField = nullptr;

	SetPanelOpen(false);

	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UFNPlaytestSessionSubsystem* Sessions = GameInstance->GetSubsystem<UFNPlaytestSessionSubsystem>())
		{
			Sessions->OnStatusChanged.AddDynamic(this, &ThisClass::SetStatus);
		}
	}
}

void UFNPlaytestWidget::NativeDestruct()
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UFNPlaytestSessionSubsystem* Sessions = GameInstance->GetSubsystem<UFNPlaytestSessionSubsystem>())
		{
			Sessions->OnStatusChanged.RemoveDynamic(this, &ThisClass::SetStatus);
		}
	}

	Super::NativeDestruct();
}

void UFNPlaytestWidget::TogglePanel()
{
	SetPanelOpen(!bPanelOpen);
}

void UFNPlaytestWidget::HostSession()
{
	if (UFNPlaytestSessionSubsystem* Sessions = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>())
	{
		Sessions->HostPlaytestSession();
	}
}

void UFNPlaytestWidget::FindSession()
{
	if (UFNPlaytestSessionSubsystem* Sessions = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>())
	{
		Sessions->FindAndJoinPlaytestSession();
	}
}

void UFNPlaytestWidget::JoinAddress()
{
	if (UFNPlaytestSessionSubsystem* Sessions = GetGameInstance()->GetSubsystem<UFNPlaytestSessionSubsystem>())
	{
		if (AddressField) { Sessions->JoinServerByAddress(AddressField->GetText().ToString()); }
	}
}

void UFNPlaytestWidget::SubmitFeedback()
{
	const FString Feedback = FeedbackField->GetText().ToString().TrimStartAndEnd();
	bool bAnyAnswer = false;
	for (int32 A : Answers) { bAnyAnswer |= A >= 0; }
	if (Feedback.IsEmpty() && !bAnyAnswer)
	{
		SetStatus(TEXT("Answer a question or write a short note before sending."));
		return;
	}

	if (AFNPlaytestPlayerController* PlayerController = Cast<AFNPlaytestPlayerController>(GetOwningPlayer()))
	{
		if (PlayerController->SubmitPlaytestFeedback(Feedback, Answers))
		{
			FeedbackField->SetText(FText::GetEmpty());
			Answers.Init(-1, FNFeedback::Questions().Num());
			RefreshAnswers();
		}
	}
	else
	{
		SetStatus(TEXT("Could not find the player to send the report."));
	}
}

void UFNPlaytestWidget::SetStatus(const FString& Message)
{
	if (StatusLabel)
	{
		StatusLabel->SetText(FText::FromString(Message));
	}
}

void UFNPlaytestWidget::SetPanelOpen(bool bIsOpen)
{
	bPanelOpen = bIsOpen;
	if (Panel)
	{
		Panel->SetVisibility(bPanelOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	if (AFNPlaytestPlayerController* PlayerController = Cast<AFNPlaytestPlayerController>(GetOwningPlayer()))
	{
		PlayerController->SetPlaytestPanelOpen(bPanelOpen);
	}
}

UButton* UFNPlaytestWidget::AddActionButton(
	UVerticalBox* Parent,
	const FText& Label,
	const FLinearColor& Color)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(Color);

	UTextBlock* ButtonLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	ButtonLabel->SetText(Label);
	ButtonLabel->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	ButtonLabel->SetJustification(ETextJustify::Center);
	if (UFont* Noto = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Foundation/Fonts/NotoSans.NotoSans")))
	{
		ButtonLabel->SetFont(FSlateFontInfo(Noto, 16, TEXT("Bold")));
	}
	else
	{
		ButtonLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16));
	}
	Button->AddChild(ButtonLabel);
	UVerticalBoxSlot* ButtonSlot = Parent->AddChildToVerticalBox(Button);
	ButtonSlot->SetPadding(FMargin(0.0f, 4.0f));
	ButtonSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
	return Button;
}

void UFNPlaytestWidget::RefreshAnswers()
{
	const TArray<FNFeedback::FQuestion>& Q = FNFeedback::Questions();
	for (int32 i = 0; i < AnswerTexts.Num() && i < Q.Num(); ++i)
	{
		const int32 A = Answers.IsValidIndex(i) ? Answers[i] : -1;
		AnswerTexts[i]->SetText(FText::FromString(A >= 0 ? Q[i].Options[A] : FString(TEXT("-"))));
	}
}
