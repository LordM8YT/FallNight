// FallNight playtest HUD in plain UMG (no CommonUI). Battle-royale layout players know from the genre,
// built from Lyra's HUD materials (health bar, weapon cards, reticles, hit markers, elimination icons).
// Compass, minimap and damage direction are painted in NativePaint.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FNHudWidget.generated.h"

class UTextBlock;
class UImage;
class UBorder;
class UVerticalBox;
class UHorizontalBox;
class UCanvasPanel;
class UButton;
class UWidget;
class UProgressBar;
class UMaterialInstanceDynamic;
class UTexture2D;

/** English by default; Norwegian when the console variable fn.Language is 1. */
FString FNLoc(const TCHAR* En, const TCHAR* No);

UCLASS()
class FALLNIGHT_API UFNHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	bool WantsCursor() const { return bEndOpen; }

protected:
	virtual void NativeConstruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void BuildTree();
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UFUNCTION() void OnDiscordClicked();
	UFUNCTION() void OnFeedbackClicked();
	UFUNCTION() void OnSpectateClicked();
	UFUNCTION() void OnPlayAgainClicked();
	UFUNCTION() void OnReturnLobbyClicked();

	FSlateFontInfo Font(int32 Size, bool bBold = true, bool bDisplay = false) const;
	UTextBlock* MakeText(const FString& Name, int32 Size, const FLinearColor& Color = FLinearColor::White, bool bBold = true, bool bDisplay = false);
	UBorder* MakePanel(const FString& Name, const FLinearColor& Color, const FMargin& InPadding);
	class USizeBox* Sized(UWidget* W, float Wd, float Ht);
	UImage* MakeMatImage(const FString& Name, const TCHAR* MaterialPath, UMaterialInstanceDynamic*& OutMID, const FVector2D& Size);
	UButton* MakeButton(const FString& Name, const FString& Label, const FLinearColor& Color, UPanelWidget* Parent);
	void Place(UWidget* W, const FVector2D& Anchor, const FVector2D& Alignment, const FVector2D& Pos, const FVector2D& Size = FVector2D::ZeroVector, bool bAutoSize = true);

	void UpdateTop();
	void UpdatePlayer();
	void UpdateKillFeed();
	void UpdateCenter();
	void UpdateEndScreen();
	UTexture2D* WeaponIcon(FName WeaponId) const;
	/** Current key for a gameplay action, so the hints follow rebinding (falls back to the default). */
	static FString HintKey(FName Action, const TCHAR* Fallback);

	// Painting helpers.
	void PaintCompass(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintMinimap(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintMap(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer, const FVector2D& P0, float M, bool bLabels) const;
	void PaintDamageIndicator(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const;
	/** Short "ELIMINATED  NAME" banner for your own kills. */
	void PaintKillConfirm(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const;
	/** Screen-edge damage flash and a pulsing red edge at low health. */
	void PaintScreenEffects(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintReticle(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const;
	void PaintDamageNumbers(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const;
	/** Latest radio transmission (The Last Transmission), top left. */
	void PaintRadio(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer) const;

	UPROPERTY() TObjectPtr<UCanvasPanel> Root;
	UPROPERTY() TObjectPtr<UObject> NotoFont;
	UPROPERTY() TObjectPtr<UObject> OrbitronFont;
	UPROPERTY() TObjectPtr<UTexture2D> MinimapTexture;
	FSlateBrush MinimapBrush;
	FSlateBrush WhiteBrush;

	// Top centre (under the compass).
	UPROPERTY() TObjectPtr<UTextBlock> ZoneText;
	UPROPERTY() TObjectPtr<UTextBlock> ZoneTimer;
	UPROPERTY() TObjectPtr<UTextBlock> WarningText;
	// Top right (under the minimap).
	UPROPERTY() TObjectPtr<UTextBlock> AliveText;
	UPROPERTY() TObjectPtr<UTextBlock> KillsText;
	UPROPERTY() TObjectPtr<UVerticalBox> FeedBox;

	// Bottom left.
	UPROPERTY() TObjectPtr<UTextBlock> NameText;
	UPROPERTY() TObjectPtr<UTextBlock> HealthText;
	UPROPERTY() TObjectPtr<UImage> HealthImage;
	UPROPERTY() TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY() TArray<TObjectPtr<UBorder>> CardPanels;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HealthMID;
	UPROPERTY() TArray<TObjectPtr<UProgressBar>> ShieldSegments;
	UPROPERTY() TObjectPtr<UWidget> VitalsRoot;

	// Bottom right.
	UPROPERTY() TObjectPtr<UWidget> WeaponRoot;
	UPROPERTY() TArray<TObjectPtr<UImage>> CardImages;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> CardMIDs;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> CardLabels;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> CardKeys;
	UPROPERTY() TObjectPtr<UTextBlock> MagText;
	UPROPERTY() TObjectPtr<UTextBlock> ReserveText;
	UPROPERTY() TObjectPtr<UTextBlock> WeaponName;
	UPROPERTY() TObjectPtr<UTextBlock> MedText;
	UPROPERTY() TObjectPtr<UTextBlock> CellText;

	// Centre.
	UPROPERTY() TObjectPtr<UImage> Reticle;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ReticleMID;
	UPROPERTY() TObjectPtr<UImage> HitMarker;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HitMID;
	UPROPERTY() TObjectPtr<UImage> KillMarker;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> KillMID;
	UPROPERTY() TObjectPtr<UBorder> PromptPanel;
	UPROPERTY() TObjectPtr<UTextBlock> PromptText;
	UPROPERTY() TObjectPtr<UBorder> ActionPanel;
	UPROPERTY() TObjectPtr<UTextBlock> ActionText;
	UPROPERTY() TObjectPtr<UProgressBar> ActionBar;
	UPROPERTY() TObjectPtr<UTextBlock> BigText;
	UPROPERTY() TObjectPtr<UTextBlock> SubText;

	// Lobby (waiting room) player list.
	UPROPERTY() TObjectPtr<UBorder> LobbyPanel;
	UPROPERTY() TObjectPtr<UTextBlock> LobbyTitle;
	UPROPERTY() TObjectPtr<UTextBlock> LobbyList;
	UPROPERTY() TObjectPtr<UTextBlock> LobbyHint;
	void UpdateLobby();
	UPROPERTY() TObjectPtr<UBorder> ControlsPanel;
	UPROPERTY() TObjectPtr<UTextBlock> ControlsList;
	float NextControlsRefresh = 0.f;
	void UpdateStingers();
	uint8 LastPhase = 255;
	bool bLastShrinking = false;
	int32 WarnedForZonePhase = -1;
	float NextLobbyUpdate = 0.f;

	// Spectating strip.
	UPROPERTY() TObjectPtr<UBorder> SpectatePanel;
	UPROPERTY() TObjectPtr<UTextBlock> SpectateTitle;
	UPROPERTY() TObjectPtr<UTextBlock> SpectateSub;

	// End screen (ELIMINATED / VICTORY / MATCH OVER).
	UPROPERTY() TObjectPtr<UBorder> EndOverlay;
	UPROPERTY() TObjectPtr<UTextBlock> EndTitle;
	UPROPERTY() TObjectPtr<UTextBlock> EndPlace;
	UPROPERTY() TObjectPtr<UTextBlock> EndStats;
	UPROPERTY() TObjectPtr<UTextBlock> EndTimer;
	UPROPERTY() TObjectPtr<UButton> SpectateButton;
	UPROPERTY() TObjectPtr<UButton> PlayAgainButton;
	UPROPERTY() TObjectPtr<UButton> ReturnLobbyButton;
	UPROPERTY() TObjectPtr<UTextBlock> PlayAgainLabel;
	UPROPERTY() TObjectPtr<UTextBlock> ReturnLobbyLabel;
	/** Scoreboard on the end screen: placement, kills and damage for everyone. */
	UPROPERTY() TObjectPtr<UTextBlock> EndBoard;
	/** Local echo of the end-screen choice until the server's value arrives. */
	uint8 LocalPostMatchChoice = 0;

	FName ShownReticleWeapon;
	TArray<FName> ShownCardIds;
	bool bEndOpen = false;
	bool bLastRevealed = true;
	bool bEndDismissed = false;
	int32 EndForKey = -1;
	int32 ShownFeedCount = -1;
	// The feed is rebuilt when the number of visible entries changes *or* when an entry is added,
	// so an entry that expires in the same tick as a new one arrives is not missed.
	int32 ShownFeedNum = -1;
	float ShownFeedNewest = -1.f;
	int32 LastCountdownSecond = -1;
	FVector2D MinimapPos = FVector2D::ZeroVector;
	float MinimapSize = 230.f;
};
