// FallNight playtest: player settings stored in GameUserSettings.ini (graphics come from UGameUserSettings).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "FNSettings.generated.h"

UENUM()
enum class EFNVolume : uint8
{
	Effects,
	Music,
	UI
};

UCLASS(config=GameUserSettings, configdonotcheckdefaults)
class FALLNIGHT_API UFNGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static UFNGameUserSettings* Get();

	UPROPERTY(config) float FieldOfView = 90.f;
	UPROPERTY(config) float MouseSensitivity = 1.f;
	UPROPERTY(config) float AimSensitivity = 0.7f;
	UPROPERTY(config) bool bInvertMouseY = false;
	UPROPERTY(config) float MasterVolume = 1.f;
	UPROPERTY(config) float EffectsVolume = 1.f;
	UPROPERTY(config) float MusicVolume = 0.5f;
	UPROPERTY(config) float UIVolume = 0.8f;
	/** 0 = English, 1 = Norwegian. */
	UPROPERTY(config) int32 Language = 0;
	/** First-time controls overlay in the HUD (H toggles it). */
	UPROPERTY(config) bool bShowControlsHint = true;
	/** Rebound gameplay keys (action id -> key). Missing = default. */
	UPROPERTY(config) TMap<FName, FKey> KeyBinds;
	/** Bumped when a default changes for players who already have a settings file (1: 144 FPS cap instead of unlimited). */
	UPROPERTY(config) int32 SettingsRevision = 0;
	/** Skin chosen in the lobby (-1 = random first time, then whatever was rolled is kept). */
	UPROPERTY(config) int32 PreferredSkin = -1;

	struct FAction { FName Id; const TCHAR* LabelEn; const TCHAR* LabelNo; FKey Default; };
	/** The rebindable gameplay actions (WASD and jump are fixed). */
	static const TArray<FAction>& Actions();
	FKey GetKey(FName Action) const;
	/** Binds Action to Key; another action that had Key gets Action's old key (swap). */
	void SetKey(FName Action, const FKey& Key);
	static FString KeyName(const FKey& Key);
	/** Short controls overview with the current keys (HUD overlay). */
	FString ControlsText() const;

	/** Master x category, used by every FallNight sound. */
	float GetVolume(EFNVolume Category) const;

	/** Pushes language to the fn.Language console variable. Call after load and after changes. */
	void ApplyGameSettings();

	virtual void SetToDefaults() override;
};
