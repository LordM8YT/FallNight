// FallNight playtest: simple Canvas HUD for stage 2. A UMG HUD in Lyra style replaces it in stage 3.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FNHUD.generated.h"

class AFNGameState;
class AFNPlayerState;
class AFNCharacter;
class UFNHudWidget;

UCLASS()
class FALLNIGHT_API AFNHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void BeginPlay() override;

protected:
	UPROPERTY() TObjectPtr<class UFNHudWidget> Widget;
public:
	/** The local HUD widget (null before BeginPlay or on other machines). */
	UFNHudWidget* GetHudWidget() const { return Widget; }

protected:
	void DrawTextAt(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale = 1.f, bool bCenter = false, bool bLarge = false);
	void DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Fill);
	void DrawMatchInfo(const AFNGameState* GS, const AFNPlayerState* PS);
	void DrawPlayer(const AFNCharacter* Char);
	void DrawCrosshair(const AFNCharacter* Char);
	void DrawKillFeed(const AFNGameState* GS);
	void DrawDeadOrResults(const AFNGameState* GS, const AFNPlayerState* PS);
	FString FormatTime(float Seconds) const;
	float UIScale = 1.f;
};
