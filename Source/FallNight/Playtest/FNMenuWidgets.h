// FallNight playtest menus in plain UMG, built in C++ in the same style as the HUD:
// main menu (over a camera flyover of Sildholmen), settings and the in-match pause menu.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "FNMenuWidgets.generated.h"

class UCanvasPanel;
class UTextBlock;
class UBorder;
class UVerticalBox;
class UEditableTextBox;
class UPanelWidget;
class UWidget;

/** Barlow Condensed (the menus' display face), shared with the HUD so every screen uses one type family. nullptr when the TTFs are missing. */
FALLNIGHT_API class UFont* FNGetBarlowFont();

/** Button with a native callback, hover/click sounds and a label that changes colour on hover. */
UCLASS()
class FALLNIGHT_API UFNMenuButton : public UButton
{
	GENERATED_BODY()

public:
	void Init(TFunction<void()> InOnPress);
	TFunction<void()> OnPress;
	UPROPERTY() TObjectPtr<UTextBlock> Label;
	/** Label colour at rest and under the mouse (tabs and slabs differ from the default light-on-dark button). */
	FLinearColor LabelNormal = FLinearColor::White;
	FLinearColor LabelHover = FLinearColor::Black;

	UFUNCTION() void HandleClicked();
	UFUNCTION() void HandleHovered();
	UFUNCTION() void HandleUnhovered();
};

UCLASS()
class FALLNIGHT_API UFNMenuSlider : public USlider
{
	GENERATED_BODY()

public:
	void Init(TFunction<void(float)> InOnChange);
	TFunction<void(float)> OnChange;
	UFUNCTION() void HandleChanged(float NewValue);
};

/** Shared building blocks for the menus. */
UCLASS(Abstract)
class FALLNIGHT_API UFNMenuBase : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void BuildMenu() {}

	FSlateFontInfo Font(int32 Size, bool bBold = true, bool bDisplay = false) const;
	/** Barlow Condensed (Black, ExtraBold, Bold, SemiBold); falls back to Noto when the TTFs are missing. LetterSpacing in 1/1000 em. */
	FSlateFontInfo Display(int32 Size, const TCHAR* Weight = TEXT("Bold"), int32 LetterSpacing = 0) const;
	UTextBlock* DText(const FString& Value, int32 Size, const FLinearColor& Color, const TCHAR* Weight = TEXT("Bold"), int32 LetterSpacing = 0);
	class UImage* Fill(const FLinearColor& Color);
	/** Soft fade in Color: 0 = opaque at the top, 1 = opaque at the bottom, 2 = opaque at the left. */
	class UImage* Gradient(const FLinearColor& Color, int32 Direction);
	/** Top navigation tab: text with an underline when active. */
	UFNMenuButton* TabButton(class UHorizontalBox* Parent, const FString& Label, bool bActive, TFunction<void()> OnPress);
	void SetActiveTab(int32 Index);
	/** Big skewed call-to-action plate (PLAY). */
	UFNMenuButton* SlabButton(const FString& Label, int32 Size);
	void StyleSlab(UFNMenuButton* Btn, const FLinearColor& FillColor, const FLinearColor& LabelColor);
	/** Plain text link (no plate). */
	UFNMenuButton* LinkButton(UPanelWidget* Parent, const FString& Label, TFunction<void()> OnPress, const FLinearColor& Color, int32 Size = 15);
	/** "[Esc] Back" style key hint. */
	void KeyHint(class UHorizontalBox* Parent, const FString& Key, const FString& Label);
	class UHorizontalBox* HBox();
	class UVerticalBox* VBox();
	UTextBlock* Text(const FString& Value, int32 Size, const FLinearColor& Color, bool bBold = true, bool bDisplay = false);
	UBorder* Panel(const FLinearColor& Color, const FMargin& InPadding);
	UFNMenuButton* Button(UPanelWidget* Parent, const FString& Label, TFunction<void()> OnPress, bool bLarge = true, float Width = 0.f);
	class USizeBox* Sized(UWidget* W, float Wd, float Ht);
	void Place(UWidget* W, const FVector2D& Anchor, const FVector2D& Alignment, const FVector2D& Pos);
	void PlaceFill(UWidget* W, const FAnchors& Anchors, const FMargin& Offsets);
	class AFNBRPlayerController* GetBRPC() const;

	UPROPERTY() TObjectPtr<UCanvasPanel> Root;
	UPROPERTY() TObjectPtr<UObject> NotoFont;
	UPROPERTY() TObjectPtr<UObject> OrbitronFont;
	UPROPERTY() TArray<TObjectPtr<UFNMenuButton>> TabButtons;
	UPROPERTY() TArray<TObjectPtr<UWidget>> TabUnderlines;
	int32 NameCounter = 0;
};

UCLASS()
class FALLNIGHT_API UFNSettingsWidget : public UFNMenuBase
{
	GENERATED_BODY()

public:
	TFunction<void()> OnBack;

protected:
	virtual void BuildMenu() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void Section(UVerticalBox* Parent, const FString& Title);
	void CycleRow(UVerticalBox* Parent, const FString& Label, TFunction<FString()> Get, TFunction<void(int32)> Step);
	void SliderRow(UVerticalBox* Parent, const FString& Label, float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FString(float)> Format);
	void RefreshValues();
	void Close();
	void KeyRow(UVerticalBox* Parent, FName Action, const FString& Label);
	void FinishCapture(const FKey& Key);
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	FName CapturingAction;
	TMap<FName, TWeakObjectPtr<UTextBlock>> KeyLabels;

	struct FValueRow
	{
		TWeakObjectPtr<UTextBlock> Value;
		TFunction<FString()> Get;
		TWeakObjectPtr<USlider> Slider;
		TFunction<float()> GetSlider;
	};
	TArray<FValueRow> Rows;
	TArray<FIntPoint> Resolutions;
};

UCLASS()
class FALLNIGHT_API UFNMainMenuWidget : public UFNMenuBase
{
	GENERATED_BODY()

public:
	void SetStatus(const FString& Message);
	/** Screenshots/tests: 1 play, 2 feedback, 3 settings. */
	void OpenDebugPage(int32 Page);

protected:
	virtual void BuildMenu() override;
	virtual void NativeDestruct() override;
	void ShowPage(int32 Page);
	void OpenSettings();
	UFUNCTION() void OnSessionStatus(const FString& Message);

	UPROPERTY() TObjectPtr<UWidget> MainPage;
	UPROPERTY() TObjectPtr<UWidget> PlayPage;
	UPROPERTY() TObjectPtr<UWidget> AboutPage;
	UPROPERTY() TObjectPtr<UWidget> LeftColumn;
	UPROPERTY() TObjectPtr<UEditableTextBox> AddressField;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UFNSettingsWidget> Settings;
};

/** Fortnite-style lobby screen shown in the warm-up phase: party list with READY state, big PLAY button,
 *  skin picker, invite friends, warm up and leave. The camera looks at your own character (AFNBRPlayerController). */
UCLASS()
class FALLNIGHT_API UFNLobbyWidget : public UFNMenuBase
{
	GENERATED_BODY()

protected:
	virtual void BuildMenu() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	void Refresh();

	UPROPERTY() TObjectPtr<UVerticalBox> PartyList;
	UPROPERTY() TObjectPtr<UTextBlock> PartyTitle;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UTextBlock> CountdownText;
	UPROPERTY() TObjectPtr<UWidget> CountdownBox;
	UPROPERTY() TObjectPtr<UTextBlock> PartyCount;
	UPROPERTY() TObjectPtr<UTextBlock> SkinText;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText;
	UPROPERTY() TObjectPtr<UFNMenuButton> PlayButton;
	UPROPERTY() TObjectPtr<UTextBlock> PlaySub;
	UPROPERTY() TObjectPtr<UFNMenuButton> StartNowButton;
	FString PartySignature;
	float NextRefresh = 0.f;
	float InfoUntil = 0.f;
	bool bShownReady = false;
	bool bReadyPending = false;
	float ReadyPendingUntil = 0.f;
};

UCLASS()
class FALLNIGHT_API UFNPauseMenuWidget : public UFNMenuBase
{
	GENERATED_BODY()

public:
	/** Back out of settings first; returns true when the whole pause menu should close. */
	bool HandleBack();

protected:
	virtual void BuildMenu() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	void OpenSettings();

	UPROPERTY() TObjectPtr<UWidget> Column;
	UPROPERTY() TObjectPtr<UFNSettingsWidget> Settings;
};
