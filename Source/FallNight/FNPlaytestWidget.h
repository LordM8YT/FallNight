// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FNPlaytestWidget.generated.h"

class UBorder;
class UButton;
class UEditableTextBox;
class UMultiLineEditableTextBox;
class UTextBlock;

UCLASS()
class FALLNIGHT_API UFNPlaytestWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void TogglePanel();

	UFUNCTION()
	void SetStatus(const FString& Message);

protected:
	virtual void NativeConstruct() override;
	/** The tree must exist before Slate builds the widget, so it is made here and not in NativeConstruct. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void BuildTree();
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HostSession();

	UFUNCTION()
	void FindSession();

	UFUNCTION()
	void JoinAddress();

	UFUNCTION()
	void SubmitFeedback();

	void SetPanelOpen(bool bIsOpen);
	void RefreshAnswers();
	TArray<int32> Answers;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> AnswerTexts;
	class UButton* AddActionButton(class UVerticalBox* Parent, const FText& Label, const FLinearColor& Color);

	UPROPERTY()
	TObjectPtr<UBorder> Panel;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> AddressField;

	UPROPERTY()
	TObjectPtr<UMultiLineEditableTextBox> FeedbackField;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusLabel;

	bool bPanelOpen = false;
};
