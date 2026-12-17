// FallNight: the radio panel (The Last Transmission). Opened with Interact (E) at a transmitter.
// Styled as the face of an old coastal emergency set: two selector banks with lamps, a green phosphor display,
// a charge meter and the signal-tracking risk. Pick a report and a place, then TRANSMIT.
// The panel only shows state; the server decides (FNRadio::PlayerTransmit).

#pragma once

#include "CoreMinimal.h"
#include "FNMenuWidgets.h"
#include "FNRadio.h"
#include "FNRadioWidget.generated.h"

class UImage;

UCLASS()
class FALLNIGHT_API UFNRadioWidget : public UFNMenuBase
{
	GENERATED_BODY()

public:
	void OnServerResult(EFNRadioResult Result);

protected:
	virtual void BuildMenu() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** One selector row: lamp + label, as a flat button. */
	UFNMenuButton* SelectorRow(UVerticalBox* Parent, const FString& Label, TFunction<void()> OnPress, float Width, UImage*& OutLamp);
	void SelectMessage(int32 Id);
	void SelectPlace(int32 Id);
	void RebuildPlaces();
	void RefreshSelection();
	void Send();
	void RefreshStatus();

	UPROPERTY() TObjectPtr<UVerticalBox> PlaceBox;
	UPROPERTY() TArray<TObjectPtr<UFNMenuButton>> MessageButtons;
	UPROPERTY() TArray<TObjectPtr<UImage>> MessageLamps;
	UPROPERTY() TArray<TObjectPtr<UFNMenuButton>> PlaceButtons;
	UPROPERTY() TArray<TObjectPtr<UImage>> PlaceLamps;
	TArray<int32> PlaceButtonIds;
	UPROPERTY() TObjectPtr<UTextBlock> PreviewText;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UTextBlock> UsesText;
	UPROPERTY() TObjectPtr<UTextBlock> RiskText;
	UPROPERTY() TArray<TObjectPtr<UImage>> ChargeCells;
	UPROPERTY() TArray<TObjectPtr<UImage>> UseCells;
	UPROPERTY() TObjectPtr<UFNMenuButton> SendButton;

	int32 MessageId = 0;
	int32 PlaceId = 0;
	float SentAt = -100.f;
	bool bWaiting = false;
	float NextStatus = 0.f;
	float Blink = 0.f;
};
