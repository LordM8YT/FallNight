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

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrushColor(PanelColor);
	Panel->SetPadding(FMargin(18.0f));
	if (UMaterialInterface* LyraPanelMaterial = LoadObject<UMaterialInterface>(
		nullptr,
		TEXT("/Game/UI/Foundation/Materials/M_UI_AngledBox_Base.M_UI_AngledBox_Base")))
	{
		FSlateBrush PanelBrush;
		PanelBrush.SetResourceObject(LyraPanelMaterial);
		PanelBrush.DrawAs = ESlateBrushDrawType::Image;
		Panel->SetBrush(PanelBrush);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Lyra UI panel material is missing from /Game/UI/Foundation/Materials."));
	}
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetPosition(FVector2D(0.0f, 0.0f));
	PanelSlot->SetSize(FVector2D(470.0f, 640.0f));

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Content"));
	Panel->SetContent(Content);

	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
	Title->SetText(FText::FromString(TEXT("SEND FEEDBACK")));
	Title->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	Title->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 21));
	Content->AddChildToVerticalBox(Title);

	UTextBlock* Subtitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Subtitle"));
	Subtitle->SetText(FText::FromString(TEXT("Goes straight to the FallNight team, with build, map, FPS and GPU. No PC name, IP or Steam ID. Skip any question.")));
	Subtitle->SetColorAndOpacity(FSlateColor(MutedTextColor));
	Subtitle->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 11));
	Subtitle->SetAutoWrapText(true);
	Content->AddChildToVerticalBox(Subtitle)->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 10.0f));

	// Seven quick questions: label, <, answer, >.
	const TArray<FNFeedback::FQuestion>& Questions = FNFeedback::Questions();
	Answers.Init(-1, Questions.Num());
	for (int32 i = 0; i < Questions.Num(); ++i)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("QRow%d"), i));
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("QLabel%d"), i));
		Label->SetText(FText::FromString(FString::Printf(TEXT("%d. %s"), i + 1, Questions[i].Label)));
		Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12));
		Label->SetAutoWrapText(true);
		UHorizontalBoxSlot* LS = Row->AddChildToHorizontalBox(Label);
		LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LS->SetVerticalAlignment(VAlign_Center);
		auto MakeStep = [this, Row, i](const TCHAR* Glyph, int32 Dir)
		{
			UFNMenuButton* B = WidgetTree->ConstructWidget<UFNMenuButton>(UFNMenuButton::StaticClass(), *FString::Printf(TEXT("QBtn%d_%d"), i, Dir + 1));
			B->SetBackgroundColor(FLinearColor(0.11f, 0.21f, 0.27f, 1.0f));
			UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			T->SetText(FText::FromString(Glyph));
			T->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 12));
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
			SB->SetWidthOverride(30.f);
			SB->SetHeightOverride(26.f);
			SB->AddChild(B);
			Row->AddChildToHorizontalBox(SB)->SetVerticalAlignment(VAlign_Center);
		};
		MakeStep(TEXT("<"), -1);
		UTextBlock* Value = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("QValue%d"), i));
		Value->SetColorAndOpacity(FSlateColor(AccentColor));
		Value->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 13));
		Value->SetJustification(ETextJustify::Center);
		USizeBox* VB = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		VB->SetWidthOverride(86.f);
		VB->AddChild(Value);
		Row->AddChildToHorizontalBox(VB)->SetVerticalAlignment(VAlign_Center);
		MakeStep(TEXT(">"), 1);
		AnswerTexts.Add(Value);
		Content->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.0f, 2.0f));
	}
	RefreshAnswers();

	UTextBlock* FeedbackTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("FeedbackTitle"));
	FeedbackTitle->SetText(FText::FromString(TEXT("Anything else? (bug: what happened, where)")));
	FeedbackTitle->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	FeedbackTitle->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 13));
	UVerticalBoxSlot* FeedbackTitleSlot = Content->AddChildToVerticalBox(FeedbackTitle);
	FeedbackTitleSlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 4.0f));

	FeedbackField = WidgetTree->ConstructWidget<UMultiLineEditableTextBox>(UMultiLineEditableTextBox::StaticClass(), TEXT("Feedback"));
	FeedbackField->SetHintText(FText::FromString(TEXT("Describe a bug or give us a suggestion...")));
	FeedbackField->SetIsReadOnly(false);
	FeedbackField->SetAutoWrapText(true);
	USizeBox* FieldBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FeedbackBox"));
	FieldBox->SetMinDesiredHeight(110.f);
	FieldBox->AddChild(FeedbackField);
	Content->AddChildToVerticalBox(FieldBox);

	AddActionButton(Content, FText::FromString(TEXT("SEND REPORT")), AccentColor)
		->OnClicked.AddDynamic(this, &ThisClass::SubmitFeedback);
	AddActionButton(Content, FText::FromString(TEXT("Close (F8)")), FLinearColor(0.11f, 0.21f, 0.27f, 1.0f))
		->OnClicked.AddDynamic(this, &ThisClass::TogglePanel);

	StatusLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Status"));
	StatusLabel->SetText(FText::FromString(TEXT("Max one report per minute.")));
	StatusLabel->SetColorAndOpacity(FSlateColor(MutedTextColor));
	StatusLabel->SetAutoWrapText(true);
	StatusLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 12));
	Content->AddChildToVerticalBox(StatusLabel)->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));

	// The old connect fields live in the main menu now; keep the members valid.
	AddressField = nullptr;

	if (UFont* LyraBodyFont = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Foundation/Fonts/NotoSans.NotoSans")))
	{
		FSlateFontInfo FontInfo = Subtitle->GetFont();
		FontInfo.FontObject = LyraBodyFont;
		Subtitle->SetFont(FontInfo);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Lyra Noto Sans font is missing from /Game/UI/Foundation/Fonts."));
	}

	if (UFont* LyraDisplayFont = LoadObject<UFont>(nullptr, TEXT("/Game/UI/Foundation/Fonts/Orbitron.Orbitron")))
	{
		FSlateFontInfo FontInfo = Title->GetFont();
		FontInfo.FontObject = LyraDisplayFont;
		Title->SetFont(FontInfo);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Lyra Orbitron font is missing from /Game/UI/Foundation/Fonts."));
	}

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
	ButtonLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 13));
	Button->AddChild(ButtonLabel);
	UVerticalBoxSlot* ButtonSlot = Parent->AddChildToVerticalBox(Button);
	ButtonSlot->SetPadding(FMargin(0.0f, 3.0f));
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
