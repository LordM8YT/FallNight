#include "FNSettings.h"

#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

UFNGameUserSettings* UFNGameUserSettings::Get()
{
	return GEngine ? Cast<UFNGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

float UFNGameUserSettings::GetVolume(EFNVolume Category) const
{
	float V = 1.f;
	switch (Category)
	{
	case EFNVolume::Effects: V = EffectsVolume; break;
	case EFNVolume::Music: V = MusicVolume; break;
	case EFNVolume::UI: V = UIVolume; break;
	}
	return FMath::Clamp(MasterVolume, 0.f, 1.f) * FMath::Clamp(V, 0.f, 1.f);
}

void UFNGameUserSettings::ApplyGameSettings()
{
	if (SettingsRevision < 1)
	{
		// Unlimited FPS kept CPU and GPU at 100 % even in menus and small rooms (playtest reports of spikes). Default to 144.
		if (GetFrameRateLimit() <= 0.f)
		{
			SetFrameRateLimit(144.f);
		}
		// A screen percentage of 0 is invalid; render at native resolution.
		if (ScalabilityQuality.ResolutionQuality < 25.f)
		{
			ScalabilityQuality.ResolutionQuality = 100.f;
		}
		SettingsRevision = 1;
		ApplyNonResolutionSettings();
		SaveSettings();
	}
	if (IConsoleVariable* Lang = IConsoleManager::Get().FindConsoleVariable(TEXT("fn.Language")))
	{
		Lang->Set(Language, ECVF_SetByGameSetting);
	}
}

void UFNGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	FieldOfView = 90.f;
	MouseSensitivity = 1.f;
	AimSensitivity = 0.7f;
	bInvertMouseY = false;
	MasterVolume = 1.f;
	EffectsVolume = 1.f;
	MusicVolume = 0.5f;
	UIVolume = 0.8f;
	Language = 0;
	bShowControlsHint = true;
	KeyBinds.Reset();
	FrameRateLimit = 144.f;
}

const TArray<UFNGameUserSettings::FAction>& UFNGameUserSettings::Actions()
{
	static const TArray<FAction> A = {
		{ TEXT("Fire"), TEXT("Fire"), TEXT("Skyt"), EKeys::LeftMouseButton },
		{ TEXT("Aim"), TEXT("Aim"), TEXT("Sikt"), EKeys::RightMouseButton },
		{ TEXT("Reload"), TEXT("Reload"), TEXT("Lad"), EKeys::R },
		{ TEXT("Interact"), TEXT("Pick up / use"), TEXT("Plukk opp / bruk"), EKeys::E },
		{ TEXT("Weapon1"), TEXT("Weapon 1"), TEXT("Våpen 1"), EKeys::One },
		{ TEXT("Weapon2"), TEXT("Weapon 2"), TEXT("Våpen 2"), EKeys::Two },
		{ TEXT("Medkit"), TEXT("Use medkit"), TEXT("Bruk medkit"), EKeys::Three },
		{ TEXT("Shield"), TEXT("Use shield cell"), TEXT("Bruk skjoldcelle"), EKeys::Four },
		{ TEXT("Sprint"), TEXT("Sprint (hold)"), TEXT("Spurt (hold)"), EKeys::LeftShift },
		{ TEXT("Crouch"), TEXT("Crouch"), TEXT("Huk"), EKeys::C },
	};
	return A;
}

FKey UFNGameUserSettings::GetKey(FName Action) const
{
	if (const FKey* K = KeyBinds.Find(Action))
	{
		if (K->IsValid()) { return *K; }
	}
	for (const FAction& A : Actions())
	{
		if (A.Id == Action) { return A.Default; }
	}
	return EKeys::Invalid;
}

void UFNGameUserSettings::SetKey(FName Action, const FKey& Key)
{
	const FKey Old = GetKey(Action);
	for (const FAction& A : Actions())
	{
		if (A.Id != Action && GetKey(A.Id) == Key)
		{
			KeyBinds.Add(A.Id, Old);
		}
	}
	KeyBinds.Add(Action, Key);
}

FString UFNGameUserSettings::KeyName(const FKey& Key)
{
	if (Key == EKeys::LeftMouseButton) return TEXT("LMB");
	if (Key == EKeys::RightMouseButton) return TEXT("RMB");
	if (Key == EKeys::MiddleMouseButton) return TEXT("MMB");
	return Key.GetDisplayName(false).ToString().ToUpper();
}

FString UFNGameUserSettings::ControlsText() const
{
	const bool bNo = Language == 1;
	auto K = [this](const TCHAR* Id) { return KeyName(GetKey(FName(Id))); };
	if (bNo)
	{
		return FString::Printf(TEXT("WASD  gå   ·   %s  spurt   ·   Mellomrom  hopp\n%s  skyt   ·   %s  sikt   ·   %s  lad\n%s  plukk opp   ·   %s / %s  våpen\n%s  medkit   ·   %s  skjoldcelle   ·   %s  huk\nM  kart   ·   Esc  meny   ·   F8  tilbakemelding   ·   H  skjul"),
			*K(TEXT("Sprint")), *K(TEXT("Fire")), *K(TEXT("Aim")), *K(TEXT("Reload")), *K(TEXT("Interact")), *K(TEXT("Weapon1")), *K(TEXT("Weapon2")),
		*K(TEXT("Medkit")), *K(TEXT("Shield")), *K(TEXT("Crouch")));
	}
	return FString::Printf(TEXT("WASD  move   ·   %s  sprint   ·   Space  jump\n%s  fire   ·   %s  aim   ·   %s  reload\n%s  pick up loot   ·   %s / %s  weapons\n%s  medkit   ·   %s  shield cell   ·   %s  crouch\nM  map   ·   Esc  menu   ·   F8  feedback   ·   H  hide this"),
		*K(TEXT("Sprint")), *K(TEXT("Fire")), *K(TEXT("Aim")), *K(TEXT("Reload")), *K(TEXT("Interact")), *K(TEXT("Weapon1")), *K(TEXT("Weapon2")),
		*K(TEXT("Medkit")), *K(TEXT("Shield")), *K(TEXT("Crouch")));
}
